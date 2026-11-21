using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Drivers.Mmcsd;

internal sealed class MmcsdMenu : Menu
{
    public Config<bool> ArchHaveSdio { get; private set; } = null!;
    public Config<bool> ArchHaveSdiowaitWrcomplete { get; private set; } = null!;
    public Config<bool> ArchHaveSdioPreflight { get; private set; } = null!;
    public Config<bool> Mmcsd { get; private set; } = null!;
    public Config<bool> MmcsdIocsupport { get; private set; } = null!;
    public Config<int> MmcsdNslots { get; private set; } = null!;
    public Config<bool> MmcsdProcfs { get; private set; } = null!;
    public Config<bool> MmcsdReadonly { get; private set; } = null!;
    public Config<int> MmcsdMultiblockLimit { get; private set; } = null!;
    public Config<bool> MmcsdMmcsupport { get; private set; } = null!;
    public Config<bool> MmcsdHaveCarddetect { get; private set; } = null!;
    public Config<bool> MmcsdHaveWriteprotect { get; private set; } = null!;
    public Config<bool> MmcsdSpi { get; private set; } = null!;
    public Config<int> MmcsdSpiclock { get; private set; } = null!;
    public Config<int> MmcsdSpimode { get; private set; } = null!;
    public Config<int> MmcsdIdmodeClock { get; private set; } = null!;
    public Config<int> MmcsdSpiretryCount { get; private set; } = null!;
    public Config<bool> SdioDma { get; private set; } = null!;
    public Config<bool> MmcsdSdio { get; private set; } = null!;
    public Config<bool> SdioMuxbus { get; private set; } = null!;
    public Config<bool> MmcsdSdiowaitWrcomplete { get; private set; } = null!;
    public Config<bool> SdioWidthD1Only { get; private set; } = null!;
    public Config<bool> SdioBlocksetup { get; private set; } = null!;
    public Config<int> MmcsdBlockWdatadelay { get; private set; } = null!;
    public Config<bool> MmcsdCheckReadyStatusWithoutSleep { get; private set; } = null!;

