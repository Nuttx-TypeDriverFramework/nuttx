using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Arch.Arm.Src.McxNxxx;

internal sealed class McxNxxxMenu : Menu
{
    public McxNxxxMcxNXXxChipSelectionMenu McxNXXxChipSelection { get; private set; } = null!;
    public McxNxxxNxxxPeripheralSelectionMenu NxxxPeripheralSelection { get; private set; } = null!;

    internal McxNxxxMenu()
    {
        if (Symbols.ArchChipMcxNxxx.Value)
        {
            McxNXXxChipSelection = this.Add(new McxNxxxMcxNXXxChipSelectionMenu());

            NxxxPeripheralSelection = this.Add(new McxNxxxNxxxPeripheralSelectionMenu());
        }
    }
}

internal sealed class McxNxxxMcxNXXxChipSelectionMenu : Menu
{
    public enum McxNXXxCoreConfiguration { N236 }
    public Choice<McxNXXxCoreConfiguration> SelectedMcxNXXxCoreConfiguration { get; private set; } = null!;

    internal McxNxxxMcxNXXxChipSelectionMenu() : base("MCX NXXx Chip Selection")
    {
        SelectedMcxNXXxCoreConfiguration = this.Choice<McxNXXxCoreConfiguration>(choice =>
        {
            choice.Prompt("MCX NXXx Core Configuration");
            choice.Default(McxNXXxCoreConfiguration.N236);

            choice.Option(McxNXXxCoreConfiguration.N236, "ARCH_CHIP_N236", "MCXN236 Processor");
            if (choice.Is(McxNXXxCoreConfiguration.N236))
            {
                Symbols.ArchHaveReset.Value = true;
                Symbols.Armv8mHaveIcache.Value = true;
            }
        });
    }
}

internal sealed class McxNxxxNxxxPeripheralSelectionMenu : Menu
{
    public Config<bool> NxxxGpioIrq { get; private set; } = null!;
    public Config<bool> NxxxLpi2c { get; private set; } = null!;
    public McxNxxxLpuartMenu Lpuart { get; private set; } = null!;
    public McxNxxxLpi2cPeripheralsMenu Lpi2cPeripherals { get; private set; } = null!;
    public McxNxxxLpi2cConfigurationMenu Lpi2cConfiguration { get; private set; } = null!;

    internal McxNxxxNxxxPeripheralSelectionMenu() : base("NXXX Peripheral Selection")
    {
        NxxxGpioIrq = this.Config<bool>("NXXX_GPIO_IRQ")
            .Prompt("GPIO Interrupt Support")
            .Default(true);

        NxxxLpi2c = this.Config<bool>("NXXX_LPI2C")
            .Prompt("LPI2C support")
            .Default(false);

        Lpuart = this.Add(new McxNxxxLpuartMenu());

        Lpi2cPeripherals = this.Add(new McxNxxxLpi2cPeripheralsMenu());

        if (NxxxLpi2c.Value)
        {
            Lpi2cConfiguration = this.Add(new McxNxxxLpi2cConfigurationMenu());
        }
    }
}

internal sealed class McxNxxxLpuartMenu : Menu
{
    public Config<bool> NxxxLpuart { get; private set; } = null!;
    public Config<bool> NxxxLpuart1 { get; private set; } = null!;
    public Config<bool> NxxxLpuart2 { get; private set; } = null!;
    public Config<bool> NxxxLpuart3 { get; private set; } = null!;
    public Config<bool> NxxxLpuart4 { get; private set; } = null!;
    public Config<bool> NxxxLpuart5 { get; private set; } = null!;
    public Config<bool> NxxxLpuart6 { get; private set; } = null!;
    public Config<bool> NxxxLpuart7 { get; private set; } = null!;
    public Config<bool> NxxxLpuart8 { get; private set; } = null!;
    public Config<bool> NxxxLpuart9 { get; private set; } = null!;
    public McxNxxxLpuartConfigurationMenu LpuartConfiguration { get; private set; } = null!;

