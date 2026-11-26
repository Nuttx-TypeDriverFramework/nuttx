using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Drivers.Mtd;

internal sealed class MtdMenu : Menu
{
    public enum SelectMtdConfigSolution { Config, ConfigNvs, ConfigNone }
    public enum CrcLevelSelection { Value8, Value16 }
    public Config<bool> Mtd { get; private set; } = null!;
    public Config<bool> MtdPartition { get; private set; } = null!;
    public Config<bool> FtlBbm { get; private set; } = null!;
    public Config<bool> MtdSect512 { get; private set; } = null!;
    public Config<Hex> MtdSect512ErasedState { get; private set; } = null!;
    public Config<bool> MtdSect512Readonly { get; private set; } = null!;
    public Config<bool> MtdPartitionNames { get; private set; } = null!;
    public Config<bool> MtdByteWrite { get; private set; } = null!;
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
    public Config<int> MtdNandMaxspareextrabytes { get; private set; } = null!;
    public Config<bool> MtdNandEmbeddedecc { get; private set; } = null!;
    public Config<bool> MtdNandRam { get; private set; } = null!;
    public Config<int> MtdNandRamSize { get; private set; } = null!;
    public Config<bool> MtdNandRamDebug { get; private set; } = null!;
    public Config<int> MtdNandRamDebugLevel { get; private set; } = null!;
    public Config<int> MtdNandRamStatus { get; private set; } = null!;
    public Config<bool> MtdNandWrapper { get; private set; } = null!;
    public Config<int> MtdNandWrapperDebugLevel { get; private set; } = null!;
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
    public Config<bool> MtdSmart { get; private set; } = null!;
    public Config<bool> SmartDevLoop { get; private set; } = null!;
    public Config<int> MtdSmartSectorSize { get; private set; } = null!;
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
    public Config<bool> MtdDhara { get; private set; } = null!;
    public Config<int> DharaGcRatio { get; private set; } = null!;
    public Config<int> DharaReadNcaches { get; private set; } = null!;
    public Config<bool> MtdNvblk { get; private set; } = null!;
    public Config<int> MtdNvblkDefaultLbs { get; private set; } = null!;
    public Config<int> MtdNvblkDefaultIobs { get; private set; } = null!;
    public Config<int> MtdNvblkDefaultSpeb { get; private set; } = null!;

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
                    .Default(true)
                    .Help("Build in logic to support software calculation of ECC.");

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
        }
    }
}