    internal MmcsdMenu()
    {
        ArchHaveSdio = this.Config<bool>("ARCH_HAVE_SDIO")
            .Default(false);

        ArchHaveSdiowaitWrcomplete = this.Config<bool>("ARCH_HAVE_SDIOWAIT_WRCOMPLETE")
            .Default(false);

        ArchHaveSdioPreflight = this.Config<bool>("ARCH_HAVE_SDIO_PREFLIGHT")
            .Default(false);

        Mmcsd = this.Config<bool>("MMCSD", isMenu: true)
            .Prompt("MMC/SD Driver Support")
            .Default(false)
            .Help("Support for MMC/SD block drivers.  MMC/SD block drivers based on\nSPI and SDIO/MCI interfaces are supported.  See include/nuttx/mmcsd.h\nand include/nuttx/sdio.h for further information.");

        if (Mmcsd.Value)
        {
            MmcsdIocsupport = this.Config<bool>("MMCSD_IOCSUPPORT")
                .Prompt("Enable MMC/SD ioctl support")
                .Default(true)
                .Help("Disable it to save some code size if required.");

            MmcsdNslots = this.Config<int>("MMCSD_NSLOTS")
                .Prompt("Number of MMC/SD slots")
                .Default(1)
                .Help("Number of MMC/SD slots supported by the\ndriver. Default is one.");

            if (Symbols.FsProcfsRegister.Value)
            {
                MmcsdProcfs = this.Config<bool>("MMCSD_PROCFS")
                    .Prompt("MMCSD proc fs support")
                    .Default(false)
                    .Help("Enable procfs for mmcsd.");
            }

            MmcsdReadonly = this.Config<bool>("MMCSD_READONLY")
                .Prompt("Disable MMC/SD write access")
                .Default(false)
                .Help("Provide read-only access.  Default is\nRead/Write");

            MmcsdMultiblockLimit = this.Config<int>("MMCSD_MULTIBLOCK_LIMIT")
                .Prompt("Max block count can read/write in single transfer")
                .Default(0)
                .Help("The max block can be handled in single transfer.\nDefault to 0, means no limitation. Block count larger than this\nlimit will be split to multiple multi-block transfer. Set it to 1 will\nonly use single-block transfer mode, and can be used to work around\nbuggy SDIO drivers that cannot handle multiple block transfers.");

            MmcsdMmcsupport = this.Config<bool>("MMCSD_MMCSUPPORT")
                .Prompt("MMC cards support")
                .Default(true)
                .Help("Enable support for MMC cards");

            MmcsdHaveCarddetect = this.Config<bool>("MMCSD_HAVE_CARDDETECT")
                .Prompt("MMC/SD card detect pin")
                .Default(true)
                .Help("SDIO driver card present detection is supported.");

            MmcsdHaveWriteprotect = this.Config<bool>("MMCSD_HAVE_WRITEPROTECT")
                .Prompt("MMC/SD write protect pin")
                .Default(true)
                .Help("SDIO driver write protection detection is supported.");

            if (Symbols.Spi.Value)
            {
                MmcsdSpi = this.Config<bool>("MMCSD_SPI")
                    .Prompt("MMC/SD SPI transfer support")
                    .Default(true);
            }

            if (MmcsdSpi.Value)
            {
                if (MmcsdSpi.Value)
                {
                    MmcsdSpiclock = this.Config<int>("MMCSD_SPICLOCK")
                        .Prompt("MMC/SD maximum SPI clock")
                        .Default(20000000)
                        .Help("Maximum SPI clock to drive MMC/SD card.\nDefault is 20MHz.");
                }

                MmcsdSpimode = this.Config<int>("MMCSD_SPIMODE")
                    .Prompt("MMC/SD SPI mode")
                    .Default(0)
                    .Help("Should be mode 0.  However, sometimes this is useful for experimenting.");

                if (MmcsdSpi.Value)
                {
                    MmcsdIdmodeClock = this.Config<int>("MMCSD_IDMODE_CLOCK")
                        .Prompt("MMC/SD ID Mode SPI clock")
                        .Default(400000)
                        .Help("SPI clock identify MMC/SD card.\nShould be 400KHz or less.");
                }

                MmcsdSpiretryCount = this.Config<int>("MMCSD_SPIRETRY_COUNT")
                    .Prompt("MMC/SD read/write fail retry max count")
                    .Default(0)
                    .Help("Try to recovery MMCSD read/write fail.");
            }

            SdioDma = this.Config<bool>("SDIO_DMA")
                .Default(false);

            if (ArchHaveSdio.Value)
            {
                MmcsdSdio = this.Config<bool>("MMCSD_SDIO")
                    .Prompt("MMC/SD SDIO transfer support")
                    .Default(false);
            }

            if (MmcsdSdio.Value)
            {
                SdioMuxbus = this.Config<bool>("SDIO_MUXBUS")
                    .Prompt("SDIO bus share support")
                    .Default(false)
                    .Help("Set this SDIO interface if the SDIO interface\nor hardware resources are shared with other drivers.");

                if (ArchHaveSdiowaitWrcomplete.Value)
                {
                    MmcsdSdiowaitWrcomplete = this.Config<bool>("MMCSD_SDIOWAIT_WRCOMPLETE")
                        .Prompt("Use D0 Busy to detect Write Complete")
                        .Default(false)
                        .Help("SDIO driver will use D0 Busy signalling to detect Write Complete.\nThis option when selected, will enable the MMCSD driver to use the\nunderlying SDIO drivers implementation of the SD specification's\nD0 Busy signalling to detect Write Complete.  This will avoid\npotentially very long (600Ms+) busy waiting in the MMCSD driver.\n\nTo implement D0 Busy signalling, the underlying driver must\nbe capable of switching the D0 GPIO to be a rising edge sensitive\ninterrupt pin. It must then, condition that pin to detect the rising edge\non receipt of SDWAIT_WRCOMPLETE in the SDIO_WAITENABLE call and\nreturn it back to regular SDIO mode, when either the ISR fires or pin is\nfound to be high in the SDIO_EVENTWAIT call.");
                }

                SdioWidthD1Only = this.Config<bool>("SDIO_WIDTH_D1_ONLY")
                    .Prompt("SDIO 1-bit transfer")
                    .Default(false)
                    .Help("Select 1-bit transfer mode.  Default:\n4-bit transfer mode.");

                SdioBlocksetup = this.Config<bool>("SDIO_BLOCKSETUP")
                    .Prompt("SDIO block setup")
                    .Default(false)
                    .Help("Some hardware needs to be informed of the selected blocksize and the\nnumber of blocks.  Others just work on the byte stream.  This option\nenables the block setup method in the SDIO vtable.");

                MmcsdBlockWdatadelay = this.Config<int>("MMCSD_BLOCK_WDATADELAY")
                    .Prompt("The wait timeout to write one data block")
                    .Default(260)
                    .Help("Some hardware needs to configure this delay to write one data block, because\nthe hardware needs more time for wear leveling and bad block management.");

                MmcsdCheckReadyStatusWithoutSleep = this.Config<bool>("MMCSD_CHECK_READY_STATUS_WITHOUT_SLEEP")
                    .Prompt("No sleep in ready-check function.")
                    .Default(false)
                    .Help("Since nxsched_usleep returns at the tick after the next tick, when\nCONFIG_USEC_PER_TICK is big, the real sleep time is much more than\ndesired in mmcsd_transferready(). As a result, write speed is\naffected seriously.\n\nWhen this configuration is enabled, the sleep in mmcsd_transferready\nwill be skipped. However, CPU will be hogged by the process during\nthis period of writing time.");
            }
        }
    }
}
