using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Arch.Arm.Src.Common.Stm32;

internal sealed class Stm32SpiMenu : Menu
{
    public Config<bool> Stm32SpiDma { get; private set; } = null!;
    public Config<bool> Stm32SpiInterrupts { get; private set; } = null!;
    public Config<bool> Stm32Spi1Dma { get; private set; } = null!;
    public Config<int> Stm32Spi1DmaBuffer { get; private set; } = null!;
    public Config<int> Stm32SpiDmathreshold { get; private set; } = null!;
    public Config<bool> Stm32Spi2Dma { get; private set; } = null!;
    public Config<int> Stm32Spi2DmaBuffer { get; private set; } = null!;
    public Config<bool> Stm32Spi3Dma { get; private set; } = null!;
    public Config<int> Stm32Spi3DmaBuffer { get; private set; } = null!;
    public Config<bool> Stm32Spi4Dma { get; private set; } = null!;
    public Config<int> Stm32Spi4DmaBuffer { get; private set; } = null!;
    public Config<bool> Stm32Spi5Dma { get; private set; } = null!;
    public Config<int> Stm32Spi5DmaBuffer { get; private set; } = null!;
    public Config<bool> Stm32Spi6Dma { get; private set; } = null!;
    public Config<int> Stm32Spi1Commtype { get; private set; } = null!;
    public Config<int> Stm32Spi2Commtype { get; private set; } = null!;
    public Config<int> Stm32Spi3Commtype { get; private set; } = null!;
    public Config<int> Stm32Spi6DmaBuffer { get; private set; } = null!;
    public Config<int> Stm32Spi4Commtype { get; private set; } = null!;
    public Config<int> Stm32Spi5Commtype { get; private set; } = null!;
    public Config<int> Stm32Spi6Commtype { get; private set; } = null!;
    public Stm32SpiI2sConfigurationMenu2 I2sConfiguration { get; private set; } = null!;

