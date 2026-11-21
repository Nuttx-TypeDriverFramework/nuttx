using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Drivers.Mtd;

internal sealed class MtdMenu : Menu
{
    public enum SelectMtdConfigSolution { Config, ConfigNvs, ConfigNone }
    public enum BlockSize { UseNativeAt25eeBlockSize, ManuallySetAt25eeBlockSize }
    public enum CrcLevelSelection { Value8, Value16 }
    public Config<bool> Mtd { get; private set; } = null!;
    public Config<bool> MtdPartition { get; private set; } = null!;
    public Config<bool> FtlWritebuffer { get; private set; } = null!;
    public Config<bool> FtlReadahead { get; private set; } = null!;
    public Config<bool> FtlBbm { get; private set; } = null!;
    public Config<bool> MtdSect512 { get; private set; } = null!;
    public Config<Hex> MtdSect512ErasedState { get; private set; } = null!;
    public Config<bool> MtdSect512Readonly { get; private set; } = null!;
    public Config<bool> MtdPartitionNames { get; private set; } = null!;
    public Config<bool> MtdByteWrite { get; private set; } = null!;
    public Config<bool> MtdWrbuffer { get; private set; } = null!;
    public Config<int> MtdNwrblocks { get; private set; } = null!;
    public Config<bool> MtdReadahead { get; private set; } = null!;
    public Config<int> MtdNrdblocks { get; private set; } = null!;
    public Config<bool> MtdProgmem { get; private set; } = null!;
    public Choice<SelectMtdConfigSolution> SelectedSelectMtdConfigSolution { get; private set; } = null!;
    public Config<bool> MtdConfigRamConsolidate { get; private set; } = null!;
    public Config<bool> MtdConfigNamed { get; private set; } = null!;
    public Config<int> MtdConfigNameLen { get; private set; } = null!;
    public Config<int> MtdConfigBlocksizeMultiple { get; private set; } = null!;
    public Config<int> MtdConfigCacheSize { get; private set; } = null!;
    public Config<int> MtdConfigBufferSize { get; private set; } = null!;
    public Config<bool> MtdNand { get; private set; } = null!;
    public Config<int> MtdNandMaxnumblocks { get; private set; } = null!;
    public Config<int> MtdNandMaxnumpagesperblock { get; private set; } = null!;
    public Config<int> MtdNandMaxpagedatasize { get; private set; } = null!;
    public Config<int> MtdNandMaxpagesparesize { get; private set; } = null!;
    public Config<int> MtdNandMaxspareeccbytes { get; private set; } = null!;
    public Config<bool> MtdNandBlockcheck { get; private set; } = null!;
    public Config<bool> MtdNandSwecc { get; private set; } = null!;
    public Config<bool> MtdNandHwecc { get; private set; } = null!;
    public Config<int> MtdNandMaxspareextrabytes { get; private set; } = null!;
    public Config<bool> MtdNandEmbeddedecc { get; private set; } = null!;
    public Config<bool> MtdNandRam { get; private set; } = null!;
    public Config<int> MtdNandRamSize { get; private set; } = null!;
    public Config<bool> MtdNandRamDebug { get; private set; } = null!;
    public Config<int> MtdNandRamDebugLevel { get; private set; } = null!;
    public Config<int> MtdNandRamStatus { get; private set; } = null!;
    public Config<bool> MtdNandWrapper { get; private set; } = null!;
    public Config<int> MtdNandWrapperDebugLevel { get; private set; } = null!;
    public Config<bool> Rpmsgmtd { get; private set; } = null!;
    public Config<bool> RpmsgmtdServer { get; private set; } = null!;
    public Config<bool> Rammtd { get; private set; } = null!;
    public Config<int> RammtdBlocksize { get; private set; } = null!;
    public Config<int> RammtdErasesize { get; private set; } = null!;
    public Config<Hex> RammtdErasestate { get; private set; } = null!;
    public Config<bool> RammtdFlashsim { get; private set; } = null!;
    public Config<bool> Filemtd { get; private set; } = null!;
    public Config<int> FilemtdBlocksize { get; private set; } = null!;
    public Config<int> FilemtdErasesize { get; private set; } = null!;
    public Config<Hex> FilemtdErasestate { get; private set; } = null!;
    public Config<bool> MtdLoop { get; private set; } = null!;
    public Config<bool> Nullmtd { get; private set; } = null!;
    public Config<int> NullmtdBlocksize { get; private set; } = null!;
    public Config<int> NullmtdErasesize { get; private set; } = null!;
    public Config<Hex> NullmtdErasestate { get; private set; } = null!;
    public Config<bool> MtdAt24xx { get; private set; } = null!;
    public Config<bool> At24xxMulti { get; private set; } = null!;
    public Config<int> At24xxSize { get; private set; } = null!;
    public Config<Hex> At24xxAddr { get; private set; } = null!;
    public Config<bool> At24xxExtended { get; private set; } = null!;
    public Config<int> At24xxExtsize { get; private set; } = null!;
    public Config<int> At24xxFrequency { get; private set; } = null!;
    public Config<bool> MtdAt25ee { get; private set; } = null!;
    public Choice<BlockSize> SelectedBlockSize { get; private set; } = null!;
    public Config<int> ManualAt25eeBlockSize { get; private set; } = null!;
    public Config<bool> At25eeEnableBlockErase { get; private set; } = null!;
    public Config<bool> MtdAt25 { get; private set; } = null!;
    public Config<int> At25Spimode { get; private set; } = null!;
    public Config<int> At25Spifrequency { get; private set; } = null!;
    public Config<bool> MtdAt45db { get; private set; } = null!;
    public Config<int> At45dbFrequency { get; private set; } = null!;
    public Config<bool> At45dbPrewait { get; private set; } = null!;
    public Config<bool> At45dbPwrsave { get; private set; } = null!;
    public Config<bool> MtdIs25xp { get; private set; } = null!;
    public Config<int> Is25xpSpimode { get; private set; } = null!;
    public Config<int> Is25xpSpifrequency { get; private set; } = null!;
    public Config<bool> MtdM25p { get; private set; } = null!;
    public Config<int> M25pSpimode { get; private set; } = null!;
    public Config<int> M25pSpifrequency { get; private set; } = null!;
    public Config<Hex> M25pManufacturer { get; private set; } = null!;
    public Config<Hex> M25pMemoryType { get; private set; } = null!;
    public Config<Hex> Mt25qMemoryType { get; private set; } = null!;
    public Config<bool> M25pSubsectorErase { get; private set; } = null!;
    public Config<bool> MtdMx25l { get; private set; } = null!;
    public Config<int> Mx25lSpimode { get; private set; } = null!;
    public Config<int> Mx25lSpifrequency { get; private set; } = null!;
    public Config<bool> Mx25lSector512 { get; private set; } = null!;
    public Config<bool> Mx25lSubsectorErase { get; private set; } = null!;
    public Config<bool> Mx25lDebug { get; private set; } = null!;
    public Config<bool> MtdMx35 { get; private set; } = null!;
    public Config<int> Mx35Spimode { get; private set; } = null!;
    public Config<int> Mx35Spifrequency { get; private set; } = null!;
    public Config<bool> MtdS25fl1 { get; private set; } = null!;
    public Config<int> S25fl1Qspimode { get; private set; } = null!;
    public Config<int> S25fl1QspiFrequency { get; private set; } = null!;
    public Config<bool> S25fl1Sector512 { get; private set; } = null!;
    public Config<bool> S25fl1Scramble { get; private set; } = null!;
    public Config<Hex> S25fl1ScrambleKey { get; private set; } = null!;
    public Config<bool> MtdN25qxxx { get; private set; } = null!;
    public Config<int> N25qxxxQspimode { get; private set; } = null!;
    public Config<int> N25qxxxQspiFrequency { get; private set; } = null!;
    public Config<bool> N25qxxxSector512 { get; private set; } = null!;
    public Config<bool> MtdW25qxxxjv { get; private set; } = null!;
    public Config<int> W25qxxxjvQspimode { get; private set; } = null!;
    public Config<int> W25qxxxjvQspiFrequency { get; private set; } = null!;
    public Config<bool> W25qxxxjvSector512 { get; private set; } = null!;
    public Config<bool> MtdMx25rxx { get; private set; } = null!;
    public Config<int> Mx25rxxQspimode { get; private set; } = null!;
    public Config<int> Mx25rxxQspiFrequency { get; private set; } = null!;
    public Config<int> Mx25rxxQspiReadFrequency { get; private set; } = null!;
    public Config<bool> Mx25rxxSector512 { get; private set; } = null!;
    public Config<bool> Mx25rxxPage128 { get; private set; } = null!;
    public Config<bool> Mx25rxxLxx { get; private set; } = null!;
    public Config<bool> MtdGd55 { get; private set; } = null!;
    public Config<int> MtdGd55Qspimode { get; private set; } = null!;
    public Config<int> MtdGd55Frequency { get; private set; } = null!;
    public Config<bool> MtdGd55Sector512 { get; private set; } = null!;
    public Config<bool> MtdSmart { get; private set; } = null!;
    public Config<bool> SmartDevLoop { get; private set; } = null!;
    public Config<int> MtdSmartSectorSize { get; private set; } = null!;
    public Config<bool> MtdSmartWritebuffer { get; private set; } = null!;
    public Config<bool> MtdSmartReadahead { get; private set; } = null!;
    public Config<bool> MtdSmartWearLevel { get; private set; } = null!;
    public Config<bool> MtdSmartConvertWearFormat { get; private set; } = null!;
    public Config<bool> MtdSmartEnableCrc { get; private set; } = null!;
    public Choice<CrcLevelSelection> SelectedCrcLevelSelection { get; private set; } = null!;
    public Config<bool> MtdSmartFsck { get; private set; } = null!;
    public Config<bool> MtdSmartFsckEnableCrc { get; private set; } = null!;
    public Config<bool> MtdSmartMinimizeRam { get; private set; } = null!;
    public Config<int> MtdSmartSectorCacheSize { get; private set; } = null!;
    public Config<bool> MtdSmartSectorPackCounts { get; private set; } = null!;
    public Config<bool> MtdSmartSectorEraseDebug { get; private set; } = null!;
    public Config<bool> MtdSmartAllocDebug { get; private set; } = null!;
    public Config<bool> MtdRamtron { get; private set; } = null!;
    public Config<bool> RamtronSetspeed { get; private set; } = null!;
    public Config<bool> RamtronChunking { get; private set; } = null!;
    public Config<int> RamtronEmulateSectorShift { get; private set; } = null!;
    public Config<int> RamtronEmulatePageShift { get; private set; } = null!;
    public Config<bool> MtdSst25 { get; private set; } = null!;
    public Config<int> Sst25Spimode { get; private set; } = null!;
    public Config<int> Sst25Spifrequency { get; private set; } = null!;
    public Config<bool> Sst25Readonly { get; private set; } = null!;
    public Config<bool> Sst25Sector512 { get; private set; } = null!;
    public Config<bool> Sst25Slowwrite { get; private set; } = null!;
    public Config<bool> Sst25Slowread { get; private set; } = null!;
    public Config<bool> MtdSst25xx { get; private set; } = null!;
    public Config<int> Sst25xxSpimode { get; private set; } = null!;
    public Config<int> Sst25xxSpifrequency { get; private set; } = null!;
    public Config<Hex> Sst25xxManufacturer { get; private set; } = null!;
    public Config<Hex> Sst25xxMemoryType { get; private set; } = null!;
    public Config<bool> MtdSst26 { get; private set; } = null!;
    public Config<int> Sst26Spimode { get; private set; } = null!;
    public Config<int> Sst26Spifrequency { get; private set; } = null!;
    public Config<Hex> Sst26Manufacturer { get; private set; } = null!;
    public Config<Hex> Sst26MemoryType { get; private set; } = null!;
    public Config<bool> Sst26Debug { get; private set; } = null!;
    public Config<bool> MtdSst39fv { get; private set; } = null!;
    public Config<Hex> Sst39vfBaseAddress { get; private set; } = null!;
    public Config<bool> MtdW25 { get; private set; } = null!;
    public Config<int> W25Spimode { get; private set; } = null!;
    public Config<int> W25Spifrequency { get; private set; } = null!;
    public Config<int> W25StartDelay { get; private set; } = null!;
    public Config<int> W25StopDelay { get; private set; } = null!;
    public Config<int> W25CsDelay { get; private set; } = null!;
    public Config<int> W25Ifdelay { get; private set; } = null!;
    public Config<bool> W25Readonly { get; private set; } = null!;
    public Config<bool> W25Sector512 { get; private set; } = null!;
    public Config<bool> W25Slowread { get; private set; } = null!;
    public Config<bool> W25Debug { get; private set; } = null!;
    public Config<bool> MtdGd25 { get; private set; } = null!;
    public Config<int> Gd25Spimode { get; private set; } = null!;
    public Config<int> Gd25Spifrequency { get; private set; } = null!;
    public Config<bool> Gd25Readonly { get; private set; } = null!;
    public Config<bool> Gd25Slowread { get; private set; } = null!;
    public Config<int> Gd25StartDelay { get; private set; } = null!;
    public Config<int> Gd25StopDelay { get; private set; } = null!;
    public Config<int> Gd25CsDelay { get; private set; } = null!;
    public Config<int> Gd25Ifdelay { get; private set; } = null!;
    public Config<bool> MtdGd5f { get; private set; } = null!;
    public Config<int> Gd5fSpimode { get; private set; } = null!;
    public Config<int> Gd5fSpifrequency { get; private set; } = null!;
    public Config<bool> MtdW25n { get; private set; } = null!;
    public Config<int> W25nSpimode { get; private set; } = null!;
    public Config<int> W25nSpifrequency { get; private set; } = null!;
    public Config<bool> MtdDhara { get; private set; } = null!;
    public Config<int> DharaGcRatio { get; private set; } = null!;
    public Config<int> DharaReadNcaches { get; private set; } = null!;
    public Config<bool> MtdNvblk { get; private set; } = null!;
    public Config<int> MtdNvblkDefaultLbs { get; private set; } = null!;
    public Config<int> MtdNvblkDefaultIobs { get; private set; } = null!;
    public Config<int> MtdNvblkDefaultSpeb { get; private set; } = null!;
    public Config<bool> MtdCfi { get; private set; } = null!;
    public Config<int> MtdCfiPageSize { get; private set; } = null!;