    internal McxNxxxLpuartMenu() : base("LPUART")
    {
        NxxxLpuart = this.Config<bool>("NXXX_LPUART")
            .Default(false);
        if (Symbols.NxxxLpuart.Value)
        {
            Symbols.ArchHaveSerialTermios.Value = true;
        }

        NxxxLpuart1 = this.Config<bool>("NXXX_LPUART1")
            .Prompt("LPUART1")
            .Default(false);
        if (Symbols.NxxxLpuart1.Value)
        {
            Symbols.NxxxLpuart.Value = true;
            Symbols.Lpuart1Serialdriver.Value = true;
        }

        NxxxLpuart2 = this.Config<bool>("NXXX_LPUART2")
            .Prompt("LPUART2")
            .Default(false);
        if (Symbols.NxxxLpuart2.Value)
        {
            Symbols.NxxxLpuart.Value = true;
            Symbols.Lpuart2Serialdriver.Value = true;
        }

        NxxxLpuart3 = this.Config<bool>("NXXX_LPUART3")
            .Prompt("LPUART3")
            .Default(false);
        if (Symbols.NxxxLpuart3.Value)
        {
            Symbols.NxxxLpuart.Value = true;
            Symbols.Lpuart3Serialdriver.Value = true;
        }

        NxxxLpuart4 = this.Config<bool>("NXXX_LPUART4")
            .Prompt("LPUART4")
            .Default(false);
        if (Symbols.NxxxLpuart4.Value)
        {
            Symbols.NxxxLpuart.Value = true;
            Symbols.Lpuart4Serialdriver.Value = true;
        }

        NxxxLpuart5 = this.Config<bool>("NXXX_LPUART5")
            .Prompt("LPUART5")
            .Default(false);
        if (Symbols.NxxxLpuart5.Value)
        {
            Symbols.NxxxLpuart.Value = true;
            Symbols.Lpuart5Serialdriver.Value = true;
        }

        NxxxLpuart6 = this.Config<bool>("NXXX_LPUART6")
            .Prompt("LPUART6")
            .Default(false);
        if (Symbols.NxxxLpuart6.Value)
        {
            Symbols.NxxxLpuart.Value = true;
            Symbols.Lpuart6Serialdriver.Value = true;
        }

        NxxxLpuart7 = this.Config<bool>("NXXX_LPUART7")
            .Prompt("LPUART7")
            .Default(false);
        if (Symbols.NxxxLpuart7.Value)
        {
            Symbols.NxxxLpuart.Value = true;
            Symbols.Lpuart7Serialdriver.Value = true;
        }

        NxxxLpuart8 = this.Config<bool>("NXXX_LPUART8")
            .Prompt("LPUART8")
            .Default(false);
        if (Symbols.NxxxLpuart8.Value)
        {
            Symbols.NxxxLpuart.Value = true;
            Symbols.Lpuart8Serialdriver.Value = true;
        }

        NxxxLpuart9 = this.Config<bool>("NXXX_LPUART9")
            .Prompt("LPUART9")
            .Default(false);
        if (Symbols.NxxxLpuart9.Value)
        {
            Symbols.NxxxLpuart.Value = true;
            Symbols.Lpuart9Serialdriver.Value = true;
        }

        if (NxxxLpuart.Value)
        {
            LpuartConfiguration = this.Add(new McxNxxxLpuartConfigurationMenu());
        }
    }
}