    internal Stm32SpiMenu()
    {
        if (Symbols.Stm32HaveSpiCoreDma.Value)
        {
            Stm32SpiDma = this.Config<bool>("STM32_SPI_DMA");
        }

        if (Symbols.Stm32Spi.Value)
        {
            if (Symbols.Stm32CommonFullFeatured.Value || Symbols.ArchChipStm32wl5.Value || Symbols.ArchChipStm32wb.Value && (Symbols.Stm32Spi1.Value || Symbols.Stm32Spi2.Value))
            {
                Stm32SpiInterrupts = this.Config<bool>("STM32_SPI_INTERRUPTS")
                    .Prompt("Interrupt driver SPI")
                    .Help("Select to enable interrupt driven SPI support. Non-interrupt-driven,\npoll-waiting is recommended if the interrupt rate would be to high in\nthe interrupt driven case.");
            }
        }

        if (Symbols.Stm32Spi.Value && Symbols.Stm32Spi1.Value)
        {
            if (Symbols.Stm32HaveSpiDmaFamilyWl5.Raw & !Symbols.Stm32SpiInterrupt.Raw | (RuleValue)(Symbols.Stm32CommonF0L0G0C0.Value && !Stm32SpiInterrupts.Value))
            {
                Stm32Spi1Dma = this.Config<bool>("STM32_SPI1_DMA")
                    .Prompt("SPI1 DMA")
                    .Help("Use DMA to improve SPI1 transfer performance.  Cannot be used with STM32_SPI_INTERRUPT.");
                if (Symbols.Stm32Spi1Dma.Value)
                {
                    Symbols.Stm32SpiDma.Value = true;
                }
            }
        }

        if ((Symbols.Stm32CommonLegacy.Value || Symbols.Stm32CommonF7H7H5.Value || Symbols.ArchChipStm32wl5.Value) && Stm32Spi1Dma.Value)
        {
            Stm32Spi1DmaBuffer = this.Config<int>("STM32_SPI1_DMA_BUFFER")
                .Prompt("SPI1 DMA buffer size")
                .Default(0)
                .Help("Add a properly aligned DMA buffer for RX and TX DMA for SPI1.");
        }

        if ((Symbols.Stm32CommonLegacy.Value || Symbols.Stm32CommonF7H7H5.Value || Symbols.ArchChipStm32wl5.Value) && Stm32SpiDma.Value)
        {
            Stm32SpiDmathreshold = this.Config<int>("STM32_SPI_DMATHRESHOLD")
                .Prompt("SPI DMA threshold")
                .Default(4)
                .Help("When SPI DMA is enabled, small DMA transfers will still be performed\nby polling logic.  But we need a threshold value to determine what\nis small.");
        }

        if (Symbols.Stm32Spi.Value && Symbols.Stm32Spi2.Value)
        {
            if (Symbols.Stm32HaveSpiDmaFamily.Raw & !Symbols.Stm32SpiInterrupt.Raw | (RuleValue)(Symbols.Stm32CommonF0L0G0C0.Value && !Stm32SpiInterrupts.Value))
            {
                Stm32Spi2Dma = this.Config<bool>("STM32_SPI2_DMA")
                    .Prompt("SPI2 DMA")
                    .Help("Use DMA to improve SPI2 transfer performance.  Cannot be used with STM32_SPI_INTERRUPT.");
                if (Symbols.Stm32Spi2Dma.Value)
                {
                    Symbols.Stm32SpiDma.Value = true;
                }
            }
        }

        if ((Symbols.Stm32CommonLegacy.Value || Symbols.Stm32CommonF7H7H5.Value) && Stm32Spi2Dma.Value)
        {
            Stm32Spi2DmaBuffer = this.Config<int>("STM32_SPI2_DMA_BUFFER")
                .Prompt("SPI2 DMA buffer size")
                .Default(0)
                .Help("Add a properly aligned DMA buffer for RX and TX DMA for SPI2.");
        }

        if (Symbols.Stm32Spi.Value && Symbols.Stm32Spi3.Value)
        {
            if (Symbols.Stm32HaveSpiDmaFamily.Raw & !Symbols.Stm32SpiInterrupt.Raw | (RuleValue)(Symbols.Stm32CommonF0L0G0C0.Value && !Stm32SpiInterrupts.Value))
            {
                Stm32Spi3Dma = this.Config<bool>("STM32_SPI3_DMA")
                    .Prompt("SPI3 DMA")
                    .Help("Use DMA to improve SPI3 transfer performance.  Cannot be used with STM32_SPI_INTERRUPT.");
                if (Symbols.Stm32Spi3Dma.Value)
                {
                    Symbols.Stm32SpiDma.Value = true;
                }
            }
        }

        if ((Symbols.Stm32CommonLegacy.Value || Symbols.Stm32CommonF7H7H5.Value) && Stm32Spi3Dma.Value)
        {
            Stm32Spi3DmaBuffer = this.Config<int>("STM32_SPI3_DMA_BUFFER")
                .Prompt("SPI3 DMA buffer size")
                .Default(0)
                .Help("Add a properly aligned DMA buffer for RX and TX DMA for SPI3.");
        }

        if ((RuleValue)((Symbols.Stm32CommonLegacy.Value || Symbols.Stm32CommonF7H7H5.Value) && Symbols.Stm32Spi.Value && Symbols.Stm32Spi4.Value) & !Symbols.Stm32SpiInterrupt.Raw)
        {
            Stm32Spi4Dma = this.Config<bool>("STM32_SPI4_DMA")
                .Prompt("SPI4 DMA")
                .Help("Use DMA to improve SPI4 transfer performance.  Cannot be used with STM32_SPI_INTERRUPT.");
            if (Symbols.Stm32Spi4Dma.Value)
            {
                Symbols.Stm32SpiDma.Value = true;
            }
        }

        if ((Symbols.Stm32CommonLegacy.Value || Symbols.Stm32CommonF7H7H5.Value) && Stm32Spi4Dma.Value)
        {
            Stm32Spi4DmaBuffer = this.Config<int>("STM32_SPI4_DMA_BUFFER")
                .Prompt("SPI4 DMA buffer size")
                .Default(0)
                .Help("Add a properly aligned DMA buffer for RX and TX DMA for SPI4.");
        }

        if ((RuleValue)((Symbols.Stm32CommonLegacy.Value || Symbols.Stm32CommonF7H7H5.Value) && Symbols.Stm32Spi.Value && Symbols.Stm32Spi5.Value) & !Symbols.Stm32SpiInterrupt.Raw)
        {
            Stm32Spi5Dma = this.Config<bool>("STM32_SPI5_DMA")
                .Prompt("SPI5 DMA")
                .Help("Use DMA to improve SPI5 transfer performance.  Cannot be used with STM32_SPI_INTERRUPT.");
            if (Symbols.Stm32Spi5Dma.Value)
            {
                Symbols.Stm32SpiDma.Value = true;
            }
        }

        if ((Symbols.Stm32CommonLegacy.Value || Symbols.Stm32CommonF7H7H5.Value) && Stm32Spi5Dma.Value)
        {
            Stm32Spi5DmaBuffer = this.Config<int>("STM32_SPI5_DMA_BUFFER")
                .Prompt("SPI5 DMA buffer size")
                .Default(0)
                .Help("Add a properly aligned DMA buffer for RX and TX DMA for SPI5.");
        }

        if ((RuleValue)((Symbols.Stm32CommonLegacy.Value || Symbols.Stm32CommonF7H7H5.Value) && Symbols.Stm32Spi.Value && Symbols.Stm32Spi6.Value) & !Symbols.Stm32SpiInterrupt.Raw)
        {
            Stm32Spi6Dma = this.Config<bool>("STM32_SPI6_DMA")
                .Prompt("SPI6 DMA")
                .Help("Use DMA to improve SPI6 transfer performance.  Cannot be used with STM32_SPI_INTERRUPT.");
            if (Symbols.Stm32Spi6Dma.Value)
            {
                Symbols.Stm32SpiDma.Value = true;
            }
        }

        if ((Symbols.Stm32CommonF0L0G0C0.Value || Symbols.Stm32CommonH7H5.Value) && Symbols.Stm32Spi.Value && Symbols.Stm32Spi1.Value)
        {
            Stm32Spi1Commtype = this.Config<int>("STM32_SPI1_COMMTYPE")
                .Prompt("SPI1 Operation mode")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("3"))
                .Help("Select full-duplex (0), simplex tx (1), simplex rx (2) or half-duplex (3)");
        }