    internal MtdMenu()
    {
        Mtd = this.Config<bool>("MTD", isMenu: true)
            .Prompt("Memory Technology Device (MTD) Support")
            .Default(false)
            .Help("Memory Technology Device (MTD) drivers.  Some simple drivers for\nmemory technologies like FLASH, EEPROM, NVRAM, etc.  See\ninclude/nuttx/mtd/mtd.h\n\n(Note: This is a simple memory interface and should not be\nconfused with the \"real\" MTD developed at infradead.org.  This\nlogic is unrelated; I just used the name MTD because I am not\naware of any other common way to refer to this class of devices).");

        if (Mtd.Value)
        {
            MtdPartition = this.Config<bool>("MTD_PARTITION")
                .Prompt("Support MTD partitions")
                .Default(false)
                .Help("MTD partitions are build as MTD drivers that manage a sub-region\nof the FLASH memory.  The contain the original FLASH MTD driver and\nsimply manage all accesses to assure that (1) FLASH accesses are\nalways offset to the beginning of the partition, and (2) that FLASH\naccesses do not extend outside of the partition.\n\nA FLASH device may be broken up into several partitions managed,\neach managed by a separate MTD driver.  The MTD partition interface\nis described in:\n\n        include/nuttx/mtd/mtd.h\n        FAR struct mtd_dev_s *mtd_partition(FAR struct mtd_dev_s *mtd,\n        off_t offset, off_t nblocks);\n\nEach call to mtd_partition() will create a new MTD driver instance\nmanaging the sub-region of flash beginning at 'offset' (in blocks)\nand of size 'nblocks' on the device specified by 'mtd'.");

            if (Symbols.DrvrWritebuffer.Value)
            {
                FtlWritebuffer = this.Config<bool>("FTL_WRITEBUFFER")
                    .Prompt("Enable write buffering in the FTL layer")
                    .Default(false);
            }

            if (Symbols.DrvrReadahead.Value)
            {
                FtlReadahead = this.Config<bool>("FTL_READAHEAD")
                    .Prompt("Enable read-ahead buffering in the FTL layer")
                    .Default(false);
            }

            FtlBbm = this.Config<bool>("FTL_BBM")
                .Prompt("Enable bad block management in the FTL layer")
                .Default(true, when: static () => Symbols.MtdNand.Value)
                .Help("Enable logical to physical erase-block mapping in the FTL layer for\nMTD devices that expose bad blocks via the MTD isbad/markbad methods.\n\nThis is needed for devices that require software bad block management.");

            MtdSect512 = this.Config<bool>("MTD_SECT512")
                .Prompt("512B sector conversion")
                .Default(false)
                .Help("If enabled, a MTD driver will be created that will convert the\nsector size of any other MTD driver to a 512 byte \"apparent\" sector\nsize.  The managed MTD driver in this case must have an erase block\nsize that is greater than 512B and an even multiple of 512B.");

            if (MtdSect512.Value)
            {
                MtdSect512ErasedState = this.Config<Hex>("MTD_SECT512_ERASED_STATE")
                    .Prompt("Erased state of the FLASH")
                    .Default(static () => RuleValue.From("0xff"));

                MtdSect512Readonly = this.Config<bool>("MTD_SECT512_READONLY")
                    .Prompt("512B read-only")
                    .Default(false);
            }

            if (Symbols.FsProcfs.Value)
            {
                if (MtdPartition.Value)
                {
                    MtdPartitionNames = this.Config<bool>("MTD_PARTITION_NAMES")
                        .Prompt("Support MTD partition naming")
                        .Default(false)
                        .Help("MTD partitions can be assigned a name for reporting via the procfs\nfile system interface.  This adds an API which must be called to\nspecify the partition name.");
                }
            }

            MtdByteWrite = this.Config<bool>("MTD_BYTE_WRITE")
                .Prompt("Byte write")
                .Default(false)
                .Help("Some devices (such as the EON EN25F80) support writing an arbitrary\nnumber of bytes to FLASH. This setting enables MTD interfaces to\nsupport such writes.  The SMART file system can take advantage of\nthis option if it is enabled.");

            if (Symbols.DrvrWritebuffer.Value)
            {
                MtdWrbuffer = this.Config<bool>("MTD_WRBUFFER")
                    .Prompt("Enable MTD write buffering")
                    .Default(false)
                    .Help("Build the mtd_rwbuffer layer and enable support for write buffering.");
                if (Symbols.MtdWrbuffer.Value)
                {
                    Symbols.DrvrInvalidate.Value = true;
                    Symbols.DrvrReadbytes.Value = true;
                }
            }

            if (MtdWrbuffer.Value)
            {
                MtdNwrblocks = this.Config<int>("MTD_NWRBLOCKS")
                    .Prompt("MTD write buffer size")
                    .Default(4)
                    .Help("The size of the MTD write buffer (in blocks)");
            }

            if (Symbols.DrvrReadahead.Value)
            {
                MtdReadahead = this.Config<bool>("MTD_READAHEAD")
                    .Prompt("Enable MTD read-ahead buffering")
                    .Default(false)
                    .Help("Build the mtd_rwbuffer layer and enable support for read-ahead\nbuffering.");
                if (Symbols.MtdReadahead.Value)
                {
                    Symbols.DrvrInvalidate.Value = true;
                    Symbols.DrvrReadbytes.Value = true;
                }
            }

            if (MtdReadahead.Value)
            {
                MtdNrdblocks = this.Config<int>("MTD_NRDBLOCKS")
                    .Prompt("MTD read-head buffer size")
                    .Default(4)
                    .Help("The size of the MTD read-ahead buffer (in blocks)");
            }

            if (Symbols.ArchHaveProgmem.Value)
            {
                MtdProgmem = this.Config<bool>("MTD_PROGMEM")
                    .Prompt("Enable on-chip program FLASH MTD device")
                    .Default(false)
                    .Help("Enable to support an MTD device that supports the on-chip FLASH\nusing the interfaces defined in include/nuttx/progmem.  Those\ninterfaces must be exported by chip-specific logic.");
            }

            if (MtdProgmem.Value)
            {
            }

            SelectedSelectMtdConfigSolution = this.Choice<SelectMtdConfigSolution>(choice =>
            {
                choice.Prompt("Select MTD config solution");
                choice.Default(SelectMtdConfigSolution.ConfigNone);

                choice.Option(SelectMtdConfigSolution.Config, "MTD_CONFIG", "Enable Dev Config (MTD based) device")
                    .Help("Provides a /dev/config device for saving / restoring application\nconfiguration data to a standard MTD device or partition.");

                choice.Option(SelectMtdConfigSolution.ConfigNvs, "MTD_CONFIG_NVS", "NVS")
                    .Help("NVS is a lightweight KV storage mechanism which supports classical\non-chip NorFlash, it implements basic KV write, read, and delete\nfunctions, and supports power down protection.");

                choice.Option(SelectMtdConfigSolution.ConfigNone, "MTD_CONFIG_NONE", "None MTD config");
            });

            if (!SelectedSelectMtdConfigSolution.Is(SelectMtdConfigSolution.ConfigNone))
            {
                MtdConfigRamConsolidate = this.Config<bool>("MTD_CONFIG_RAM_CONSOLIDATE")
                    .Prompt("Always use RAM consolidation method (work in progress)")
                    .Default(false)
                    .Help("When the MTD device used for /dev/config contains more than one\nerase block, the \"unused entry\" consolidation reserves one erase\nblock by default for cleanup purposes.  This consumes the minimum\namount of RAM, however it \"wastes\" one erase block on the device.\n(For configurations that have only a single erase block assigned\nto the config device, RAM consolidation is the ONLY option.)\n\nAnother approach is to allow the driver to use the entire MTD\ndevice (or partition) to save config data, and then allocate a\nRAM buffer (the size of one erase block) to perform the\nconsolidation.  Enabling this feature basically trades off RAM\nusage for FLASH usage.  If the MTD device used for config data\nhas small erase sizes (4K, etc.) and there is plenty of free RAM\navailable, then this is probably a good option.\n\nAnother benefit of this option is it reduces code space a bit\nsince the \"reserved block\" consolidate routine is not needed.");

                MtdConfigNamed = this.Config<bool>("MTD_CONFIG_NAMED")
                    .Prompt("Use item NAMES instead of ID/enumeration in Dev Config device")
                    .Default(false)
                    .Help("Changes config item identification from ID/INST to NAMED values.");

                if (MtdConfigNamed.Value)
                {
                    MtdConfigNameLen = this.Config<int>("MTD_CONFIG_NAME_LEN")
                        .Prompt("Dev Config item max name length")
                        .Default(static () => Symbols.NameMax.Raw)
                        .Help("Sets the maximum length of config item names.");
                }

                if (SelectedSelectMtdConfigSolution.Is(SelectMtdConfigSolution.ConfigNvs))
                {
                    MtdConfigBlocksizeMultiple = this.Config<int>("MTD_CONFIG_BLOCKSIZE_MULTIPLE")
                        .Prompt("Set NVS blocksize multiple")
                        .Default(1)
                        .Help("The size of a multiple of blocksize compared to erasize");
                }

                if (SelectedSelectMtdConfigSolution.Is(SelectMtdConfigSolution.ConfigNvs))
                {
                    MtdConfigCacheSize = this.Config<int>("MTD_CONFIG_CACHE_SIZE")
                        .Prompt("Non-volatile Storage lookup cache size")
                        .Default(0)
                        .Help("Number of entries in Non-volatile Storage lookup cache.\nIt is recommended that it be a power of 2.");
                }

                MtdConfigBufferSize = this.Config<int>("MTD_CONFIG_BUFFER_SIZE")
                    .Prompt("Buffer size on the stack")
                    .Default(0)
                    .Help("Define a fixed size buffer on the stack instead of using a\nvariable length array.");
            }

            this.Comment("MTD Device Drivers");

            if (Symbols.AllowBsdComponents.Value)
            {
                MtdNand = this.Config<bool>("MTD_NAND", isMenu: true)
                    .Prompt("MTD NAND support")
                    .Default(false)
                    .Help("Enable support for NAND FLASH devices.");
            }

            if (MtdNand.Value)
            {
                MtdNandMaxnumblocks = this.Config<int>("MTD_NAND_MAXNUMBLOCKS")
                    .Prompt("Max blocks")
                    .Default(1024)
                    .Help("Maximum number of blocks in a device");

                MtdNandMaxnumpagesperblock = this.Config<int>("MTD_NAND_MAXNUMPAGESPERBLOCK")
                    .Prompt("Max pages per block")
                    .Default(256)
                    .Help("Maximum number of pages in one block");

                MtdNandMaxpagedatasize = this.Config<int>("MTD_NAND_MAXPAGEDATASIZE")
                    .Prompt("Max page size")
                    .Default(4096)
                    .Help("Maximum size of the data area of one page, in bytes.");

                MtdNandMaxpagesparesize = this.Config<int>("MTD_NAND_MAXPAGESPARESIZE")
                    .Prompt("Max size of spare area")
                    .Default(256)
                    .Help("Maximum size of the spare area of one page, in bytes.");

                MtdNandMaxspareeccbytes = this.Config<int>("MTD_NAND_MAXSPAREECCBYTES")
                    .Prompt("Max number of ECC bytes")
                    .Default(48)
                    .Help("Maximum number of ECC bytes stored in the spare for one single page.");

                MtdNandBlockcheck = this.Config<bool>("MTD_NAND_BLOCKCHECK")
                    .Prompt("Block check")
                    .Default(true)
                    .Help("Enable support for ECC and bad block checking.");

                MtdNandSwecc = this.Config<bool>("MTD_NAND_SWECC")
                    .Prompt("Software ECC support")
                    .Default(static () => !Symbols.ArchNandHwecc.Value)
                    .Help("Build in logic to support software calculation of ECC.");

                if (Symbols.ArchNandHwecc.Value)
                {
                    MtdNandHwecc = this.Config<bool>("MTD_NAND_HWECC")
                        .Prompt("Hardware ECC support")
                        .Default(false)
                        .Help("Build in logic to support hardware calculation of ECC.");
                }

                MtdNandMaxspareextrabytes = this.Config<int>("MTD_NAND_MAXSPAREEXTRABYTES")
                    .Prompt("Max extra free bytes")
                    .Default(206)
                    .Help("Maximum number of extra free bytes inside the spare area of a page.");

                MtdNandEmbeddedecc = this.Config<bool>("MTD_NAND_EMBEDDEDECC")
                    .Prompt("Support devices with Embedded ECC")
                    .Default(false)
                    .Help("Some NAND devices have internal, embedded ECC function.  One (the\nonly one supported) is Micron, 4-bit ECC, device size = 1Gb or 2Gb\nor 4Gb.");

                MtdNandRam = this.Config<bool>("MTD_NAND_RAM")
                    .Prompt("Enable virtual NAND Flash")
                    .Default(false)
                    .Help("Enable a virtual NAND Flash device emulated from RAM in the simulator.");

                if (MtdNandRam.Value)
                {
                    MtdNandRamSize = this.Config<int>("MTD_NAND_RAM_SIZE")
                        .Prompt("Size of the virtual NAND Flash in MB.")
                        .Default(2)
                        .Help("Size of the virtual NAND Flash in megabytes.");

                    MtdNandRamDebug = this.Config<bool>("MTD_NAND_RAM_DEBUG")
                        .Prompt("Enable debugging of virtual NAND Flash.")
                        .Default(false)
                        .Help("Enables debug info being written to syslog for virtual NAND Flash\ndevice emulated from RAM in the simulator.");

                    if (MtdNandRamDebug.Value)
                    {
                        MtdNandRamDebugLevel = this.Config<int>("MTD_NAND_RAM_DEBUG_LEVEL")
                            .Prompt("Debugging level of virtual NAND Flash raw lower half operations.")
                            .Default(1)
                            .Range(static () => RuleValue.From("1"), static () => RuleValue.From("3"))
                            .Help("1 - Log every instruction.\n2 - Log every 5 instructions.\n3 - Log every 10 instructions.");
                    }

                    if (MtdNandRamDebug.Value)
                    {
                        MtdNandRamStatus = this.Config<int>("MTD_NAND_RAM_STATUS")
                            .Prompt("Log status of virtual NAND Flash.")
                            .Default(3)
                            .Range(static () => RuleValue.From("1"), static () => RuleValue.From("10"))
                            .Help("1  - Log every instruction.\n2  - Log every 5 instructions.\n3  - Log every 10 instructions.\n4  - Log every 50 instructions.\n5  - Log every 100 instructions.\n6  - Log every 500 instructions.\n7  - Log every 1000 instructions.\n8  - Log every 5000 instructions.\n9  - Log every 10000 instructions.\n10 - Log every 50000 instructions.");
                    }
                }

                MtdNandWrapper = this.Config<bool>("MTD_NAND_WRAPPER")
                    .Prompt("Enable logging wrapper for NAND flash upper half operations.")
                    .Default(false);

                if (MtdNandWrapper.Value)
                {
                    MtdNandWrapperDebugLevel = this.Config<int>("MTD_NAND_WRAPPER_DEBUG_LEVEL")
                        .Prompt("Log level of upper half of virtual NAND Flash.")
                        .Default(1)
                        .Range(static () => RuleValue.From("1"), static () => RuleValue.From("3"))
                        .Help("1 - Log every instruction.\n2 - Log every 5 instructions.\n3 - Log every 10 instructions.");
                }
            }

            if (Symbols.Rpmsg.Value)
            {
                Rpmsgmtd = this.Config<bool>("RPMSGMTD")
                    .Prompt("MTD RPMSG Client Enable")
                    .Default(false);
            }

            if (Symbols.Rpmsg.Value)
            {
                RpmsgmtdServer = this.Config<bool>("RPMSGMTD_SERVER")
                    .Prompt("MTD RPMSG Server Enable")
                    .Default(false);
            }

            Rammtd = this.Config<bool>("RAMMTD")
                .Prompt("RAM-based MTD driver")
                .Default(false)
                .Help("Build support for a RAM-based MTD driver.");

            if (Rammtd.Value)
            {
                RammtdBlocksize = this.Config<int>("RAMMTD_BLOCKSIZE")
                    .Prompt("RAM MTD block size")
                    .Default(512);

                RammtdErasesize = this.Config<int>("RAMMTD_ERASESIZE")
                    .Prompt("RAM MTD erase block size")
                    .Default(4096);

                RammtdErasestate = this.Config<Hex>("RAMMTD_ERASESTATE")
                    .Prompt("Simulated erase state")
                    .Default(static () => RuleValue.From("0xff"));

                RammtdFlashsim = this.Config<bool>("RAMMTD_FLASHSIM")
                    .Prompt("RAM MTD FLASH Simulation")
                    .Default(false)
                    .Help("RAMMTD_FLASHSIM will add some extra logic to improve the level of\nFLASH simulation.");
            }

            Filemtd = this.Config<bool>("FILEMTD")
                .Prompt("File-based MTD driver")
                .Default(false)
                .Help("Build support for a File-based MTD driver.");

            if (Filemtd.Value)
            {
                FilemtdBlocksize = this.Config<int>("FILEMTD_BLOCKSIZE")
                    .Prompt("File MTD default block size")
                    .Default(512);

                FilemtdErasesize = this.Config<int>("FILEMTD_ERASESIZE")
                    .Prompt("File MTD default erase block size")
                    .Default(4096);

                FilemtdErasestate = this.Config<Hex>("FILEMTD_ERASESTATE")
                    .Prompt("Simulated erase state")
                    .Default(static () => RuleValue.From("0xff"));

                MtdLoop = this.Config<bool>("MTD_LOOP")
                    .Prompt("Enable MTD loop device")
                    .Default(false);
            }

            Nullmtd = this.Config<bool>("NULLMTD")
                .Prompt("MTD null driver")
                .Default(false)
                .Help("Build support for a MTD null driver.  It simulates an always erased\nMTD device.");

            if (Nullmtd.Value)
            {
                NullmtdBlocksize = this.Config<int>("NULLMTD_BLOCKSIZE")
                    .Prompt("MTD null default block size")
                    .Default(512);

                NullmtdErasesize = this.Config<int>("NULLMTD_ERASESIZE")
                    .Prompt("MTD null default erase block size")
                    .Default(4096);

                NullmtdErasestate = this.Config<Hex>("NULLMTD_ERASESTATE")
                    .Prompt("Simulated erase state")
                    .Default(static () => RuleValue.From("0xff"));
            }

            MtdAt24xx = this.Config<bool>("MTD_AT24XX")
                .Prompt("I2C-based AT24xx eeprom")
                .Default(false)
                .Help("Build support for I2C-based AT24CXX EEPROM(at24c32, at24c64,\nat24c128, at24c256)");
            if (Symbols.MtdAt24xx.Value)
            {
                Symbols.I2c.Value = true;
            }

            if (MtdAt24xx.Value)
            {
                At24xxMulti = this.Config<bool>("AT24XX_MULTI")
                    .Prompt("Multiple AT24XX devices")
                    .Default(false)
                    .Help("Build in additional support for multiple AT24XX devices, each with\ndynamically allocated device structures with a separate I2C\naddresses (but otherwise identical -- support for multiple, different\nAT24xx, devices not yet supported).");

                At24xxSize = this.Config<int>("AT24XX_SIZE")
                    .Prompt("AT24xx size (Kbit)")
                    .Default(64)
                    .Help("This is the XX in the AT24Cxx part number.  For example, if you have\nan AT24C64, then the correct value is 64.\nThis value is also the capacity of the part in kilobits.\nFor example, the 64 supports 64 Kbits or 64/8 = 8 KiB.");

                if (!At24xxMulti.Value)
                {
                    At24xxAddr = this.Config<Hex>("AT24XX_ADDR")
                        .Prompt("AT24XX I2C address")
                        .Default(static () => RuleValue.From("0x50"))
                        .Range(static () => RuleValue.From("0x50"), static () => RuleValue.From("0x57"))
                        .Help("The I2C address of the FLASH part.  This is should be 0b01010aaa\n(where aaa is determined by board/pin configuration).\n\nFor accesses to \"extended memory\" accesses, the driver will set\nbit 3 of this address using 0xb01011aaa as the I2C address.");
                }

                At24xxExtended = this.Config<bool>("AT24XX_EXTENDED")
                    .Prompt("Extended memory")
                    .Default(false)
                    .Help("If the device supports extended memory, then this operation may be\nset to enable the MTDIOC_EXTENDED ioctl() operation.  When the\nextended operation is selected, calls to the driver read method will\nreturn data from the extended memory region.");

                if (At24xxExtended.Value)
                {
                    At24xxExtsize = this.Config<int>("AT24XX_EXTSIZE")
                        .Prompt("Extended memory size (bytes)")
                        .Default(0)
                        .Help("If the device supports extended memory, then this option provides\nthe size of the memory in bytes.\n\nOther, block-oriented access are not effected by this setting");
                }

                At24xxFrequency = this.Config<int>("AT24XX_FREQUENCY")
                    .Prompt("AT24xx I2C bus frequency")
                    .Default(100000)
                    .Help("Set the I2C frequency to use when accessing the AT24CXX EEPROM.\nThis value must represent a valid I2C speed (normally less than\n400.000) or the driver might fail.");
            }

            MtdAt25ee = this.Config<bool>("MTD_AT25EE")
                .Prompt("SPI-based AT25xx EEPROM")
                .Default(false)
                .Help("Build support for SPI-based AT25xx type EEPROMs. MTD on EEPROM can\nperform poorly, so it is possible only usable if the EEPROM has a\nclock speed 10MHz or higher. EEPROMs that use the same commands as\nthe 25AA160 should work OK.\n\nThis is a convenience wrapper around the eeprom/spi_xx25xx driver.\nIt can be configured from the \"EEPROM support\" menu.");
            if (Symbols.MtdAt25ee.Value)
            {
                Symbols.Spi.Value = true;
                Symbols.MtdByteWrite.Value = true;
                Symbols.Eeprom.Value = true;
                Symbols.SpiEe25Xx.Value = true;
            }

            if (MtdAt25ee.Value)
            {
                SelectedBlockSize = this.Choice<BlockSize>(choice =>
                {
                    choice.Prompt("Block Size");
                    choice.Default(BlockSize.UseNativeAt25eeBlockSize);
                    choice.Help("For applications where a file system is used on the AT25 EEPROM,\nthe tiny page sizes will result in very inefficient EEPROM usage.\nIn such cases, it is better if blocks are comprised of \"clusters\" of\npages so that the file system block size is, say, 128, 256 or\n512 bytes.\n\nIn any event, the block size *must* be an even multiple of the\nnumber of pages and, often, needs to be a factor 2.\n\nThis is up to the user to check!");

                    choice.Option(BlockSize.UseNativeAt25eeBlockSize, "USE_NATIVE_AT25EE_BLOCK_SIZE", "Use EEPROM's native block size");

                    choice.Option(BlockSize.ManuallySetAt25eeBlockSize, "MANUALLY_SET_AT25EE_BLOCK_SIZE", "Manually set block size");
                });

                if (SelectedBlockSize.Is(BlockSize.ManuallySetAt25eeBlockSize))
                {
                    ManualAt25eeBlockSize = this.Config<int>("MANUAL_AT25EE_BLOCK_SIZE")
                        .Prompt("Manually-set EEPROM block size")
                        .Default(512);
                }

                At25eeEnableBlockErase = this.Config<bool>("AT25EE_ENABLE_BLOCK_ERASE")
                    .Prompt("Enabled block erase")
                    .Default(false)
                    .Help("EEPROM does not need to be erased before write. However, in some\napplications (e.g if an erase verify is wanted, or if a particular\nfile system requires this) block erase (i.e. writing each byte to\n0xff) can be enabled here.");
            }

            MtdAt25 = this.Config<bool>("MTD_AT25")
                .Prompt("SPI-based AT25 FLASH")
                .Default(false);
            if (Symbols.MtdAt25.Value)
            {
                Symbols.Spi.Value = true;
            }

            if (MtdAt25.Value)
            {
                At25Spimode = this.Config<int>("AT25_SPIMODE")
                    .Prompt("AT25 SPI Mode")
                    .Default(0);

                At25Spifrequency = this.Config<int>("AT25_SPIFREQUENCY")
                    .Prompt("AT25 SPI Frequency")
                    .Default(20000000);
            }

            MtdAt45db = this.Config<bool>("MTD_AT45DB")
                .Prompt("SPI-based AT45DB flash")
                .Default(false);
            if (Symbols.MtdAt45db.Value)
            {
                Symbols.Spi.Value = true;
            }

            if (MtdAt45db.Value)
            {
                At45dbFrequency = this.Config<int>("AT45DB_FREQUENCY")
                    .Prompt("AT45DB frequency")
                    .Default(1000000);

                At45dbPrewait = this.Config<bool>("AT45DB_PREWAIT")
                    .Prompt("Enable higher performance write logic")
                    .Default(true);

                At45dbPwrsave = this.Config<bool>("AT45DB_PWRSAVE")
                    .Prompt("Enable power save")
                    .Default(false);
            }

            MtdIs25xp = this.Config<bool>("MTD_IS25XP")
                .Prompt("SPI-based IS25XP FLASH")
                .Default(false);
            if (Symbols.MtdIs25xp.Value)
            {
                Symbols.Spi.Value = true;
            }

            if (MtdIs25xp.Value)
            {
                Is25xpSpimode = this.Config<int>("IS25XP_SPIMODE")
                    .Prompt("IS25 SPI Mode")
                    .Default(0);

                Is25xpSpifrequency = this.Config<int>("IS25XP_SPIFREQUENCY")
                    .Prompt("IS25 SPI Frequency")
                    .Default(20000000);
            }

            MtdM25p = this.Config<bool>("MTD_M25P")
                .Prompt("SPI-based M25P/MT25Q FLASH")
                .Default(false);
            if (Symbols.MtdM25p.Value)
            {
                Symbols.Spi.Value = true;
            }

            if (MtdM25p.Value)
            {
                M25pSpimode = this.Config<int>("M25P_SPIMODE")
                    .Prompt("M25P SPI mode")
                    .Default(0);

                M25pSpifrequency = this.Config<int>("M25P_SPIFREQUENCY")
                    .Prompt("M25P SPI Frequency")
                    .Default(20000000);

                M25pManufacturer = this.Config<Hex>("M25P_MANUFACTURER")
                    .Prompt("M25P manufacturers ID")
                    .Default(static () => RuleValue.From("0x20"))
                    .Help("Various manufacturers may have produced the parts.\n0x20 is the manufacturer ID for the STMicro MP25x serial FLASH.\nIf, for example, you are using the a Macronix International MX25\nserial FLASH, the correct manufacturer ID would be 0xc2.");

                M25pMemoryType = this.Config<Hex>("M25P_MEMORY_TYPE")
                    .Prompt("M25P memory type ID")
                    .Default(static () => RuleValue.From("0x20"))
                    .Help("The memory type for M25 \"P\" series is 0x20, but the driver also\nsupports \"F\" series devices, such as the EON EN25F80 part which adds\na 4K sector erase capability.  The memory type for \"F\" series parts\nfrom EON is 0x31.  The 4K sector erase size will automatically be\nenabled when filesystems that can use it are enabled, such as SMART.");

                Mt25qMemoryType = this.Config<Hex>("MT25Q_MEMORY_TYPE")
                    .Prompt("MT25Q memory type ID")
                    .Default(static () => RuleValue.From("0xBA"))
                    .Help("The memory type for MT25 \"Q\" series is 0xBA.");

                M25pSubsectorErase = this.Config<bool>("M25P_SUBSECTOR_ERASE")
                    .Prompt("Sub-Sector Erase")
                    .Default(false)
                    .Help("Some devices (such as the EON EN25F80) support a smaller erase block\nsize (4K vs 64K).  This option enables support for sub-sector erase.\nThe SMART file system can take advantage of this option if it is\nenabled.");
            }

            MtdMx25l = this.Config<bool>("MTD_MX25L")
                .Prompt("SPI-based MX25L3233F / MX25L6433F")
                .Default(false)
                .Help("SPI-based driver for Macronix MX25L3233F or MX25L6433F.");
            if (Symbols.MtdMx25l.Value)
            {
                Symbols.Spi.Value = true;
            }

            if (MtdMx25l.Value)
            {
                Mx25lSpimode = this.Config<int>("MX25L_SPIMODE")
                    .Prompt("MX25L SPI mode")
                    .Default(0);

                Mx25lSpifrequency = this.Config<int>("MX25L_SPIFREQUENCY")
                    .Prompt("MX25L SPI Frequency")
                    .Default(20000000);

                Mx25lSector512 = this.Config<bool>("MX25L_SECTOR512")
                    .Prompt("Simulate 512 byte Erase Blocks")
                    .Default(false);

                Mx25lSubsectorErase = this.Config<bool>("MX25L_SUBSECTOR_ERASE")
                    .Prompt("Sub-Sector Erase")
                    .Default(false)
                    .Help("Some devices (such as the EON EN25F80) support a smaller erase block\nsize (4K vs 64K).  This option enables support for sub-sector erase.\nThe SMART file system can take advantage of this option if it is\nenabled.");

                Mx25lDebug = this.Config<bool>("MX25L_DEBUG")
                    .Prompt("Enable driver debug features")
                    .Default(false);
            }

            MtdMx35 = this.Config<bool>("MTD_MX35")
                .Prompt("SPI-based MX35LF1GE4AB / MX35LF2GE4AB")
                .Default(false)
                .Help("SPI-based driver for Macronix MX35LF1GE4AB or MX35LF2GE4AB.");
            if (Symbols.MtdMx35.Value)
            {
                Symbols.Spi.Value = true;
            }

            if (MtdMx35.Value)
            {
                Mx35Spimode = this.Config<int>("MX35_SPIMODE")
                    .Prompt("MX35 SPI mode")
                    .Default(0);

                Mx35Spifrequency = this.Config<int>("MX35_SPIFREQUENCY")
                    .Prompt("MX35 SPI Frequency")
                    .Default(104000000)
                    .Help("SPI frequency for MX35 is 104 MHz.");
            }

            MtdS25fl1 = this.Config<bool>("MTD_S25FL1")
                .Prompt("QuadSPI-based S25FL1 FLASH")
                .Default(false);

            if (MtdS25fl1.Value)
            {
                S25fl1Qspimode = this.Config<int>("S25FL1_QSPIMODE")
                    .Prompt("S25FL1 QuadSPI Mode")
                    .Default(0);

                S25fl1QspiFrequency = this.Config<int>("S25FL1_QSPI_FREQUENCY")
                    .Prompt("S25FL1 QuadSPI Frequency")
                    .Default(108000000)
                    .Help("Per data sheet:\n\u2013 Normal Read (Serial):\n        \u2013 50 MHz clock rate (-40\u00b0C to +85\u00b0C/105\u00b0C)\n        \u2013 45 MHz clock rate (-40\u00b0C to +125\u00b0C)\n\u2013 Fast Read (Serial):\n        \u2013 108 MHz clock rate (-40\u00b0C to +85\u00b0C/105\u00b0C)\n        \u2013 97 MHz clock rate (-40\u00b0C to +125\u00b0C)\n\u2013 Dual Read:\n        \u2013 108 MHz clock rate (-40\u00b0C to +85\u00b0C/105\u00b0C)\n        \u2013 97 MHz clock rate (-40\u00b0C to +125\u00b0C)\n\u2013 Quad Read:\n        \u2013 108 MHz clock rate (-40\u00b0C to +85\u00b0C/105\u00b0C)\n        \u2013 97 MHz clock rate for S25FL164K (-40\u00b0C to +125\u00b0C)\n\n- Clock frequency for all SPI commands except for Read Data\n  command (0x03) and Fast Read command (0x0b): 108 MHz\n- Clock frequency for Read Data command (0x03): 50 MHz\n- Clock frequency for all Fast Read commands SIO and MIO: 108 MHz\n\nIn this implementation, only \"Quad\" reads are performed.");

                S25fl1Sector512 = this.Config<bool>("S25FL1_SECTOR512")
                    .Prompt("Simulate 512 byte Erase Blocks")
                    .Default(false);

                S25fl1Scramble = this.Config<bool>("S25FL1_SCRAMBLE")
                    .Prompt("Scramble data")
                    .Default(false)
                    .Help("Requires driver support for data scrambling/descrambling.");

                if (S25fl1Scramble.Value)
                {
                    S25fl1ScrambleKey = this.Config<Hex>("S25FL1_SCRAMBLE_KEY")
                        .Prompt("Scramble key")
                        .Default(static () => RuleValue.From("0x0baddead"));
                }
            }

            MtdN25qxxx = this.Config<bool>("MTD_N25QXXX")
                .Prompt("QuadSPI-based Micron N25QXXX family FLASH")
                .Default(false)
                .Help("Support the N25Q016A, N25Q032A, N25Q064A, N25Q128A, N25Q256A");

            if (MtdN25qxxx.Value)
            {
                N25qxxxQspimode = this.Config<int>("N25QXXX_QSPIMODE")
                    .Prompt("N25QXXX QuadSPI Mode")
                    .Default(0)
                    .Help("This device can operate in SPI mode 0 or 3.");

                N25qxxxQspiFrequency = this.Config<int>("N25QXXX_QSPI_FREQUENCY")
                    .Prompt("N25QXXX QuadSPI Frequency")
                    .Default(108000000)
                    .Help("- Clock frequency for all SPI commands except for Read Data\n  command (0x03)\n- Clock frequency for Read Data command (0x03): 54 MHz\nIn this implementation, only \"Quad\" reads are performed.");

                N25qxxxSector512 = this.Config<bool>("N25QXXX_SECTOR512")
                    .Prompt("Simulate 512 byte Erase Blocks")
                    .Default(false);
            }

            MtdW25qxxxjv = this.Config<bool>("MTD_W25QXXXJV")
                .Prompt("QuadSPI-based Winbond W25QXXXJV family FLASH")
                .Default(false)
                .Help("Support the W25Q016JV, W25Q032JV, W25Q064JV, W25Q128JV, W25Q256JV,\nW25Q512JV, W25Q01JV");

            if (MtdW25qxxxjv.Value)
            {
                W25qxxxjvQspimode = this.Config<int>("W25QXXXJV_QSPIMODE")
                    .Prompt("W25QXXXJV QuadSPI Mode")
                    .Default(0)
                    .Help("This device can operate in SPI mode 0 or 3.");

                W25qxxxjvQspiFrequency = this.Config<int>("W25QXXXJV_QSPI_FREQUENCY")
                    .Prompt("W25QXXXJV QuadSPI Frequency")
                    .Default(133000000)
                    .Help("Per data sheet:\n\u2013 133MHz Single, Dual/Quad SPI clocks\n\u2013 266/532MHz equivalent Dual/Quad SPI\n\u2013 66MB/S continuous data transfer rate");

                W25qxxxjvSector512 = this.Config<bool>("W25QXXXJV_SECTOR512")
                    .Prompt("Simulate 512 byte Erase Blocks")
                    .Default(false);
            }

            MtdMx25rxx = this.Config<bool>("MTD_MX25RXX")
                .Prompt("QuadSPI-based Macronix MX25RXX family FLASH")
                .Default(false)
                .Help("Support the MX25R6435F chip");

            if (MtdMx25rxx.Value)
            {
                Mx25rxxQspimode = this.Config<int>("MX25RXX_QSPIMODE")
                    .Prompt("MX25RXX QuadSPI Mode")
                    .Default(0)
                    .Help("This device can operate in SPI mode 0 or 3.");

                Mx25rxxQspiFrequency = this.Config<int>("MX25RXX_QSPI_FREQUENCY")
                    .Prompt("MX25RXX QuadSPI Frequency")
                    .Default(33000000)
                    .Help("Clock frequency for all SPI commands except for Read Data\ncommand. Dual and Quad read methods need different frequency\nin low power mode (Only Quad read is supported in this driver).");

                Mx25rxxQspiReadFrequency = this.Config<int>("MX25RXX_QSPI_READ_FREQUENCY")
                    .Prompt("MX25RXX QuadSPI Read command frequency")
                    .Default(8000000)
                    .Help("Clock frequency for read data command.\nOnly Quad read is supported in this driver.");

                Mx25rxxSector512 = this.Config<bool>("MX25RXX_SECTOR512")
                    .Prompt("Simulate 512 byte Erase Blocks")
                    .Default(false);

                Mx25rxxPage128 = this.Config<bool>("MX25RXX_PAGE128")
                    .Prompt("128 byte size pages")
                    .Default(false);

                Mx25rxxLxx = this.Config<bool>("MX25RXX_LXX")
                    .Prompt("Run MX25RXX driver in MX25LXX mode")
                    .Default(false);
            }

            MtdGd55 = this.Config<bool>("MTD_GD55")
                .Prompt("QuadSPI-based GigaDevices GD55 family FLASH")
                .Default(false)
                .Help("Support GD55 QSPI devices");

            if (MtdGd55.Value)
            {
                MtdGd55Qspimode = this.Config<int>("MTD_GD55_QSPIMODE")
                    .Prompt("MTD_GD55 QuadSPI Mode")
                    .Default(3)
                    .Help("This device can operate in SPI mode 0 or 3.");

                MtdGd55Frequency = this.Config<int>("MTD_GD55_FREQUENCY")
                    .Prompt("MTD_GD55 QSPI Frequency")
                    .Default(133000000)
                    .Help("Clock frequency for all instructions except for non-QSPI read\ncommands (e.g. Read ID) and DTR read, neither of which are used in\nthis driver)");

                MtdGd55Sector512 = this.Config<bool>("MTD_GD55_SECTOR512")
                    .Prompt("Emulate 512 byte Erase Blocks")
                    .Default(false)
                    .Help("This is used to map the native 256 byte sectors to 512 byte sectors.\nIt is useful if using a file system that demands 512 byte sectors,\nsuch as FAT");
            }

            MtdSmart = this.Config<bool>("MTD_SMART")
                .Prompt("Sector Mapped Allocation for Really Tiny (SMART) Flash support")
                .Default(false)
                .Help("The MP25x series of Flash devices are typically very small and have a\nvery large erase block size.  This causes issues with the standard\nFlash Translation Layer block driver since it tries to allocate a RAM\nblock the size of a flash erase block, which is typically 64K.\nThis block driver uses a different approach     to sacrifice performance\nfor RAM memory footprint by saving data in sectors (typically 2K - 4K\nbased on memory size) and relocating sectors as needed when     an erase\nblock needs to be erased.");

            if (MtdSmart.Value)
            {
                SmartDevLoop = this.Config<bool>("SMART_DEV_LOOP")
                    .Prompt("Enable SMART loop device")
                    .Default(false)
                    .Help("Supports a smart loop device that can be used to export a\nfile (or character device) as a SMART block device.");
                if (Symbols.SmartDevLoop.Value)
                {
                    Symbols.Filemtd.Value = true;
                }

                MtdSmartSectorSize = this.Config<int>("MTD_SMART_SECTOR_SIZE")
                    .Prompt("SMART Device sector size")
                    .Default(1024)
                    .Help("Sets the size of a single allocation on the SMART device.\nLarger sector sizes reduce overhead per sector, but cause more wasted\nspace with a lot of smaller files.");

                if (Symbols.DrvrWritebuffer.Value)
                {
                    MtdSmartWritebuffer = this.Config<bool>("MTD_SMART_WRITEBUFFER")
                        .Prompt("Enable SMART write buffering")
                        .Default(false);
                }

                if (Symbols.DrvrReadahead.Value)
                {
                    MtdSmartReadahead = this.Config<bool>("MTD_SMART_READAHEAD")
                        .Prompt("Enable SMART read-ahead buffering")
                        .Default(false);
                }

                if (MtdSmart.Value)
                {
                    MtdSmartWearLevel = this.Config<bool>("MTD_SMART_WEAR_LEVEL")
                        .Prompt("Support FLASH wear leveling")
                        .Default(true)
                        .Help("Adds extra logic and RAM to guarantee equal wear leveling of the\nFLASH device by recording and monitoring erase block operations and\nselecting sector allocations to ensure all erase blocks are worn\nevenly.  This will evenly wear both dynamic and static data on the\ndevice.");
                }

                if (MtdSmartWearLevel.Value && !Symbols.SmartCrc16.Value)
                {
                    MtdSmartConvertWearFormat = this.Config<bool>("MTD_SMART_CONVERT_WEAR_FORMAT")
                        .Prompt("Convert existing non wear leveling FLASH to wear leveling")
                        .Default(false)
                        .Help("Adds a little extra code which detects an existing SMART format on a\ndevice that was created prior to the wear leveling implementation.\nThis conversion only works if either no CRC is being used or if CRC-8\nis being used as other CRC versions use a different header format and\nrequire a mksmartfs on the device even if an existing format is there");
                }

                if (MtdSmart.Value)
                {
                    MtdSmartEnableCrc = this.Config<bool>("MTD_SMART_ENABLE_CRC")
                        .Prompt("Enable Sector CRC error detection")
                        .Default(false)
                        .Help("Enables logic to compute and validate a CRC for logical sectors.\nThe CRC is calculated for all bytes in the logical sector.\nThe CRC size is selectable (8-bit, 16-bit, 32-bit). For added\nprotection, larger CRCs should be used with larger (2K - 4K) sector\nsizes.  Enabling CRC protection will cause increased sector\nrelocation and increased erase block erasures since directory and\nwear-level status updates can no longer be performed in-place and\nmandate re-writing the information to a new sector.\n\nAn 8-bit CRC protection scheme can be added to an existing non-CRC\nformatted SMART volume without needing to reformat the drive. As\nsectors are re-written or relocated, they will be converted to CRC\nprotected sectors.");
                }

                if (MtdSmartEnableCrc.Value)
                {
                    SelectedCrcLevelSelection = this.Choice<CrcLevelSelection>(choice =>
                    {
                        choice.Prompt("CRC level selection");
                        choice.Default(CrcLevelSelection.Value8);
                        choice.Help("Select the level of CRC protection implemented in the SMART MTD layer.\nSmaller CRC selection uses less overhead per logical sectors, but\nalso has a higher probability of not detecting multiple bit errors.\nDevices with larger logical sector sizes should use a larger CRC.");

                        choice.Option(CrcLevelSelection.Value8, "SMART_CRC_8", "CRC-8");

                        choice.Option(CrcLevelSelection.Value16, "SMART_CRC_16", "CRC-16");
                    });
                }

                MtdSmartFsck = this.Config<bool>("MTD_SMART_FSCK")
                    .Prompt("Enable SMART file system check")
                    .Default(false)
                    .Help("Enables fsck to check and repair the SMART file system.");

                if (MtdSmartFsck.Value && MtdSmartEnableCrc.Value)
                {
                    MtdSmartFsckEnableCrc = this.Config<bool>("MTD_SMART_FSCK_ENABLE_CRC")
                        .Prompt("Enable SMART file system CRC check during fsck")
                        .Default(false)
                        .Help("Enables CRC check during fsck. It's possible to check the file\nsystem strictly, but it takes long time to do fsck.");
                }

                if (MtdSmart.Value)
                {
                    MtdSmartMinimizeRam = this.Config<bool>("MTD_SMART_MINIMIZE_RAM")
                        .Prompt("Minimize SMART RAM usage using logical sector cache")
                        .Default(static () => RuleValue.From("0"))
                        .Help("Reduces RAM usage in the SMART MTD layer by replacing the 1-for-1\nlogical to physical sector map with a smaller cache-based structure.\nThis can save a considerable amount of RAM on devices with a large\nsector count, but at the expense of increased read/write times when a\ncache miss occurs.  If the requested logical sector has not been\ncached, then the device will need to be scanned to located it on the\nphysical medium.");
                }

                if (MtdSmartMinimizeRam.Value)
                {
                    MtdSmartSectorCacheSize = this.Config<int>("MTD_SMART_SECTOR_CACHE_SIZE")
                        .Prompt("Number of entries in the SMART logical sector cache")
                        .Default(512)
                        .Help("Sets the size of the cache used for logical to physical sector\nmapping.  A     larger number allows larger files to be \"seek\"ed randomly\nwithout encountering cache misses. Any files larger than\nCACHE_SIZE * SECTOR_SIZE that are sought start to end will cause the\ncache to flush forcing manual scanning of the MTD device to find the\nlogical to physical mappings.");
                }

                if (MtdSmartMinimizeRam.Value)
                {
                    MtdSmartSectorPackCounts = this.Config<bool>("MTD_SMART_SECTOR_PACK_COUNTS")
                        .Prompt("Pack free and release counts when possible")
                        .Default(true)
                        .Help("For volumes with 16 sectors per erase block or less, this option\ncauses the free sector and released sector counts used for allocation\nand garbage collection to be packed such that two values are stored\nper byte.  For volumes with 16 sectors per erase block, the 4 LSBs\nare packed and all of the high-order bits are packed separately\n(8 per byte).  This squeezes even more RAM out.");
                }

                if (MtdSmart.Value)
                {
                    MtdSmartSectorEraseDebug = this.Config<bool>("MTD_SMART_SECTOR_ERASE_DEBUG")
                        .Prompt("Track Erase Block erasure counts")
                        .Default(false)
                        .Help("Allocates an Erase Block erase count array and keeps track of the\nnumber of erases per erase block.  This data is then presented on the\nprocfs interface.");
                }

                if (MtdSmart.Value)
                {
                    MtdSmartAllocDebug = this.Config<bool>("MTD_SMART_ALLOC_DEBUG")
                        .Prompt("RAM Allocation Debug")
                        .Default(false)
                        .Help("Records all SMART MTD layer allocations for debug purposes and makes\nthem accessible from the ProcFS interface if it is enabled.");
                }
            }

            MtdRamtron = this.Config<bool>("MTD_RAMTRON")
                .Prompt("SPI-based RAMTRON NVRAM Devices FM25V10")
                .Default(false)
                .Help("SPI-based RAMTRON NVRAM Devices FM25V10");
            if (Symbols.MtdRamtron.Value)
            {
                Symbols.Spi.Value = true;
            }

            if (MtdRamtron.Value)
            {
                RamtronSetspeed = this.Config<bool>("RAMTRON_SETSPEED")
                    .Prompt("Adjustable bus speed")
                    .Default(false)
                    .Help("Select an option to provide an ioctl, MTDIOC_SETSPEED call that\nsupports dynamic selection of the RAMTRON bus speed.");

                RamtronChunking = this.Config<bool>("RAMTRON_CHUNKING")
                    .Prompt("Support chunked writes")
                    .Default(false)
                    .Help("Some Re-RAMs like MB85AS4MT have write buffer size limitation and\nrequire smaller, \"chunked\" writes.");

                RamtronEmulateSectorShift = this.Config<int>("RAMTRON_EMULATE_SECTOR_SHIFT")
                    .Prompt("RAMTRON emulates sector size by setting shift value")
                    .Default(9)
                    .Help("RAMTRON devices do not have pages and sectors.\nFor purpose of the VFAT file system, we emulate them.\n\nSpecify sector shift value to determine emulated sector size.\nThe relationship between sector shift value and emulated sector size\nis described in the equation:\nRAMTRON_EMULATE_SECTOR_SIZE = (1 << RAMTRON_EMULATE_SECTOR_SHIFT)\n\nsector shift value      : sector size in bytes\n                                0       : 1\n                                1       : 2\n                                2       : 4\n                                3       : 8\n                                4       : 16\n                                5       : 32\n                                6       : 64\n                                7       : 128\n                                8       : 256\n                                9       : 512");

                RamtronEmulatePageShift = this.Config<int>("RAMTRON_EMULATE_PAGE_SHIFT")
                    .Prompt("RAMTRON emulates page size by setting shift value")
                    .Default(9)
                    .Help("RAMTRON devices do not have pages and sectors.\nFor purpose of the VFAT file system, we emulate them.\n\nSpecify page shift value to determine emulated page size.\nThe relationship between page shift value and emulated page size is\ndescribed in the equation:\nRAMTRON_EMULATE_PAGE_SIZE = (1 << RAMTRON_EMULATE_PAGE_SHIFT)\n\npage shift value        : page size in bytes\n                                0       : 1\n                                1       : 2\n                                2       : 4\n                                3       : 8\n                                4       : 16\n                                5       : 32\n                                6       : 64\n                                7       : 128\n                                8       : 256\n                                9       : 512");
            }

            MtdSst25 = this.Config<bool>("MTD_SST25")
                .Prompt("SPI-based SST25 FLASH")
                .Default(false);
            if (Symbols.MtdSst25.Value)
            {
                Symbols.Spi.Value = true;
            }

            if (MtdSst25.Value)
            {
                Sst25Spimode = this.Config<int>("SST25_SPIMODE")
                    .Prompt("SST25 SPI Mode")
                    .Default(0);

                Sst25Spifrequency = this.Config<int>("SST25_SPIFREQUENCY")
                    .Prompt("SST25 SPI Frequency")
                    .Default(20000000);

                Sst25Readonly = this.Config<bool>("SST25_READONLY")
                    .Prompt("SST25 Read-Only FLASH")
                    .Default(false);

                Sst25Sector512 = this.Config<bool>("SST25_SECTOR512")
                    .Prompt("Simulate 512 byte Erase Blocks")
                    .Default(false);

                Sst25Slowwrite = this.Config<bool>("SST25_SLOWWRITE")
                    .Default(false)
                    .Help("There used to be a bug in the current code when using the higher\nspeed AAI write sequence. The nature of the bug is that the WRDI\ninstruction is not working. At the end of the AAI sequence, the\nstatus register continues to report that the SST25 is write enabled\n(WEL bit) and in AAI mode (AAI bit).\nThis has been fixed by David Sidrane!");

                Sst25Slowread = this.Config<bool>("SST25_SLOWREAD")
                    .Default(false);
            }

            MtdSst25xx = this.Config<bool>("MTD_SST25XX")
                .Prompt("SPI-based SST25XX FLASH (64-MBit and larger)")
                .Default(false)
                .Help("With the 64 MBit and larger parts, SST changed the write mechanism to\nsupport page write instead of byte/word write like the smaller parts.\nAs a result, the SST25 driver is not compatible with the larger\ndensity parts, and the SST25XX driver must be used instead.");
            if (Symbols.MtdSst25xx.Value)
            {
                Symbols.Spi.Value = true;
            }

            if (MtdSst25xx.Value)
            {
                Sst25xxSpimode = this.Config<int>("SST25XX_SPIMODE")
                    .Prompt("SST25 SPI Mode")
                    .Default(0);

                Sst25xxSpifrequency = this.Config<int>("SST25XX_SPIFREQUENCY")
                    .Prompt("SST25 SPI Frequency")
                    .Default(20000000);

                Sst25xxManufacturer = this.Config<Hex>("SST25XX_MANUFACTURER")
                    .Prompt("Manufacturers ID")
                    .Default(static () => RuleValue.From("0xBF"))
                    .Help("Various manufacturers may have produced the parts.  0xBF is the\nmanufacturer ID for the parts manufactured by SST.");

                Sst25xxMemoryType = this.Config<Hex>("SST25XX_MEMORY_TYPE")
                    .Prompt("Memory type ID")
                    .Default(static () => RuleValue.From("0x25"))
                    .Help("The memory type for SST25VF065 series is 0x25, but this can be\nmodified if needed to support compatible devices from different\nmanufacturers.");
            }

            MtdSst26 = this.Config<bool>("MTD_SST26")
                .Prompt("SPI/QSPI-based SST26XX FLASHes (16,32,64-MBit)")
                .Default(false)
                .Help("These part are also different from SST25 and SST25XX, they support\nboth SPI and QSPI.");
            if (Symbols.MtdSst26.Value)
            {
                Symbols.Spi.Value = true;
            }

            if (MtdSst26.Value)
            {
                Sst26Spimode = this.Config<int>("SST26_SPIMODE")
                    .Prompt("SST26 (Q)SPI Mode")
                    .Default(0);

                Sst26Spifrequency = this.Config<int>("SST26_SPIFREQUENCY")
                    .Prompt("SST26 (Q)SPI Frequency")
                    .Default(64000000);

                Sst26Manufacturer = this.Config<Hex>("SST26_MANUFACTURER")
                    .Prompt("Manufacturers ID")
                    .Default(static () => RuleValue.From("0xBF"))
                    .Help("Various manufacturers may have produced the parts.  0xBF is the\nmanufacturer ID for the parts manufactured by SST.");

                Sst26MemoryType = this.Config<Hex>("SST26_MEMORY_TYPE")
                    .Prompt("Memory type ID")
                    .Default(static () => RuleValue.From("0x26"))
                    .Help("The memory type for SST26VF0xx series is 0x26, but this can be\nmodified if needed to support compatible devices from different\nmanufacturers.");

                if (Symbols.DebugFs.Value)
                {
                    Sst26Debug = this.Config<bool>("SST26_DEBUG")
                        .Prompt("Debug output from the SST26 driver")
                        .Default(false);
                }
            }

            MtdSst39fv = this.Config<bool>("MTD_SST39FV")
                .Prompt("SST39FV NOR FLASH")
                .Default(false)
                .Help("Selects 16-bit SST NOR FLASH.  This includes support for:\n\nSST39FV1601/SST39FV1602:  2Mb\nSST39FV3201/SST39FV3202:  4Mb");

            if (MtdSst39fv.Value)
            {
                Sst39vfBaseAddress = this.Config<Hex>("SST39VF_BASE_ADDRESS")
                    .Prompt("SST39FV bass address")
                    .Default(static () => RuleValue.From("0x00000000"))
                    .Help("This is the address where the SST29VF FLASH can be found in memory.");
            }

            MtdW25 = this.Config<bool>("MTD_W25")
                .Prompt("SPI-based W25 FLASH")
                .Default(false);
            if (Symbols.MtdW25.Value)
            {
                Symbols.Spi.Value = true;
            }

            if (MtdW25.Value)
            {
                W25Spimode = this.Config<int>("W25_SPIMODE")
                    .Prompt("W25 SPI Mode")
                    .Default(0);

                W25Spifrequency = this.Config<int>("W25_SPIFREQUENCY")
                    .Prompt("W25 SPI Frequency")
                    .Default(20000000);

                if (Symbols.SpiDelayControl.Value)
                {
                    W25StartDelay = this.Config<int>("W25_START_DELAY")
                        .Prompt("W25 SPI start delay")
                        .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1000000"))
                        .Default(0)
                        .Help("The delay between CS active and first CLK. In ns.");
                }

                if (Symbols.SpiDelayControl.Value)
                {
                    W25StopDelay = this.Config<int>("W25_STOP_DELAY")
                        .Prompt("W25 SPI stop delay")
                        .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1000000"))
                        .Default(0)
                        .Help("The delay between last CLK and CS inactive. In ns.");
                }

                if (Symbols.SpiDelayControl.Value)
                {
                    W25CsDelay = this.Config<int>("W25_CS_DELAY")
                        .Prompt("W25 SPI chip select delay")
                        .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1000000"))
                        .Default(0)
                        .Help("The delay between CS inactive and CS active again. In ns.");
                }

                if (Symbols.SpiDelayControl.Value)
                {
                    W25Ifdelay = this.Config<int>("W25_IFDELAY")
                        .Prompt("W25 SPI frames delay")
                        .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1000000"))
                        .Default(0)
                        .Help("The delay between consecutive frames. In ns.");
                }

                W25Readonly = this.Config<bool>("W25_READONLY")
                    .Prompt("W25 Read-Only FLASH")
                    .Default(false);

                W25Sector512 = this.Config<bool>("W25_SECTOR512")
                    .Prompt("Simulate 512 byte Erase Blocks")
                    .Default(false);

                W25Slowread = this.Config<bool>("W25_SLOWREAD")
                    .Prompt("Enable slow read mode")
                    .Default(false);

                W25Debug = this.Config<bool>("W25_DEBUG")
                    .Prompt("Enable syslog W25 specific syslog traces")
                    .Default(false);
            }

            MtdGd25 = this.Config<bool>("MTD_GD25")
                .Prompt("SPI-based GD25 FLASH")
                .Default(false);
            if (Symbols.MtdGd25.Value)
            {
                Symbols.Spi.Value = true;
            }

            if (MtdGd25.Value)
            {
                Gd25Spimode = this.Config<int>("GD25_SPIMODE")
                    .Prompt("GD25 SPI Mode")
                    .Default(0);

                Gd25Spifrequency = this.Config<int>("GD25_SPIFREQUENCY")
                    .Prompt("GD25 SPI Frequency")
                    .Default(20000000);

                Gd25Readonly = this.Config<bool>("GD25_READONLY")
                    .Prompt("GD25 Read-Only FLASH")
                    .Default(false);

                Gd25Slowread = this.Config<bool>("GD25_SLOWREAD")
                    .Default(false);

                if (Symbols.SpiDelayControl.Value)
                {
                    Gd25StartDelay = this.Config<int>("GD25_START_DELAY")
                        .Prompt("GD25 startdelay")
                        .Help("The delay between CS active and first CLK. In ns.")
                        .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1000000"))
                        .Default(5000);
                }

                if (Symbols.SpiDelayControl.Value)
                {
                    Gd25StopDelay = this.Config<int>("GD25_STOP_DELAY")
                        .Prompt("GD25 stopdelay")
                        .Help("The delay between last CLK and CS inactive. In ns.")
                        .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1000000"))
                        .Default(5000);
                }

                if (Symbols.SpiDelayControl.Value)
                {
                    Gd25CsDelay = this.Config<int>("GD25_CS_DELAY")
                        .Prompt("GD25 csdelay")
                        .Help("The delay between CS inactive and CS active again. In ns.")
                        .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1000000"))
                        .Default(5000);
                }

                if (Symbols.SpiDelayControl.Value)
                {
                    Gd25Ifdelay = this.Config<int>("GD25_IFDELAY")
                        .Prompt("GD25 ifdelay")
                        .Help("The delay between frames. In ns.")
                        .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1000000"))
                        .Default(5000);
                }
            }

            MtdGd5f = this.Config<bool>("MTD_GD5F")
                .Prompt("SPI-based GD5F nand FLASH")
                .Default(false);
            if (Symbols.MtdGd5f.Value)
            {
                Symbols.Spi.Value = true;
                Symbols.FtlBbm.Value = true;
            }

            if (MtdGd5f.Value)
            {
                Gd5fSpimode = this.Config<int>("GD5F_SPIMODE")
                    .Prompt("GD5F SPI Mode")
                    .Default(0);

                Gd5fSpifrequency = this.Config<int>("GD5F_SPIFREQUENCY")
                    .Prompt("GD5F SPI Frequency")
                    .Default(20000000);
            }

            MtdW25n = this.Config<bool>("MTD_W25N")
                .Prompt("SPI-based W25N NAND FLASH")
                .Default(false)
                .Help("Enable support for Winbond W25N SPI NAND flash.\nCurrently only W25N01GV (1Gbit/128MB) is supported.");
            if (Symbols.MtdW25n.Value)
            {
                Symbols.Spi.Value = true;
            }

            if (MtdW25n.Value)
            {
                W25nSpimode = this.Config<int>("W25N_SPIMODE")
                    .Prompt("W25N SPI Mode")
                    .Default(0);

                W25nSpifrequency = this.Config<int>("W25N_SPIFREQUENCY")
                    .Prompt("W25N SPI Frequency")
                    .Default(20000000)
                    .Help("W25N01GV supports up to 104 MHz.");
            }

            MtdDhara = this.Config<bool>("MTD_DHARA")
                .Prompt("MTD Nandflash use dhara map")
                .Default(false);

            if (MtdDhara.Value)
            {
                DharaGcRatio = this.Config<int>("DHARA_GC_RATIO")
                    .Prompt("dhara garbage collection ratio")
                    .Default(4);

                DharaReadNcaches = this.Config<int>("DHARA_READ_NCACHES")
                    .Prompt("dhara read cache numbers")
                    .Default(4);
            }

            MtdNvblk = this.Config<bool>("MTD_NVBLK")
                .Prompt("MTD using Non Volatile BLock driver")
                .Default(false);

            if (MtdNvblk.Value)
            {
                MtdNvblkDefaultLbs = this.Config<int>("MTD_NVBLK_DEFAULT_LBS")
                    .Prompt("nvblk (logical) block size")
                    .Default(256);

                MtdNvblkDefaultIobs = this.Config<int>("MTD_NVBLK_DEFAULT_IOBS")
                    .Prompt("nvblk io block size (block device sector size)")
                    .Default(512);

                MtdNvblkDefaultSpeb = this.Config<int>("MTD_NVBLK_DEFAULT_SPEB")
                    .Prompt("nvblk spare erase blocks")
                    .Default(1);
            }

            MtdCfi = this.Config<bool>("MTD_CFI")
                .Prompt("CFI(common flash interface) NOR FLASH")
                .Default(false)
                .Help("Support CFI(common flash interface) NOR FLASH.");

            if (MtdCfi.Value)
            {
                MtdCfiPageSize = this.Config<int>("MTD_CFI_PAGE_SIZE")
                    .Prompt("Page Size of MTD CFI NOR FLASH (bytes)")
                    .Default(16)
                    .Range(static () => RuleValue.From("1"), static () => RuleValue.From("524288"))
                    .Help("Configure the write page size (in bytes) used by the CFI NOR Flash\ndriver. The value must be at least 1 and should not exceed the maximum\nwrite buffer size supported by the CFI device.\nIn the driver, this capability is typically exposed as the device's\n\"write page size\" parameter for each write, so this configuration\nvalue should be chosen such that it is equal to write page size for\nthe target flash.");
            }
        }
    }
}