internal sealed class McxNxxxLpi2cPeripheralsMenu : Menu
{
    public Config<bool> NxxxLpi2c0 { get; private set; } = null!;
    public Config<int> NxxxLpi2c0Busyidle { get; private set; } = null!;
    public Config<int> NxxxLpi2c0Filtscl { get; private set; } = null!;
    public Config<int> NxxxLpi2c0Filtsda { get; private set; } = null!;
    public Config<bool> NxxxLpi2c1 { get; private set; } = null!;
    public Config<int> NxxxLpi2c1Busyidle { get; private set; } = null!;
    public Config<bool> NxxxLpi2c1Dma { get; private set; } = null!;
    public Config<int> NxxxLpi2c1Filtscl { get; private set; } = null!;
    public Config<int> NxxxLpi2c1Filtsda { get; private set; } = null!;
    public Config<bool> NxxxLpi2c2 { get; private set; } = null!;
    public Config<int> NxxxLpi2c2Busyidle { get; private set; } = null!;
    public Config<bool> NxxxLpi2c2Dma { get; private set; } = null!;
    public Config<int> NxxxLpi2c2Filtscl { get; private set; } = null!;
    public Config<int> NxxxLpi2c2Filtsda { get; private set; } = null!;
    public Config<bool> NxxxLpi2c3 { get; private set; } = null!;
    public Config<int> NxxxLpi2c3Busyidle { get; private set; } = null!;
    public Config<bool> NxxxLpi2c3Dma { get; private set; } = null!;
    public Config<int> NxxxLpi2c3Filtscl { get; private set; } = null!;
    public Config<int> NxxxLpi2c3Filtsda { get; private set; } = null!;
    public Config<bool> NxxxLpi2c4 { get; private set; } = null!;
    public Config<int> NxxxLpi2c4Busyidle { get; private set; } = null!;
    public Config<bool> NxxxLpi2c4Dma { get; private set; } = null!;
    public Config<int> NxxxLpi2c4Filtscl { get; private set; } = null!;
    public Config<int> NxxxLpi2c4Filtsda { get; private set; } = null!;
    public Config<bool> NxxxLpi2c5 { get; private set; } = null!;
    public Config<int> NxxxLpi2c5Busyidle { get; private set; } = null!;
    public Config<int> NxxxLpi2c5Filtscl { get; private set; } = null!;
    public Config<int> NxxxLpi2c5Filtsda { get; private set; } = null!;
    public Config<bool> NxxxLpi2c6 { get; private set; } = null!;
    public Config<int> NxxxLpi2c6Busyidle { get; private set; } = null!;
    public Config<int> NxxxLpi2c6Filtscl { get; private set; } = null!;
    public Config<int> NxxxLpi2c6Filtsda { get; private set; } = null!;
    public Config<bool> NxxxLpi2c7 { get; private set; } = null!;
    public Config<int> NxxxLpi2c7Busyidle { get; private set; } = null!;
    public Config<int> NxxxLpi2c7Filtscl { get; private set; } = null!;
    public Config<int> NxxxLpi2c7Filtsda { get; private set; } = null!;