        if ((Symbols.Stm32CommonF0L0G0C0.Value || Symbols.Stm32CommonH7H5.Value) && Symbols.Stm32Spi.Value && Symbols.Stm32Spi2.Value)
        {
            Stm32Spi2Commtype = this.Config<int>("STM32_SPI2_COMMTYPE")
                .Prompt("SPI2 Operation mode")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("3"))
                .Help("Select full-duplex (0), simplex tx (1), simplex rx (2) or half-duplex (3)");
        }

        if ((Symbols.Stm32CommonF0L0G0C0.Value || Symbols.Stm32CommonH7H5.Value) && Symbols.Stm32Spi.Value && Symbols.Stm32Spi3.Value)
        {
            Stm32Spi3Commtype = this.Config<int>("STM32_SPI3_COMMTYPE")
                .Prompt("SPI3 Operation mode")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("3"))
                .Help("Select full-duplex (0), simplex tx (1), simplex rx (2) or half-duplex (3)");
        }

        if (Symbols.Stm32CommonF7H7H5.Value && Stm32Spi6Dma.Value)
        {
            Stm32Spi6DmaBuffer = this.Config<int>("STM32_SPI6_DMA_BUFFER")
                .Prompt("SPI6 DMA buffer size")
                .Default(0)
                .Help("Add a properly aligned DMA buffer for RX and TX DMA for SPI6.");
        }

        if (Symbols.Stm32CommonH7H5.Value && Symbols.Stm32Spi.Value && Symbols.Stm32Spi4.Value)
        {
            Stm32Spi4Commtype = this.Config<int>("STM32_SPI4_COMMTYPE")
                .Prompt("SPI4 Operation mode")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("3"))
                .Help("Select full-duplex (0), simplex tx (1), simplex rx (2) or half-duplex (3)");
        }

        if (Symbols.Stm32CommonH7H5.Value && Symbols.Stm32Spi.Value && Symbols.Stm32Spi5.Value)
        {
            Stm32Spi5Commtype = this.Config<int>("STM32_SPI5_COMMTYPE")
                .Prompt("SPI5 Operation mode")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("3"))
                .Help("Select full-duplex (0), simplex tx (1), simplex rx (2) or half-duplex (3)");
        }

        if (Symbols.Stm32CommonH7H5.Value && Symbols.Stm32Spi.Value && Symbols.Stm32Spi6.Value)
        {
            Stm32Spi6Commtype = this.Config<int>("STM32_SPI6_COMMTYPE")
                .Prompt("SPI6 Operation mode")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("3"))
                .Help("Select full-duplex (0), simplex tx (1), simplex rx (2) or half-duplex (3)");
        }

        if (Symbols.Stm32I2s.Value)
        {
            I2sConfiguration = this.Add(new Stm32SpiI2sConfigurationMenu2());
        }
    }
}

