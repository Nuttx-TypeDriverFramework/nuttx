using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Arch.Arm.Src.Common.Stm32;

internal sealed class Stm32QspiMenu : Menu
{
    public enum DmaChannel { Value15, Value27 }
    public enum TransferTechnique { Polling, Interrupts, Dma }
    public enum BankSelection { Bank1, Bank2, Dual }
    public enum DmaPriority { Veryhigh, High, Medium, Low }
    public Choice<DmaChannel> SelectedDmaChannel { get; private set; } = null!;
    public Choice<TransferTechnique> SelectedTransferTechnique { get; private set; } = null!;
    public Choice<BankSelection> SelectedBankSelection { get; private set; } = null!;
    public Choice<DmaPriority> SelectedDmaPriority { get; private set; } = null!;
    public Config<int> Stm32QspiFlashSize { get; private set; } = null!;
    public Config<int> Stm32QspiFifoTheshold { get; private set; } = null!;
    public Config<int> Stm32QspiCsht { get; private set; } = null!;
    public Config<int> Stm32QspiDmathreshold { get; private set; } = null!;
    public Config<bool> Stm32QspiDmadebug { get; private set; } = null!;
    public Config<bool> Stm32QspiRegdebug { get; private set; } = null!;

    internal Stm32QspiMenu()
    {
        if (Symbols.ArchChipStm32l4.Value)
        {
            SelectedDmaChannel = this.Choice<DmaChannel>(choice =>
            {
                choice.Prompt("DMA Channel");
                choice.Default(DmaChannel.Value15);
                choice.Help("You can choose between two DMA channels for use with QSPI:\neither DMA1 channel 5, or DMA2 channel 7.\nIf you only see one choice here, it is probably because\nyou have not also enabled the associated DMA controller.");

                if (Symbols.Stm32Dma1.Value && !Symbols.Stm32Dmamux.Value)
                {
                    choice.Option(DmaChannel.Value15, "STM32_QSPI_DMA_CHAN_1_5", "DMA1 Channel 5")
                        .Help("Use DMA1 channel 5 for QSPI.");
                }

                if (Symbols.Stm32Dma2.Value && !Symbols.Stm32Dmamux.Value)
                {
                    choice.Option(DmaChannel.Value27, "STM32_QSPI_DMA_CHAN_2_7", "DMA2 Channel 7")
                        .Help("Use DMA2 channel 7 for QSPI.");
                }
            });
        }

        SelectedTransferTechnique = this.Choice<TransferTechnique>(choice =>
        {
            choice.Prompt("Transfer technique");
            choice.Default(TransferTechnique.Dma);
            choice.Help("You can choose between using polling, interrupts, or DMA to transfer data\nover the QSPI interface.");

            choice.Option(TransferTechnique.Polling, "STM32_QSPI_POLLING", "Polling")
                .Help("Use conventional register I/O with status polling to transfer data.");

            choice.Option(TransferTechnique.Interrupts, "STM32_QSPI_INTERRUPTS", "Interrupts")
                .Help("User interrupt driven I/O transfers.");

            if (Symbols.Stm32Dma.Value)
            {
                choice.Option(TransferTechnique.Dma, "STM32_QSPI_DMA", "DMA")
                    .Help("Use DMA to improve QSPI transfer performance.");
            }
        });

        SelectedBankSelection = this.Choice<BankSelection>(choice =>
        {
            choice.Prompt("Bank selection");
            choice.Default(BankSelection.Bank1);
            choice.Help("You can choose between using polling, interrupts, or DMA to transfer data\nover the QSPI interface.");

            choice.Option(BankSelection.Bank1, "STM32_QSPI_MODE_BANK1", "Bank 1");

            choice.Option(BankSelection.Bank2, "STM32_QSPI_MODE_BANK2", "Bank 2");

            choice.Option(BankSelection.Dual, "STM32_QSPI_MODE_DUAL", "Dual Bank");
        });

        if (SelectedTransferTechnique.Is(TransferTechnique.Dma) && Symbols.Stm32Dma.Value)
        {
            SelectedDmaPriority = this.Choice<DmaPriority>(choice =>
            {
                choice.Prompt("DMA Priority");
                choice.Default(DmaPriority.Medium);
                choice.Help("The DMA controller supports priority levels.  You are probably fine\nwith the default of 'medium' except for special cases.  In the event\nof contention between to channels at the same priority, the lower\nnumbered channel has hardware priority over the higher numbered one.");

                if (Symbols.Stm32Dma.Value)
                {
                    choice.Option(DmaPriority.Veryhigh, "STM32_QSPI_DMAPRIORITY_VERYHIGH", "Very High priority")
                        .Help("'Highest' priority.");
                }

                if (Symbols.Stm32Dma.Value)
                {
                    choice.Option(DmaPriority.High, "STM32_QSPI_DMAPRIORITY_HIGH", "High priority")
                        .Help("'High' priority.");
                }

                if (Symbols.Stm32Dma.Value)
                {
                    choice.Option(DmaPriority.Medium, "STM32_QSPI_DMAPRIORITY_MEDIUM", "Medium priority")
                        .Help("'Medium' priority.");
                }

                if (Symbols.Stm32Dma.Value)
                {
                    choice.Option(DmaPriority.Low, "STM32_QSPI_DMAPRIORITY_LOW", "Low priority")
                        .Help("'Low' priority.");
                }
            });
        }

        Stm32QspiFlashSize = this.Config<int>("STM32_QSPI_FLASH_SIZE")
            .Prompt("Size of attached serial flash, bytes")
            .Default(16777216)
            .Range(static () => RuleValue.From("1"), static () => RuleValue.From("2147483647"), when: static () => Symbols.ArchChipStm32l4.Value && Symbols.Stm32Qspi.Value)
            .Range(static () => RuleValue.From("1"), static () => RuleValue.From("2147483648"), when: static () => Symbols.Stm32CommonF7H7.Value && Symbols.Stm32Qspi.Value || Symbols.ArchChipStm32h5.Value && Symbols.Stm32Qspi1.Value)
            .Help("The STM32F7 QSPI peripheral requires the size of the Flash be specified");

        Stm32QspiFifoTheshold = this.Config<int>("STM32_QSPI_FIFO_THESHOLD")
            .Prompt("Number of bytes before asserting FIFO threshold flag")
            .Default(4)
            .Range(static () => RuleValue.From("1"), static () => RuleValue.From("16"), when: static () => Symbols.Stm32CommonF7H7.Value && Symbols.Stm32Qspi.Value || Symbols.ArchChipStm32l4.Value && Symbols.Stm32Qspi.Value)
            .Range(static () => RuleValue.From("1"), static () => RuleValue.From("32"), when: static () => Symbols.ArchChipStm32h5.Value && Symbols.Stm32Qspi1.Value)
            .Help("The STM32F7 QSPI peripheral requires that the FIFO threshold be specified\nI would leave it at the default value of 4 unless you know what you are doing.");

        Stm32QspiCsht = this.Config<int>("STM32_QSPI_CSHT")
            .Prompt("Number of cycles Chip Select must be inactive between transactions")
            .Default(5, when: static () => Symbols.ArchChipStm32h5.Value && Symbols.Stm32Qspi1.Value)
            .Default(1)
            .Range(static () => RuleValue.From("1"), static () => RuleValue.From("8"), when: static () => Symbols.Stm32CommonF7H7.Value && Symbols.Stm32Qspi.Value || Symbols.ArchChipStm32l4.Value && Symbols.Stm32Qspi.Value)
            .Range(static () => RuleValue.From("1"), static () => RuleValue.From("64"), when: static () => Symbols.ArchChipStm32h5.Value && Symbols.Stm32Qspi1.Value)
            .Help("The STM32F7 QSPI peripheral requires that it be specified the minimum number\nof AHB cycles that Chip Select be held inactive between transactions.");

        if (SelectedTransferTechnique.Is(TransferTechnique.Dma))
        {
            Stm32QspiDmathreshold = this.Config<int>("STM32_QSPI_DMATHRESHOLD")
                .Prompt("QSPI DMA threshold")
                .Default(4)
                .Help("When QSPI DMA is enabled, small DMA transfers will still be performed\nby polling logic.  This value is the threshold below which transfers\nwill still be performed by conventional register status polling.");
        }

        if (SelectedTransferTechnique.Is(TransferTechnique.Dma) && Symbols.DebugSpi.Value && Symbols.DebugDma.Value)
        {
            Stm32QspiDmadebug = this.Config<bool>("STM32_QSPI_DMADEBUG")
                .Prompt("QSPI DMA transfer debug")
                .Help("Enable special debug instrumentation to analyze QSPI DMA data transfers.\nThis logic is as non-invasive as possible:  It samples DMA\nregisters at key points in the data transfer and then dumps all of\nthe registers at the end of the transfer.");
        }

        if (Symbols.DebugSpiInfo.Value)
        {
            Stm32QspiRegdebug = this.Config<bool>("STM32_QSPI_REGDEBUG")
                .Prompt("QSPI Register level debug")
                .Help("Output detailed register-level QSPI device debug information.\nRequires also CONFIG_DEBUG_SPI_INFO.");
        }
    }
}