    internal McxNxxxLpi2cPeripheralsMenu() : base("LPI2C Peripherals")
    {
        NxxxLpi2c0 = this.Config<bool>("NXXX_LPI2C0", isMenu: true)
            .Prompt("LPI2C0")
            .Default(false);
        if (Symbols.NxxxLpi2c0.Value)
        {
            Symbols.NxxxLpi2c.Value = true;
        }

        if (NxxxLpi2c0.Value)
        {
            NxxxLpi2c0Busyidle = this.Config<int>("NXXX_LPI2C0_BUSYIDLE")
                .Prompt("Bus idle timeout period in clock cycles")
                .Default(0);

            NxxxLpi2c0Filtscl = this.Config<int>("NXXX_LPI2C0_FILTSCL")
                .Prompt("I2C master digital glitch filters for SCL input in clock cycles")
                .Default(0);

            NxxxLpi2c0Filtsda = this.Config<int>("NXXX_LPI2C0_FILTSDA")
                .Prompt("I2C master digital glitch filters for SDA input in clock cycles")
                .Default(0);
        }

        NxxxLpi2c1 = this.Config<bool>("NXXX_LPI2C1", isMenu: true)
            .Prompt("LPI2C1")
            .Default(false);
        if (Symbols.NxxxLpi2c1.Value)
        {
            Symbols.NxxxLpi2c.Value = true;
        }

        if (NxxxLpi2c1.Value)
        {
            NxxxLpi2c1Busyidle = this.Config<int>("NXXX_LPI2C1_BUSYIDLE")
                .Prompt("Bus idle timeout period in clock cycles")
                .Default(0);

            if (Symbols.NxxxLpi2cDma.Value)
            {
                NxxxLpi2c1Dma = this.Config<bool>("NXXX_LPI2C1_DMA")
                    .Prompt("Enable DMA for I2C1")
                    .Default(false);
            }

            NxxxLpi2c1Filtscl = this.Config<int>("NXXX_LPI2C1_FILTSCL")
                .Prompt("I2C master digital glitch filters for SCL input in clock cycles")
                .Default(0);

            NxxxLpi2c1Filtsda = this.Config<int>("NXXX_LPI2C1_FILTSDA")
                .Prompt("I2C master digital glitch filters for SDA input in clock cycles")
                .Default(0);
        }

        NxxxLpi2c2 = this.Config<bool>("NXXX_LPI2C2", isMenu: true)
            .Prompt("LPI2C2")
            .Default(false);
        if (Symbols.NxxxLpi2c2.Value)
        {
            Symbols.NxxxLpi2c.Value = true;
        }

        if (NxxxLpi2c2.Value)
        {
            NxxxLpi2c2Busyidle = this.Config<int>("NXXX_LPI2C2_BUSYIDLE")
                .Prompt("Bus idle timeout period in clock cycles")
                .Default(0);

            if (Symbols.NxxxLpi2cDma.Value)
            {
                NxxxLpi2c2Dma = this.Config<bool>("NXXX_LPI2C2_DMA")
                    .Prompt("Enable DMA for I2C2")
                    .Default(false);
            }

            NxxxLpi2c2Filtscl = this.Config<int>("NXXX_LPI2C2_FILTSCL")
                .Prompt("I2C master digital glitch filters for SCL input in clock cycles")
                .Default(0);

            NxxxLpi2c2Filtsda = this.Config<int>("NXXX_LPI2C2_FILTSDA")
                .Prompt("I2C master digital glitch filters for SDA input in clock cycles")
                .Default(0);
        }

        NxxxLpi2c3 = this.Config<bool>("NXXX_LPI2C3", isMenu: true)
            .Prompt("LPI2C3")
            .Default(false);
        if (Symbols.NxxxLpi2c3.Value)
        {
            Symbols.NxxxLpi2c.Value = true;
        }

        if (NxxxLpi2c3.Value)
        {
            NxxxLpi2c3Busyidle = this.Config<int>("NXXX_LPI2C3_BUSYIDLE")
                .Prompt("Bus idle timeout period in clock cycles")
                .Default(0);

            if (Symbols.NxxxLpi2cDma.Value)
            {
                NxxxLpi2c3Dma = this.Config<bool>("NXXX_LPI2C3_DMA")
                    .Prompt("Enable DMA for I2C3")
                    .Default(false);
            }

            NxxxLpi2c3Filtscl = this.Config<int>("NXXX_LPI2C3_FILTSCL")
                .Prompt("I2C master digital glitch filters for SCL input in clock cycles")
                .Default(0);

            NxxxLpi2c3Filtsda = this.Config<int>("NXXX_LPI2C3_FILTSDA")
                .Prompt("I2C master digital glitch filters for SDA input in clock cycles")
                .Default(0);
        }

        NxxxLpi2c4 = this.Config<bool>("NXXX_LPI2C4", isMenu: true)
            .Prompt("LPI2C4")
            .Default(false);
        if (Symbols.NxxxLpi2c4.Value)
        {
            Symbols.NxxxLpi2c.Value = true;
        }

        if (NxxxLpi2c4.Value)
        {
            NxxxLpi2c4Busyidle = this.Config<int>("NXXX_LPI2C4_BUSYIDLE")
                .Prompt("Bus idle timeout period in clock cycles")
                .Default(0);

            if (Symbols.NxxxLpi2cDma.Value)
            {
                NxxxLpi2c4Dma = this.Config<bool>("NXXX_LPI2C4_DMA")
                    .Prompt("Enable DMA for I2C4")
                    .Default(false);
            }

            NxxxLpi2c4Filtscl = this.Config<int>("NXXX_LPI2C4_FILTSCL")
                .Prompt("I2C master digital glitch filters for SCL input in clock cycles")
                .Default(0);

            NxxxLpi2c4Filtsda = this.Config<int>("NXXX_LPI2C4_FILTSDA")
                .Prompt("I2C master digital glitch filters for SDA input in clock cycles")
                .Default(0);
        }

        NxxxLpi2c5 = this.Config<bool>("NXXX_LPI2C5", isMenu: true)
            .Prompt("LPI2C5")
            .Default(false);
        if (Symbols.NxxxLpi2c5.Value)
        {
            Symbols.NxxxLpi2c.Value = true;
        }

        if (NxxxLpi2c5.Value)
        {
            NxxxLpi2c5Busyidle = this.Config<int>("NXXX_LPI2C5_BUSYIDLE")
                .Prompt("Bus idle timeout period in clock cycles")
                .Default(0);

            NxxxLpi2c5Filtscl = this.Config<int>("NXXX_LPI2C5_FILTSCL")
                .Prompt("I2C master digital glitch filters for SCL input in clock cycles")
                .Default(0);

            NxxxLpi2c5Filtsda = this.Config<int>("NXXX_LPI2C5_FILTSDA")
                .Prompt("I2C master digital glitch filters for SDA input in clock cycles")
                .Default(0);
        }

        NxxxLpi2c6 = this.Config<bool>("NXXX_LPI2C6", isMenu: true)
            .Prompt("LPI2C6")
            .Default(false);
        if (Symbols.NxxxLpi2c6.Value)
        {
            Symbols.NxxxLpi2c.Value = true;
        }

        if (NxxxLpi2c6.Value)
        {
            NxxxLpi2c6Busyidle = this.Config<int>("NXXX_LPI2C6_BUSYIDLE")
                .Prompt("Bus idle timeout period in clock cycles")
                .Default(0);

            NxxxLpi2c6Filtscl = this.Config<int>("NXXX_LPI2C6_FILTSCL")
                .Prompt("I2C master digital glitch filters for SCL input in clock cycles")
                .Default(0);

            NxxxLpi2c6Filtsda = this.Config<int>("NXXX_LPI2C6_FILTSDA")
                .Prompt("I2C master digital glitch filters for SDA input in clock cycles")
                .Default(0);
        }

        NxxxLpi2c7 = this.Config<bool>("NXXX_LPI2C7", isMenu: true)
            .Prompt("LPI2C7")
            .Default(false);
        if (Symbols.NxxxLpi2c7.Value)
        {
            Symbols.NxxxLpi2c.Value = true;
        }

        if (NxxxLpi2c7.Value)
        {
            NxxxLpi2c7Busyidle = this.Config<int>("NXXX_LPI2C7_BUSYIDLE")
                .Prompt("Bus idle timeout period in clock cycles")
                .Default(0);

            NxxxLpi2c7Filtscl = this.Config<int>("NXXX_LPI2C7_FILTSCL")
                .Prompt("I2C master digital glitch filters for SCL input in clock cycles")
                .Default(0);

            NxxxLpi2c7Filtsda = this.Config<int>("NXXX_LPI2C7_FILTSDA")
                .Prompt("I2C master digital glitch filters for SDA input in clock cycles")
                .Default(0);
        }
    }
}

