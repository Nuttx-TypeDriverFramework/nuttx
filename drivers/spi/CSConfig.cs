using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Drivers.Spi;

internal sealed class SpiMenu : Menu
{
    public enum SimulatedSpiFlashSize { Value1m, Value8m, Value32m, Value64m, Value128m }
    public enum SimulatedQspiFlashSize { Value1m, Value8m, Value32m, Value64m, Value128m }
    public Config<bool> ArchHaveSpiCrcgeneration { get; private set; } = null!;
    public Config<bool> ArchHaveSpiCsControl { get; private set; } = null!;
    public Config<bool> ArchHaveSpiBitorder { get; private set; } = null!;
    public Config<bool> ArchHaveQspiBitorder { get; private set; } = null!;
    public Config<bool> ArchHaveQspiWordReverse { get; private set; } = null!;
    public Config<bool> Spi { get; private set; } = null!;
    public Config<bool> SpiSlave { get; private set; } = null!;
    public Config<bool> SpiSlaveDriver { get; private set; } = null!;
    public Config<int> SpiSlaveDriverMode { get; private set; } = null!;
    public Config<int> SpiSlaveDriverWidth { get; private set; } = null!;
    public Config<int> SpiSlaveDriverBufferSize { get; private set; } = null!;
    public Config<bool> SpiSlaveDriverColorizeTxBuffer { get; private set; } = null!;
    public Config<Hex> SpiSlaveDriverColorizePattern { get; private set; } = null!;
    public Config<int> SpiSlaveDriverColorizeNumBytes { get; private set; } = null!;
    public Config<bool> SpiSlaveDma { get; private set; } = null!;
    public Config<bool> SpiExchange { get; private set; } = null!;
    public Config<bool> SpiCmddata { get; private set; } = null!;
    public Config<bool> SpiCallback { get; private set; } = null!;
    public Config<bool> SpiHwfeatures { get; private set; } = null!;
    public Config<bool> SpiCrcgeneration { get; private set; } = null!;
    public Config<bool> SpiCsControl { get; private set; } = null!;
    public Config<bool> SpiBitorder { get; private set; } = null!;
    public Config<bool> QspiHwfeatures { get; private set; } = null!;
    public Config<bool> QspiBitorder { get; private set; } = null!;
    public Config<bool> QspiWordReverse { get; private set; } = null!;
    public Config<bool> SpiDelayControl { get; private set; } = null!;
    public Config<bool> SpiTrigger { get; private set; } = null!;
    public Config<bool> SpiDriver { get; private set; } = null!;
    public Config<bool> SpiIce40 { get; private set; } = null!;
    public Config<bool> SpiBitbang { get; private set; } = null!;
    public Config<bool> SpiBitbangVarwidth { get; private set; } = null!;
    public Config<bool> SpiFlash { get; private set; } = null!;
    public Choice<SimulatedSpiFlashSize> SelectedSimulatedSpiFlashSize { get; private set; } = null!;
    public Config<int> SpiFlashSectorsize { get; private set; } = null!;
    public Config<int> SpiFlashSubsectorsize { get; private set; } = null!;
    public Config<bool> SpiFlashM25p { get; private set; } = null!;
    public Config<bool> SpiFlashSst26 { get; private set; } = null!;
    public Config<bool> SpiFlashW25 { get; private set; } = null!;
    public Config<bool> SpiFlashCustom { get; private set; } = null!;
    public Config<Hex> SpiFlashManufacturer { get; private set; } = null!;
    public Config<Hex> SpiFlashMemoryType { get; private set; } = null!;
    public Config<Hex> SpiFlashCapacity { get; private set; } = null!;
    public Config<int> SpiFlashPagesize { get; private set; } = null!;
    public Config<bool> QspiFlash { get; private set; } = null!;
    public Choice<SimulatedQspiFlashSize> SelectedSimulatedQspiFlashSize { get; private set; } = null!;
    public Config<Hex> QspiFlashManufacturer { get; private set; } = null!;
    public Config<Hex> QspiFlashMemoryType { get; private set; } = null!;
    public Config<int> QspiFlashSectorsize { get; private set; } = null!;
    public Config<int> QspiFlashSubsectorsize { get; private set; } = null!;
    public Config<int> QspiFlashPagesize { get; private set; } = null!;