internal sealed class Stm32SpiI2sConfigurationMenu2 : Menu
{
    public Config<bool> Stm32Spi2s2Dma { get; private set; } = null!;
    public Config<int> Stm32Spi2s2DmaBuffer { get; private set; } = null!;
    public Config<int> Stm32I2sMaxinflight { get; private set; } = null!;
    public Config<int> Stm32I2s3Datalen { get; private set; } = null!;
    public Config<bool> Stm32I2s1Mck { get; private set; } = null!;
    public Config<bool> Stm32I2s1Rx { get; private set; } = null!;
    public Config<bool> Stm32I2s1Tx { get; private set; } = null!;
    public Config<int> Stm32I2s1Datalen { get; private set; } = null!;
    public Config<bool> Stm32I2s2Mck { get; private set; } = null!;
    public Config<bool> Stm32I2s2Rx { get; private set; } = null!;
    public Config<bool> Stm32I2s2Tx { get; private set; } = null!;
    public Config<int> Stm32I2s2Datalen { get; private set; } = null!;
    public Config<bool> Stm32I2s3Mck { get; private set; } = null!;
    public Config<bool> Stm32I2s3Rx { get; private set; } = null!;
    public Config<bool> Stm32I2s3Tx { get; private set; } = null!;
    public Config<bool> Stm32I2sDmadebug { get; private set; } = null!;
    public Config<bool> Stm32I2sRegdebug { get; private set; } = null!;
    public Config<bool> Stm32I2spll { get; private set; } = null!;
    public Config<bool> Stm32I2sMck { get; private set; } = null!;