internal sealed class McxNxxxLpi2cConfigurationMenu : Menu
{
    public Config<bool> NxxxLpi2cDma { get; private set; } = null!;
    public Config<int> NxxxLpi2cDmaMaxmsg { get; private set; } = null!;
    public Config<bool> NxxxLpi2cDyntimeo { get; private set; } = null!;
    public Config<int> NxxxLpi2cDyntimeoUsecperbyte { get; private set; } = null!;
    public Config<int> NxxxLpi2cDyntimeoStartstop { get; private set; } = null!;
    public Config<int> NxxxLpi2cTimeosec { get; private set; } = null!;
    public Config<int> NxxxLpi2cTimeoms { get; private set; } = null!;
    public Config<int> NxxxLpi2cTimeoticks { get; private set; } = null!;

    internal McxNxxxLpi2cConfigurationMenu() : base("LPI2C Configuration")
    {
        if (Symbols.NxxxLpi2c.Raw & Symbols.NxxxEdma.Raw & (RuleValue)(!Symbols.I2cPolled.Value))
        {
            NxxxLpi2cDma = this.Config<bool>("NXXX_LPI2C_DMA")
                .Prompt("I2C DMA Support")
                .Default(false)
                .Help("This option enables the DMA for I2C transfers.\nNote: The user can define CONFIG_I2C_DMAPRIO: a custom priority value\nfor the I2C dma streams, else the default priority level is set to\nmedium.");
        }

        if (NxxxLpi2cDma.Value)
        {
            NxxxLpi2cDmaMaxmsg = this.Config<int>("NXXX_LPI2C_DMA_MAXMSG")
                .Prompt("Maximum number messages that will be DMAed")
                .Default(8)
                .Help("This option sets the number of mesg that can be in a transfer.\nIt is used to allocate space for the 16 bit LPI2C commands\nthat will be DMA-ed to the LPI2C device.");
        }

        if (Symbols.NxxxLpi2c.Value)
        {
            NxxxLpi2cDyntimeo = this.Config<bool>("NXXX_LPI2C_DYNTIMEO")
                .Prompt("Use dynamic timeouts")
                .Default(false);
        }

        if (NxxxLpi2cDyntimeo.Value)
        {
            NxxxLpi2cDyntimeoUsecperbyte = this.Config<int>("NXXX_LPI2C_DYNTIMEO_USECPERBYTE")
                .Prompt("Timeout Microseconds per Byte")
                .Default(500);
        }

        if (NxxxLpi2cDyntimeo.Value)
        {
            NxxxLpi2cDyntimeoStartstop = this.Config<int>("NXXX_LPI2C_DYNTIMEO_STARTSTOP")
                .Prompt("Timeout for Start/Stop (Milliseconds)")
                .Default(1000);
        }

        if (Symbols.NxxxLpi2c.Value)
        {
            NxxxLpi2cTimeosec = this.Config<int>("NXXX_LPI2C_TIMEOSEC")
                .Prompt("Timeout seconds")
                .Default(0);
        }

        if (Symbols.NxxxLpi2c.Value && !NxxxLpi2cDyntimeo.Value)
        {
            NxxxLpi2cTimeoms = this.Config<int>("NXXX_LPI2C_TIMEOMS")
                .Prompt("Timeout Milliseconds")
                .Default(500);
        }

        if (Symbols.NxxxLpi2c.Value && !NxxxLpi2cDyntimeo.Value)
        {
            NxxxLpi2cTimeoticks = this.Config<int>("NXXX_LPI2C_TIMEOTICKS")
                .Prompt("Timeout for Done and Stop (ticks)")
                .Default(500);
        }
    }
}