    internal SpiMenu()
    {
        ArchHaveSpiCrcgeneration = this.Config<bool>("ARCH_HAVE_SPI_CRCGENERATION")
            .Default(false);

        ArchHaveSpiCsControl = this.Config<bool>("ARCH_HAVE_SPI_CS_CONTROL")
            .Default(false);

        ArchHaveSpiBitorder = this.Config<bool>("ARCH_HAVE_SPI_BITORDER")
            .Default(false);

        ArchHaveQspiBitorder = this.Config<bool>("ARCH_HAVE_QSPI_BITORDER")
            .Default(false);

        ArchHaveQspiWordReverse = this.Config<bool>("ARCH_HAVE_QSPI_WORD_REVERSE")
            .Default(false);

        Spi = this.Config<bool>("SPI", isMenu: true)
            .Prompt("SPI Driver Support")
            .Default(false)
            .Help("This selection enables selection of common SPI options.  This option\nshould be enabled by all platforms that support SPI interfaces.\nSee include/nuttx/spi/spi.h for further SPI driver information.");

        if (Spi.Value)
        {
            SpiSlave = this.Config<bool>("SPI_SLAVE")
                .Prompt("SPI Slave")
                .Default(false)
                .Help("Enable support for SPI Slave features");

            if (SpiSlave.Value)
            {
                SpiSlaveDriver = this.Config<bool>("SPI_SLAVE_DRIVER")
                    .Prompt("SPI Slave character driver")
                    .Default(false)
                    .Help("Built-in support for a character driver at /dev/spislv[N] that may be\nused to perform SPI bus transfers from applications.\nThe intent of this driver is to support SPI Slave testing.");

                if (SpiSlaveDriver.Value)
                {
                    SpiSlaveDriverMode = this.Config<int>("SPI_SLAVE_DRIVER_MODE")
                        .Prompt("SPI Slave character driver default mode")
                        .Default(0)
                        .Help("Default SPI Slave character driver mode, where:\n0 = CPOL=0, CPHA=0\n1 = CPOL=0, CPHA=1\n2 = CPOL=1, CPHA=0\n3 = CPOL=1, CPHA=1");

                    SpiSlaveDriverWidth = this.Config<int>("SPI_SLAVE_DRIVER_WIDTH")
                        .Prompt("SPI Slave character driver default bit width")
                        .Default(8)
                        .Help("Number of bits per SPI Slave transfer (default 8).");

                    SpiSlaveDriverBufferSize = this.Config<int>("SPI_SLAVE_DRIVER_BUFFER_SIZE")
                        .Prompt("SPI Slave character driver TX and RX buffer sizes")
                        .Default(128)
                        .Help("Size of the internal TX and RX buffers of the SPI Slave\ncharacter driver.");

                    SpiSlaveDriverColorizeTxBuffer = this.Config<bool>("SPI_SLAVE_DRIVER_COLORIZE_TX_BUFFER")
                        .Prompt("SPI Slave character driver colorize TX buffer")
                        .Default(false)
                        .Help("Initialize entries of the TX buffer with a given pattern.\nIf the SPI Slave controller performs a call to \"getdata\" API during\nthe \"bind\" operation, the colorized buffer may be sent as part of the\nfirst TX transfer of the SPI Slave controller.\nThis feature might be useful for a quick communication test between\nMaster and Slave.");

                    if (SpiSlaveDriverColorizeTxBuffer.Value)
                    {
                        SpiSlaveDriverColorizePattern = this.Config<Hex>("SPI_SLAVE_DRIVER_COLORIZE_PATTERN")
                            .Prompt("SPI Slave character driver colorize pattern")
                            .Default(static () => RuleValue.From("0xa5"))
                            .Help("Pattern to be used as the coloration of the TX buffer.");
                    }

                    if (SpiSlaveDriverColorizeTxBuffer.Value)
                    {
                        SpiSlaveDriverColorizeNumBytes = this.Config<int>("SPI_SLAVE_DRIVER_COLORIZE_NUM_BYTES")
                            .Prompt("SPI Slave character driver colorize number of bytes")
                            .Default(4)
                            .Help("Number of bytes of the TX buffer to be colorized.");
                    }
                }

                if (Symbols.ArchDma.Value && Symbols.Experimental.Value)
                {
                    SpiSlaveDma = this.Config<bool>("SPI_SLAVE_DMA")
                        .Prompt("SPI Slave DMA")
                        .Default(false)
                        .Help("Enable support for DMA data transfers (not yet implemented).");
                }
            }

            SpiExchange = this.Config<bool>("SPI_EXCHANGE")
                .Prompt("SPI exchange")
                .Default(true)
                .Help("Driver supports a single exchange method (vs a recvblock() and\nsndblock() methods).");

            SpiCmddata = this.Config<bool>("SPI_CMDDATA")
                .Prompt("SPI CMD/DATA")
                .Default(false)
                .Help("Devices on the SPI bus require out-of-band support to distinguish\ncommand transfers from data transfers.  Such devices will often support\neither 9-bit SPI (yech) or 8-bit SPI and a GPIO output that selects\nbetween command and data.");

            SpiCallback = this.Config<bool>("SPI_CALLBACK")
                .Prompt("Media change callbacks")
                .Default(static () => Symbols.MmcsdSpi.Value)
                .Help("Support the callback method in the SPI interface.  This will allow\nthe SPI-based MMC/SD driver to get a notification of changes in the\ncard status when an SD card is inserted or removed.");

            SpiHwfeatures = this.Config<bool>("SPI_HWFEATURES")
                .Default(false)
                .Help("Selected only if a specific H/W feature is selected.  This is\nbasically the OR of any specific hardware feature and enables\nthe SPI hwfeatures() interface method.");

            if (ArchHaveSpiCrcgeneration.Value)
            {
                SpiCrcgeneration = this.Config<bool>("SPI_CRCGENERATION")
                    .Default(false)
                    .Help("Selected by MCU configuration logic if implementation supports automatic\ngeneration of SPI CRCs.  Enables the HWFEAT_CRCGENERATION option\nas well as the hwfeartures() interface method.");
                if (Symbols.SpiCrcgeneration.Value)
                {
                    Symbols.SpiHwfeatures.Value = true;
                }
            }

            if (ArchHaveSpiCsControl.Value)
            {
                SpiCsControl = this.Config<bool>("SPI_CS_CONTROL")
                    .Prompt("SPI CS Behavior Control")
                    .Default(false)
                    .Help("Enables possibilities to define the behavior of CS.\nAlso enables the hwfeatures() interface method.");
                if (Symbols.SpiCsControl.Value)
                {
                    Symbols.SpiHwfeatures.Value = true;
                }
            }

            if (ArchHaveSpiBitorder.Value)
            {
                SpiBitorder = this.Config<bool>("SPI_BITORDER")
                    .Prompt("SPI Bit Order Control")
                    .Default(false)
                    .Help("Enables capability to select MSB- or LSB-first hardware feature for\ndata transfers.");
                if (Symbols.SpiBitorder.Value)
                {
                    Symbols.SpiHwfeatures.Value = true;
                }
            }

            QspiHwfeatures = this.Config<bool>("QSPI_HWFEATURES")
                .Default(false)
                .Help("Selected only if a specific H/W feature is selected.  This is\nbasically the OR of any specific hardware feature and enables\nthe QSPI hwfeatures() interface method.");

            if (ArchHaveQspiBitorder.Value)
            {
                QspiBitorder = this.Config<bool>("QSPI_BITORDER")
                    .Prompt("QSPI Bit Order Control")
                    .Default(false)
                    .Help("Enables capability to select MSB- or LSB-first hardware feature for\ndata transfers.");
                if (Symbols.QspiBitorder.Value)
                {
                    Symbols.QspiHwfeatures.Value = true;
                }
            }

            if (ArchHaveQspiWordReverse.Value)
            {
                QspiWordReverse = this.Config<bool>("QSPI_WORD_REVERSE")
                    .Prompt("QSPI word reverse Control")
                    .Default(false)
                    .Help("Enables capability to word reverse hardware feature for\ndata transfers.");
                if (Symbols.QspiWordReverse.Value)
                {
                    Symbols.QspiHwfeatures.Value = true;
                }
            }

            SpiDelayControl = this.Config<bool>("SPI_DELAY_CONTROL")
                .Prompt("SPI Delay Control")
                .Default(false)
                .Help("Enables possibilities to define the SPI Delays such as\nSPI-ChipSelect-Delays and inter frame delays.\n\nSPI-ChipSelect-Delays: are the delay between ChipSelect assertion\nand first Data-Bit, the delay between the last Data-Bit and the\nde-assertion and the minimum delay between two ChipSelects.\n\nThe inter-frame delays also know as Inter-Data Idleness, controls the\ndelay between frames. (one transaction of nbits as configured with\nSPI_SETBITS).\n\nThis option enables the setdelay() interface method.");

            if (SpiExchange.Value)
            {
                SpiTrigger = this.Config<bool>("SPI_TRIGGER")
                    .Prompt("SPI DMA trigger")
                    .Default(false)
                    .Help("Some architectures benefit from delaying the start of DMA from the\nDMA setup.  If this option is selected, then an SPI_TRIGGER() method\nis supported:  The DMA is setup with in in SPI_EXCHANGE() but does\nnot actually begin until SPI_TRIGGER() is called.");
                if (Symbols.SpiTrigger.Value)
                {
                    Symbols.SpiHwfeatures.Value = true;
                }
            }

            if (SpiExchange.Value)
            {
                SpiDriver = this.Config<bool>("SPI_DRIVER")
                    .Prompt("SPI character driver")
                    .Default(false)
                    .Help("Build in support for a character driver at /dev/spi[N] that may be\nused to perform SPI bus transfers from applications.  The intent of\nthis driver is to support SPI testing.  It is not suitable for use\nin any real driver application.");
            }

            if (SpiExchange.Value)
            {
                SpiIce40 = this.Config<bool>("SPI_ICE40")
                    .Prompt("SPI iCE40 driver")
                    .Default(false)
                    .Help("Enable support for a character driver at /dev/ice40-[N] for the iCE40 FPGA.\nThis driver is intended for uploading the bitsream to the FPGA.");
            }

            SpiBitbang = this.Config<bool>("SPI_BITBANG")
                .Prompt("SPI bit-bang device")
                .Default(false)
                .Help("Enable support for a generic SPI bit-bang device.\nSee include/nuttx/spi/spi_bitbang.h for further information.");

            if (SpiBitbang.Value)
            {
                SpiBitbangVarwidth = this.Config<bool>("SPI_BITBANG_VARWIDTH")
                    .Prompt("SPI bit-bang variable width transfers")
                    .Default(false)
                    .Help("Enable support for a variable data width transfers.  Default: 8-bit\nonly.");
            }

            SpiFlash = this.Config<bool>("SPI_FLASH")
                .Prompt("Simulated SPI FLASH with SMARTFS")
                .Default(false)
                .Help("Adds a simulated SPI FLASH that responds to standard M25 style\ncommands on the SPI bus.");

            if (SpiFlash.Value)
            {
                SelectedSimulatedSpiFlashSize = this.Choice<SimulatedSpiFlashSize>(choice =>
                {
                    choice.Prompt("Simulated SPI FLASH Size");
                    choice.Default(SimulatedSpiFlashSize.Value1m);

                    choice.Option(SimulatedSpiFlashSize.Value1m, "SPI_FLASH_1M", "1 MBit (128K Byte)");

                    choice.Option(SimulatedSpiFlashSize.Value8m, "SPI_FLASH_8M", "8 MBit (1M Byte)");

                    choice.Option(SimulatedSpiFlashSize.Value32m, "SPI_FLASH_32M", "32 MBit (4M Byte)");

                    choice.Option(SimulatedSpiFlashSize.Value64m, "SPI_FLASH_64M", "64 MBit (8M Byte)");

                    choice.Option(SimulatedSpiFlashSize.Value128m, "SPI_FLASH_128M", "128 MBit (16M Byte)");
                });

                SpiFlashSectorsize = this.Config<int>("SPI_FLASH_SECTORSIZE")
                    .Prompt("FLASH Sector Erase Size")
                    .Default(65536)
                    .Help("Sets the large sector erase size that the part simulates.\nThis driver simulates SPI devices that have both a large\nsector erase as well as a \"sub-sector\" (per the datasheet)\nerase size (typically 4K bytes).");

                SpiFlashSubsectorsize = this.Config<int>("SPI_FLASH_SUBSECTORSIZE")
                    .Prompt("FLASH Sub-Sector Erase Size")
                    .Default(4096)
                    .Help("Sets the smaller sub-sector erase size supported by the\nFLASH emulation");

                SpiFlashM25p = this.Config<bool>("SPI_FLASH_M25P")
                    .Prompt("Enable M25Pxx FLASH")
                    .Help("Enables simulation of an M25P type FLASH");

                SpiFlashSst26 = this.Config<bool>("SPI_FLASH_SST26")
                    .Prompt("Enable SST26 FLASH")
                    .Help("Enables simulation of an SST26 type FLASH");

                SpiFlashW25 = this.Config<bool>("SPI_FLASH_W25")
                    .Prompt("Enable W25 FLASH")
                    .Help("Enables simulation of a W25 type FLASH");

                SpiFlashCustom = this.Config<bool>("SPI_FLASH_CUSTOM")
                    .Prompt("Enable Emulation of a Custom Manufacturer / ID FLASH")
                    .Help("Enables simulation of FLASH with a custom Manufacturer, ID and Capacity");

                if (SpiFlashCustom.Value)
                {
                    SpiFlashManufacturer = this.Config<Hex>("SPI_FLASH_MANUFACTURER")
                        .Prompt("Hex ID of the FLASH manufacturer code")
                        .Default(static () => RuleValue.From("0x20"))
                        .Help("Allows the simulated FLASH Manufacturer ID to be set.");
                }

                if (SpiFlashCustom.Value)
                {
                    SpiFlashMemoryType = this.Config<Hex>("SPI_FLASH_MEMORY_TYPE")
                        .Prompt("Hex ID of the FLASH Memory Type code")
                        .Default(static () => RuleValue.From("0x20"))
                        .Help("Allows the simulated FLASH Memory Type code to be set.");
                }

                if (SpiFlashCustom.Value)
                {
                    SpiFlashCapacity = this.Config<Hex>("SPI_FLASH_CAPACITY")
                        .Prompt("Hex ID of the FLASH capacity code")
                        .Default(static () => RuleValue.From("0x14"))
                        .Help("Allows the simulated FLASH Memory Capacity code to be set.");
                }

                SpiFlashPagesize = this.Config<int>("SPI_FLASH_PAGESIZE")
                    .Prompt("FLASH Write / Program Page Size")
                    .Default(256)
                    .Help("Sets the size of a page program operation.  The page size\nrepresents the maximum number of bytes that can be sent\nfor a program operation.  If more bytes than this are\nsent on a single Page Program, then the address will\n\"wrap\" causing the initial data sent to be overwritten.\nThis is consistent with standard SPI FLASH operation.");
            }

            QspiFlash = this.Config<bool>("QSPI_FLASH")
                .Prompt("Simulated QSPI FLASH with SMARTFS")
                .Default(false)
                .Help("Adds a simulated QSPI FLASH that responds to N25QXXX style\ncommands on the QSPI bus.");

            if (QspiFlash.Value)
            {
                SelectedSimulatedQspiFlashSize = this.Choice<SimulatedQspiFlashSize>(choice =>
                {
                    choice.Prompt("Simulated QSPI FLASH Size");
                    choice.Default(SimulatedQspiFlashSize.Value1m);

                    choice.Option(SimulatedQspiFlashSize.Value1m, "QSPI_FLASH_1M", "1 MBit (128K Byte)");

                    choice.Option(SimulatedQspiFlashSize.Value8m, "QSPI_FLASH_8M", "8 MBit (1M Byte)");

                    choice.Option(SimulatedQspiFlashSize.Value32m, "QSPI_FLASH_32M", "32 MBit (4M Byte)");

                    choice.Option(SimulatedQspiFlashSize.Value64m, "QSPI_FLASH_64M", "64 MBit (8M Byte)");

                    choice.Option(SimulatedQspiFlashSize.Value128m, "QSPI_FLASH_128M", "128 MBit (16M Byte)");
                });

                QspiFlashManufacturer = this.Config<Hex>("QSPI_FLASH_MANUFACTURER")
                    .Prompt("Hex ID of the FLASH manufacturer code")
                    .Default(static () => RuleValue.From("0x20"))
                    .Help("Allows the simulated FLASH Manufacturer ID to be set.");

                QspiFlashMemoryType = this.Config<Hex>("QSPI_FLASH_MEMORY_TYPE")
                    .Prompt("Hex ID of the FLASH Memory Type code")
                    .Default(static () => RuleValue.From("0xba"))
                    .Help("Allows the simulated FLASH Memory Type code to be set.");

                QspiFlashSectorsize = this.Config<int>("QSPI_FLASH_SECTORSIZE")
                    .Prompt("FLASH Sector Erase Size")
                    .Default(65536)
                    .Help("Sets the large sector erase size that the part simulates.\nThis driver simulates QSPI devices that have both a large\nsector erase as well as a \"sub-sector\" (per the datasheet)\nerase size (typically 4K bytes).");

                QspiFlashSubsectorsize = this.Config<int>("QSPI_FLASH_SUBSECTORSIZE")
                    .Prompt("FLASH Sub-Sector Erase Size")
                    .Default(4096)
                    .Help("Sets the smaller sub-sector erase size supported by the\nFLASH emulation");

                QspiFlashPagesize = this.Config<int>("QSPI_FLASH_PAGESIZE")
                    .Prompt("FLASH Write / Program Page Size")
                    .Default(256)
                    .Help("Sets the size of a page program operation.  The page size\nrepresents the maximum number of bytes that can be sent\nfor a program operation.  If more bytes than this are\nsent on a single Page Program, then the address will\n\"wrap\" causing the initial data sent to be overwritten.\nThis is consistent with standard SPI FLASH operation.");
            }
        }
    }
}