    internal Stm32SpiI2sConfigurationMenu2() : base("I2S Configuration")
    {
        if (Symbols.Stm32Spi2.Raw & !Symbols.Stm32SpiInterrupt.Raw)
        {
            Stm32Spi2s2Dma = this.Config<bool>("STM32_SPI2S2_DMA")
                .Prompt("SPI2S2 DMA")
                .Help("Use DMA to improve SPI2S2 transfer performance. Cannot be used with\nSTM32_SPI_INTERRUPT.");
            if (Symbols.Stm32Spi2s2Dma.Value)
            {
                Symbols.Stm32SpiDma.Value = true;
            }
        }

        if (Stm32Spi2s2Dma.Value)
        {
            Stm32Spi2s2DmaBuffer = this.Config<int>("STM32_SPI2S2_DMA_BUFFER")
                .Prompt("SPI2S2 DMA buffer size")
                .Default(0)
                .Help("Add a properly aligned DMA buffer for RX and TX DMA for SPI2S2.");
        }

        if (Symbols.Stm32CommonLegacy.Value && Symbols.Stm32I2s3.Value || Symbols.ArchChipStm32f7.Value && Symbols.Stm32I2s.Value)
        {
            Stm32I2sMaxinflight = this.Config<int>("STM32_I2S_MAXINFLIGHT")
                .Prompt("I2S queue size")
                .Default(16)
                .Help("This is the total number of transfers, both RX and TX, that can be\nenqueue before the caller is required to wait.  This setting\ndetermines the number certain queue data structures that will be\npre-allocated.");
        }

        if (Symbols.Stm32CommonLegacy.Value && Symbols.Stm32I2s3.Value || Symbols.ArchChipStm32f7.Value && Symbols.Stm32I2s.Value && Symbols.Stm32I2s3.Value)
        {
            Stm32I2s3Datalen = this.Config<int>("STM32_I2S3_DATALEN")
                .Prompt("Data width (bits)")
                .Default(16)
                .Help("Data width in bits.  This is a default value and may be change\nvia the I2S interface");
        }

        if (Symbols.ArchChipStm32f7.Value && Symbols.Stm32I2s1.Value)
        {
            Stm32I2s1Mck = this.Config<bool>("STM32_I2S1_MCK")
                .Prompt("I2S1_MCK")
                .Help("TBD.");
        }

        if (Symbols.ArchChipStm32f7.Value && Symbols.Stm32I2s1.Value)
        {
            Stm32I2s1Rx = this.Config<bool>("STM32_I2S1_RX")
                .Prompt("Enable I2S1 receiver")
                .Help("Enable I2S receipt logic");
        }

        if (Symbols.ArchChipStm32f7.Value && Symbols.Stm32I2s1.Value)
        {
            Stm32I2s1Tx = this.Config<bool>("STM32_I2S1_TX")
                .Prompt("Enable I2S1 transmitter")
                .Help("Enable I2S transmission logic");
        }

        if (Symbols.ArchChipStm32f7.Value && Symbols.Stm32I2s1.Value)
        {
            Stm32I2s1Datalen = this.Config<int>("STM32_I2S1_DATALEN")
                .Prompt("I2S1 Data width (bits)")
                .Default(16)
                .Help("Data width in bits. This is a default value and may be changed via\nthe I2S interface.");
        }

        if (Symbols.ArchChipStm32f7.Value && Symbols.Stm32I2s2.Value)
        {
            Stm32I2s2Mck = this.Config<bool>("STM32_I2S2_MCK")
                .Prompt("I2S2_MCK")
                .Help("TBD.");
        }

        if (Symbols.ArchChipStm32f7.Value && Symbols.Stm32I2s2.Value)
        {
            Stm32I2s2Rx = this.Config<bool>("STM32_I2S2_RX")
                .Prompt("Enable I2S2 receiver")
                .Help("Enable I2S receipt logic");
        }

        if (Symbols.ArchChipStm32f7.Value && Symbols.Stm32I2s2.Value)
        {
            Stm32I2s2Tx = this.Config<bool>("STM32_I2S2_TX")
                .Prompt("Enable I2S2 transmitter")
                .Help("Enable I2S transmission logic");
        }

        if (Symbols.ArchChipStm32f7.Value && Symbols.Stm32I2s2.Value)
        {
            Stm32I2s2Datalen = this.Config<int>("STM32_I2S2_DATALEN")
                .Prompt("I2S2 Data width (bits)")
                .Default(16)
                .Help("Data width in bits. This is a default value and may be changed via\nthe I2S interface.");
        }

        if (Symbols.ArchChipStm32f7.Value && Symbols.Stm32I2s3.Value)
        {
            Stm32I2s3Mck = this.Config<bool>("STM32_I2S3_MCK")
                .Prompt("I2S3_MCK")
                .Help("TBD.");
        }

        if (Symbols.Stm32CommonLegacy.Value && Symbols.Stm32I2s3.Value || Symbols.ArchChipStm32f7.Value && Symbols.Stm32I2s.Value && Symbols.Stm32I2s3.Value)
        {
            Stm32I2s3Rx = this.Config<bool>("STM32_I2S3_RX")
                .Prompt("Enable I2S receiver")
                .Help("Enable I2S receipt logic");
        }

        if (Symbols.Stm32CommonLegacy.Value && Symbols.Stm32I2s3.Value || Symbols.ArchChipStm32f7.Value && Symbols.Stm32I2s.Value && Symbols.Stm32I2s3.Value)
        {
            Stm32I2s3Tx = this.Config<bool>("STM32_I2S3_TX")
                .Prompt("Enable I2S transmitter")
                .Help("Enable I2S transmission logic");
        }

        if (Symbols.Stm32CommonLegacy.Value && Symbols.Stm32I2s3.Value && Symbols.DebugDma.Value || Symbols.ArchChipStm32f7.Value && Symbols.Stm32I2s.Value && Symbols.DebugDma.Value)
        {
            Stm32I2sDmadebug = this.Config<bool>("STM32_I2S_DMADEBUG")
                .Prompt("I2S DMA transfer debug")
                .Help("Enable special debug instrumentation analyze I2S DMA data transfers.\nThis logic is as non-invasive as possible:  It samples DMA\nregisters at key points in the data transfer and then dumps all of\nthe registers at the end of the transfer.");
        }

        if ((RuleValue)(Symbols.Stm32CommonLegacy.Value && Symbols.Stm32I2s3.Value) & Symbols.Debug.Raw | (RuleValue)(Symbols.ArchChipStm32f7.Value && Symbols.Stm32I2s.Value) & Symbols.Debug.Raw)
        {
            Stm32I2sRegdebug = this.Config<bool>("STM32_I2S_REGDEBUG")
                .Prompt("SSC Register level debug")
                .Help("Output detailed register-level SSC device debug information.\nVery invasive! Requires also DEBUG.");
        }

        if (Symbols.Stm32HaveI2spll.Value)
        {
            Stm32I2spll = this.Config<bool>("STM32_I2SPLL")
                .Prompt("I2SPLL")
                .Default(false)
                .Help("The STM32F446 has a separate PLL for the I2S block.\nSet this true and provide configuration parameters in\nboard.h to use this PLL.");
        }

        if (Symbols.Stm32I2s3.Value)
        {
            Stm32I2sMck = this.Config<bool>("STM32_I2S_MCK")
                .Prompt("I2S_MCK")
                .Default(false)
                .Help("TBD.");
        }
    }
}