internal sealed class McxNxxxLpuartConfigurationMenu : Menu
{
    public Config<bool> NxxxLpuartInvert { get; private set; } = null!;
    public Config<bool> NxxxLpuartSinglewire { get; private set; } = null!;
    public Config<int> NxxxSerialRxdmaBufferSize { get; private set; } = null!;

    internal McxNxxxLpuartConfigurationMenu() : base("LPUART Configuration")
    {
        NxxxLpuartInvert = this.Config<bool>("NXXX_LPUART_INVERT")
            .Prompt("Signal Invert Support")
            .Default(false);

        NxxxLpuartSinglewire = this.Config<bool>("NXXX_LPUART_SINGLEWIRE")
            .Prompt("Signal Wire Support")
            .Default(false);

        if (Symbols.Lpuart1Rxdma.Value || Symbols.Lpuart2Rxdma.Value || Symbols.Lpuart3Rxdma.Value || Symbols.Lpuart4Rxdma.Value || Symbols.Lpuart5Rxdma.Value || Symbols.Lpuart6Rxdma.Value || Symbols.Lpuart7Rxdma.Value || Symbols.Lpuart8Rxdma.Value || Symbols.Lpuart9Rxdma.Value)
        {
            NxxxSerialRxdmaBufferSize = this.Config<int>("NXXX_SERIAL_RXDMA_BUFFER_SIZE")
                .Prompt("RX DMA buffer size")
                .Default(32)
                .Help("The DMA buffer size when using RX DMA to emulate a FIFO.\n\nWhen streaming data, the generic serial layer will be called\nevery time the FIFO receives half this number of bytes.\n\nValue given here will be rounded up to next multiple of 32 bytes.");
        }
    }
}
