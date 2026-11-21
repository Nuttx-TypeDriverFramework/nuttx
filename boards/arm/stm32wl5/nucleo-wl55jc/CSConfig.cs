using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Stm32wl5.NucleoWl55jc;

internal sealed class NucleoWl55jcMenu : Menu
{
    public enum FilesystemOfUserPartition1 { Rawfs, Nxffs, Smartfs, Mtdconfig }
    public enum FilesystemOfUserPartition2 { Rawfs, Nxffs, Smartfs, Mtdconfig }
    public enum FilesystemOfUserPartition3 { Rawfs, Nxffs, Smartfs, Mtdconfig }
    public enum FilesystemOfUserPartition4 { Rawfs, Nxffs, Smartfs, Mtdconfig }
    public Config<bool> ArchBoardNucleoWl55jcDemoLedIrq { get; private set; } = null!;
    public Config<bool> ArchBoardEnableCpu2 { get; private set; } = null!;
    public Config<bool> ArchBoardIpcc { get; private set; } = null!;
    public Config<int> ArchBoardIpccChan1Rxbuf { get; private set; } = null!;
    public Config<int> ArchBoardIpccChan1Txbuf { get; private set; } = null!;
    public Config<bool> ArchBoardIpccChan2 { get; private set; } = null!;
    public Config<int> ArchBoardIpccChan2Rxbuf { get; private set; } = null!;
    public Config<int> ArchBoardIpccChan2Txbuf { get; private set; } = null!;
    public Config<bool> ArchBoardIpccChan3 { get; private set; } = null!;
    public Config<int> ArchBoardIpccChan3Rxbuf { get; private set; } = null!;
    public Config<int> ArchBoardIpccChan3Txbuf { get; private set; } = null!;
    public Config<bool> ArchBoardIpccChan4 { get; private set; } = null!;
    public Config<int> ArchBoardIpccChan4Rxbuf { get; private set; } = null!;
    public Config<int> ArchBoardIpccChan4Txbuf { get; private set; } = null!;
    public Config<bool> ArchBoardIpccChan5 { get; private set; } = null!;
    public Config<int> ArchBoardIpccChan5Rxbuf { get; private set; } = null!;
    public Config<int> ArchBoardIpccChan5Txbuf { get; private set; } = null!;
    public Config<bool> ArchBoardIpccChan6 { get; private set; } = null!;
    public Config<int> ArchBoardIpccChan2Rxbuf2 { get; private set; } = null!;
    public Config<int> ArchBoardIpccChan6Txbuf { get; private set; } = null!;
    public Config<bool> ArchBoardFlashMount { get; private set; } = null!;
    public Config<int> ArchBoardFlashBlProgSize { get; private set; } = null!;
    public Config<int> ArchBoardFlashCpu1ProgSize { get; private set; } = null!;
    public Config<int> ArchBoardFlashCpu2ProgSize { get; private set; } = null!;
    public Config<int> ArchBoardFlashPart1Size { get; private set; } = null!;
    public Config<string> ArchBoardFlashPart1Name { get; private set; } = null!;
    public Config<string> ArchBoardFlashPart1Mnt { get; private set; } = null!;
    public Config<string> ArchBoardFlashPart1Fs { get; private set; } = null!;
    public Choice<FilesystemOfUserPartition1> SelectedFilesystemOfUserPartition1 { get; private set; } = null!;
    public Config<int> ArchBoardFlashPart2Size { get; private set; } = null!;
    public Config<string> ArchBoardFlashPart2Name { get; private set; } = null!;
    public Config<string> ArchBoardFlashPart2Mnt { get; private set; } = null!;
    public Config<string> ArchBoardFlashPart2Fs { get; private set; } = null!;
    public Choice<FilesystemOfUserPartition2> SelectedFilesystemOfUserPartition2 { get; private set; } = null!;
    public Config<int> ArchBoardFlashPart3Size { get; private set; } = null!;
    public Config<string> ArchBoardFlashPart3Name { get; private set; } = null!;
    public Config<string> ArchBoardFlashPart3Mnt { get; private set; } = null!;
    public Config<string> ArchBoardFlashPart3Fs { get; private set; } = null!;
    public Choice<FilesystemOfUserPartition3> SelectedFilesystemOfUserPartition3 { get; private set; } = null!;
    public Config<int> ArchBoardFlashPart4Size { get; private set; } = null!;
    public Config<string> ArchBoardFlashPart4Name { get; private set; } = null!;
    public Config<string> ArchBoardFlashPart4Mnt { get; private set; } = null!;
    public Config<string> ArchBoardFlashPart4Fs { get; private set; } = null!;
    public Choice<FilesystemOfUserPartition4> SelectedFilesystemOfUserPartition4 { get; private set; } = null!;
    public NucleoWl55jcEInkSsd1680PinsConfigMenu EInkSsd1680PinsConfig { get; private set; } = null!;

    internal NucleoWl55jcMenu()
    {
        if (Symbols.ArchBoardNucleoWl55jc.Value)
        {
            if (Symbols.ArchButtons.Value)
            {
                if (Symbols.BoardLateInitialize.Value)
                {
                    ArchBoardNucleoWl55jcDemoLedIrq = this.Config<bool>("ARCH_BOARD_NUCLEO_WL55JC_DEMO_LED_IRQ")
                        .Prompt("[demo] LED on button interrupt")
                        .Help("When enabled, pressing B3 button will toggle red LED.\nThis options is mostly for demo purposes of how one\ncan install GPIO interrupt.");
                }
            }

            ArchBoardEnableCpu2 = this.Config<bool>("ARCH_BOARD_ENABLE_CPU2")
                .Prompt("Enable CPU2 on startup")
                .Default(false)
                .Help("When enabled, CPU2 (cortex-m0) will be started up. CPU2\nwill be booted after all initialization on CPU1 is done.");

            ArchBoardIpcc = this.Config<bool>("ARCH_BOARD_IPCC", isMenu: true)
                .Prompt("Enabled IPCC")
                .Default(false)
                .Help("Enables IPCC (inter processor communication controller)\nto exchange data between CPU1 and CPU2. Channels are\nindexed from 0. IPCC will be accessible as character\ndevice under \"/dev/ipccN\" path, where N is an ipcc channel.");
            if (Symbols.ArchBoardIpcc.Value)
            {
                Symbols.Ipcc.Value = true;
                Symbols.Stm32Ipcc.Value = true;
            }

            if (ArchBoardIpcc.Value)
            {
                if (!Symbols.IpccBuffered.Value)
                {
                    this.Comment("IPCC buffering is off, enable IPCC_BUFFERED to configure buffers");
                }

                this.Comment("IPCC channel 1 enabled by default");

                if (Symbols.IpccBuffered.Value)
                {
                    ArchBoardIpccChan1Rxbuf = this.Config<int>("ARCH_BOARD_IPCC_CHAN1_RXBUF")
                        .Prompt("Channel 1 RX buffer size")
                        .Default(256);
                }

                if (Symbols.IpccBuffered.Value)
                {
                    ArchBoardIpccChan1Txbuf = this.Config<int>("ARCH_BOARD_IPCC_CHAN1_TXBUF")
                        .Prompt("Channel 1 TX buffer size")
                        .Default(256);
                }

                ArchBoardIpccChan2 = this.Config<bool>("ARCH_BOARD_IPCC_CHAN2")
                    .Prompt("Enable channel 2")
                    .Default(false);
                if (Symbols.ArchBoardIpccChan2.Value)
                {
                    Symbols.Stm32IpccChan2.Value = true;
                }

                if (ArchBoardIpccChan2.Value)
                {
                    if (Symbols.IpccBuffered.Value)
                    {
                        ArchBoardIpccChan2Rxbuf = this.Config<int>("ARCH_BOARD_IPCC_CHAN2_RXBUF")
                            .Prompt("Channel 2 RX buffer size")
                            .Default(256);
                    }

                    if (Symbols.IpccBuffered.Value)
                    {
                        ArchBoardIpccChan2Txbuf = this.Config<int>("ARCH_BOARD_IPCC_CHAN2_TXBUF")
                            .Prompt("Channel 2 TX buffer size")
                            .Default(256);
                    }

                    ArchBoardIpccChan3 = this.Config<bool>("ARCH_BOARD_IPCC_CHAN3")
                        .Prompt("Enable channel 3")
                        .Default(false);
                    if (Symbols.ArchBoardIpccChan3.Value)
                    {
                        Symbols.Stm32IpccChan3.Value = true;
                    }

                    if (ArchBoardIpccChan3.Value)
                    {
                        if (Symbols.IpccBuffered.Value)
                        {
                            ArchBoardIpccChan3Rxbuf = this.Config<int>("ARCH_BOARD_IPCC_CHAN3_RXBUF")
                                .Prompt("Channel 3 RX buffer size")
                                .Default(256);
                        }

                        if (Symbols.IpccBuffered.Value)
                        {
                            ArchBoardIpccChan3Txbuf = this.Config<int>("ARCH_BOARD_IPCC_CHAN3_TXBUF")
                                .Prompt("Channel 3 TX buffer size")
                                .Default(256);
                        }

                        ArchBoardIpccChan4 = this.Config<bool>("ARCH_BOARD_IPCC_CHAN4")
                            .Prompt("Enable channel 4")
                            .Default(false);
                        if (Symbols.ArchBoardIpccChan4.Value)
                        {
                            Symbols.Stm32IpccChan4.Value = true;
                        }

                        if (ArchBoardIpccChan4.Value)
                        {
                            if (Symbols.IpccBuffered.Value)
                            {
                                ArchBoardIpccChan4Rxbuf = this.Config<int>("ARCH_BOARD_IPCC_CHAN4_RXBUF")
                                    .Prompt("Channel 4 RX buffer size")
                                    .Default(256);
                            }

                            if (Symbols.IpccBuffered.Value)
                            {
                                ArchBoardIpccChan4Txbuf = this.Config<int>("ARCH_BOARD_IPCC_CHAN4_TXBUF")
                                    .Prompt("Channel 4 TX buffer size")
                                    .Default(256);
                            }

                            ArchBoardIpccChan5 = this.Config<bool>("ARCH_BOARD_IPCC_CHAN5")
                                .Prompt("Enable channel 5")
                                .Default(false);
                            if (Symbols.ArchBoardIpccChan5.Value)
                            {
                                Symbols.Stm32IpccChan5.Value = true;
                            }

                            if (ArchBoardIpccChan5.Value)
                            {
                                if (Symbols.IpccBuffered.Value)
                                {
                                    ArchBoardIpccChan5Rxbuf = this.Config<int>("ARCH_BOARD_IPCC_CHAN5_RXBUF")
                                        .Prompt("Channel 5 RX buffer size")
                                        .Default(256);
                                }

                                if (Symbols.IpccBuffered.Value)
                                {
                                    ArchBoardIpccChan5Txbuf = this.Config<int>("ARCH_BOARD_IPCC_CHAN5_TXBUF")
                                        .Prompt("Channel 5 TX buffer size")
                                        .Default(256);
                                }

                                ArchBoardIpccChan6 = this.Config<bool>("ARCH_BOARD_IPCC_CHAN6")
                                    .Prompt("Enable channel 6")
                                    .Default(false);
                                if (Symbols.ArchBoardIpccChan6.Value)
                                {
                                    Symbols.Stm32IpccChan6.Value = true;
                                }

                                if (ArchBoardIpccChan6.Value)
                                {
                                    if (Symbols.IpccBuffered.Value)
                                    {
                                        ArchBoardIpccChan2Rxbuf2 = this.Config<int>("ARCH_BOARD_IPCC_CHAN2_RXBUF")
                                            .Prompt("Channel 6 RX buffer size")
                                            .Default(256);
                                    }

                                    if (Symbols.IpccBuffered.Value)
                                    {
                                        ArchBoardIpccChan6Txbuf = this.Config<int>("ARCH_BOARD_IPCC_CHAN6_TXBUF")
                                            .Prompt("Channel 6 TX buffer size")
                                            .Default(256);
                                    }
                                }
                            }
                        }
                    }
                }
            }

            if (!Symbols.DisableMountpoint.Value)
            {
                ArchBoardFlashMount = this.Config<bool>("ARCH_BOARD_FLASH_MOUNT", isMenu: true)
                    .Prompt("Enable FLASH partitioning and mounting")
                    .Default(false)
                    .Help("When enabled, you will be able to configure partition table\nfor onboard FLASH memory to create and mount flash filesystems.\nAll partition sizes are specified in PAGE_SIZE size. On\nSTM32WL5 page size is always 2048.\n\nOn STM32WL55JC there are 128 pages of flash memory. Size of\nall configured partitions shall not exceed 128. In fact, it\nshould be equal to 128 or else you will simply have unused\nspace on flash. Even if you want some raw flash access you\nshould specify this partition in table and select fs_raw.\n\nBy default there are only 4 partitions defined, if you need\nmore, you can define more in CSConfig.cs and stm32_flash.c.");
                if (Symbols.ArchBoardFlashMount.Value)
                {
                    Symbols.Mtd.Value = true;
                    Symbols.MtdProgmem.Value = true;
                    Symbols.MtdPartition.Value = true;
                    Symbols.MtdPartitionNames.Value = true;
                    Symbols.FsProcfs.Value = true;
                }
            }

            if (Symbols.DisableMountpoint.Value)
            {
                this.Comment("FLASH partitioning and mounting requires !DISABLE_MOUNTPOINT");
            }

            if (ArchBoardFlashMount.Value)
            {
                ArchBoardFlashBlProgSize = this.Config<int>("ARCH_BOARD_FLASH_BL_PROG_SIZE")
                    .Prompt("Size reserved for bootloader program code")
                    .Default(0)
                    .Help("How much memory to reserve for bootloader program code.\nIf you are using bootloader in your application, specify\nmax size of bootloader partition. This memory will be\nreserved at the beginning of flash, and CPU1 progmem will\nbe right after bootloader.\n\nIf you don't use bootloader and just want to run program\ndirectly after reset, set this to 0.");

                ArchBoardFlashCpu1ProgSize = this.Config<int>("ARCH_BOARD_FLASH_CPU1_PROG_SIZE")
                    .Prompt("Size reserved for CPU1 program code")
                    .Default(127)
                    .Help("How much memory to reserve for CPU1 program code. This should\nspecified as other partitions will be created at offset to\nthis partition.");

                ArchBoardFlashCpu2ProgSize = this.Config<int>("ARCH_BOARD_FLASH_CPU2_PROG_SIZE")
                    .Prompt("Size reserved for CPU2 program code")
                    .Default(0)
                    .Help("How much memory to reserve for CPU2 program code. If you use\ndual CPU you should specify how much memory you want to\nreserve for code for second CPU. User partition will be\ncreated at this offset. If you don't use CPU2, set this to 0.");

                ArchBoardFlashPart1Size = this.Config<int>("ARCH_BOARD_FLASH_PART1_SIZE")
                    .Prompt("Size of user partition 1")
                    .Default(1)
                    .Help("Size of partition specified in PAGE_SIZE. Page size on\nstm32wl5xxx is always 2048.");

                ArchBoardFlashPart1Name = this.Config<string>("ARCH_BOARD_FLASH_PART1_NAME")
                    .Prompt("Name of user partition 1")
                    .Default("part1")
                    .Help("MTD partition name, this can be later read by MTD API,\nor it can also be read from /proc/partitions to easily\nidentify partitions.");

                ArchBoardFlashPart1Mnt = this.Config<string>("ARCH_BOARD_FLASH_PART1_MNT")
                    .Prompt("Mount point for user partition 1")
                    .Default("/mnt/part1")
                    .Help("Directory where filesystem should be mounted.\n\nNote: not all filesystems can be mounted. rawfs and\nmtdconfig for example cannot be mounted. In that case\nthis config will be ignored.");

                ArchBoardFlashPart1Fs = this.Config<string>("ARCH_BOARD_FLASH_PART1_FS")
                    .Default("rawfs", when: static () => Symbols.ArchBoardFlashPart1FsRawfs.Value)
                    .Default("nxffs", when: static () => Symbols.ArchBoardFlashPart1FsNxffs.Value)
                    .Default("smartfs", when: static () => Symbols.ArchBoardFlashPart1FsSmartfs.Value)
                    .Default("mtdconfig", when: static () => Symbols.ArchBoardFlashPart1FsMtdconfig.Value);

                SelectedFilesystemOfUserPartition1 = this.Choice<FilesystemOfUserPartition1>(choice =>
                {
                    choice.Prompt("Filesystem of user partition 1");
                    choice.Default(FilesystemOfUserPartition1.Rawfs);

                    choice.Option(FilesystemOfUserPartition1.Rawfs, "ARCH_BOARD_FLASH_PART1_FS_RAWFS", "rawfs")
                        .Help("Raw block device /dev/mtdblockN will be available to use\nwith standard open(2)/fopen(3) functions.");

                    choice.Option(FilesystemOfUserPartition1.Nxffs, "ARCH_BOARD_FLASH_PART1_FS_NXFFS", "nxffs")
                        .Help("Partition will be used as nxffs. Only one nxffs partition\ncan be enabled at one given time!");
                    if (choice.Is(FilesystemOfUserPartition1.Nxffs))
                    {
                        Symbols.FsNxffs.Value = true;
                    }

                    choice.Option(FilesystemOfUserPartition1.Smartfs, "ARCH_BOARD_FLASH_PART1_FS_SMARTFS", "smartfs")
                        .Help("Partition will be used as smartfs. After first flash, you\nwill have to format partition with \"mksmartfs /dev/smartN\"\ncommand. This has to be done only once unless you change\npartition table that would affect offsets and/or sizes.\nProgrammers (like openocd) should not touch this memory\nwhen flashing new software, unless you exceeded reserved\nmemory for program code.\n\nSmartfs uses quite substantial amount of FLASH data to\nget to workable state and mount. Looks like 8 page sizes\nis absolute minimum (so a 16KiB!).");
                    if (choice.Is(FilesystemOfUserPartition1.Smartfs))
                    {
                        Symbols.FsSmartfs.Value = true;
                        Symbols.MtdSmart.Value = true;
                    }

                    if (!Symbols.MtdConfigNone.Value)
                    {
                        choice.Option(FilesystemOfUserPartition1.Mtdconfig, "ARCH_BOARD_FLASH_PART1_FS_MTDCONFIG", "mtdconfig")
                            .Help("Purpose build filesystem to hold application's configuration.\nIt's not a filesystem per se, as it cannot be mounted and\nsetting and retrieving configuration is done via ioctl(2)\ncalls.");
                    }
                });

                ArchBoardFlashPart2Size = this.Config<int>("ARCH_BOARD_FLASH_PART2_SIZE")
                    .Prompt("Size of user partition 2")
                    .Default(0);

                if (Symbols.ArchBoardFlashPart2Size.Raw > RuleValue.From("0"))
                {
                    ArchBoardFlashPart2Name = this.Config<string>("ARCH_BOARD_FLASH_PART2_NAME")
                        .Prompt("Name of user partition 2")
                        .Default("part2");

                    ArchBoardFlashPart2Mnt = this.Config<string>("ARCH_BOARD_FLASH_PART2_MNT")
                        .Prompt("Mount point for user partition 2")
                        .Default("/mnt/part2");

                    ArchBoardFlashPart2Fs = this.Config<string>("ARCH_BOARD_FLASH_PART2_FS")
                        .Default("rawfs", when: static () => Symbols.ArchBoardFlashPart2FsRawfs.Value)
                        .Default("nxffs", when: static () => Symbols.ArchBoardFlashPart2FsNxffs.Value)
                        .Default("smartfs", when: static () => Symbols.ArchBoardFlashPart2FsSmartfs.Value)
                        .Default("mtdconfig", when: static () => Symbols.ArchBoardFlashPart2FsMtdconfig.Value);

                    SelectedFilesystemOfUserPartition2 = this.Choice<FilesystemOfUserPartition2>(choice =>
                    {
                        choice.Prompt("Filesystem of user partition 2");
                        choice.Default(FilesystemOfUserPartition2.Rawfs);

                        choice.Option(FilesystemOfUserPartition2.Rawfs, "ARCH_BOARD_FLASH_PART2_FS_RAWFS", "rawfs");

                        choice.Option(FilesystemOfUserPartition2.Nxffs, "ARCH_BOARD_FLASH_PART2_FS_NXFFS", "nxffs");
                        if (choice.Is(FilesystemOfUserPartition2.Nxffs))
                        {
                            Symbols.FsNxffs.Value = true;
                        }

                        choice.Option(FilesystemOfUserPartition2.Smartfs, "ARCH_BOARD_FLASH_PART2_FS_SMARTFS", "smartfs");
                        if (choice.Is(FilesystemOfUserPartition2.Smartfs))
                        {
                            Symbols.FsSmartfs.Value = true;
                            Symbols.MtdSmart.Value = true;
                        }

                        if (!Symbols.MtdConfigNone.Value)
                        {
                            choice.Option(FilesystemOfUserPartition2.Mtdconfig, "ARCH_BOARD_FLASH_PART2_FS_MTDCONFIG", "mtdconfig");
                        }
                    });

                    ArchBoardFlashPart3Size = this.Config<int>("ARCH_BOARD_FLASH_PART3_SIZE")
                        .Prompt("Size of user partition 3")
                        .Default(0);

                    if (Symbols.ArchBoardFlashPart3Size.Raw > RuleValue.From("0"))
                    {
                        ArchBoardFlashPart3Name = this.Config<string>("ARCH_BOARD_FLASH_PART3_NAME")
                            .Prompt("Name of user partition 3")
                            .Default("part3");

                        ArchBoardFlashPart3Mnt = this.Config<string>("ARCH_BOARD_FLASH_PART3_MNT")
                            .Prompt("Mount point for user partition 3")
                            .Default("/mnt/part3");

                        ArchBoardFlashPart3Fs = this.Config<string>("ARCH_BOARD_FLASH_PART3_FS")
                            .Default("rawfs", when: static () => Symbols.ArchBoardFlashPart3FsRawfs.Value)
                            .Default("nxffs", when: static () => Symbols.ArchBoardFlashPart3FsNxffs.Value)
                            .Default("smartfs", when: static () => Symbols.ArchBoardFlashPart3FsSmartfs.Value)
                            .Default("mtdconfig", when: static () => Symbols.ArchBoardFlashPart3FsMtdconfig.Value);

                        SelectedFilesystemOfUserPartition3 = this.Choice<FilesystemOfUserPartition3>(choice =>
                        {
                            choice.Prompt("Filesystem of user partition 3");
                            choice.Default(FilesystemOfUserPartition3.Rawfs);

                            choice.Option(FilesystemOfUserPartition3.Rawfs, "ARCH_BOARD_FLASH_PART3_FS_RAWFS", "rawfs");

                            choice.Option(FilesystemOfUserPartition3.Nxffs, "ARCH_BOARD_FLASH_PART3_FS_NXFFS", "nxffs");
                            if (choice.Is(FilesystemOfUserPartition3.Nxffs))
                            {
                                Symbols.FsNxffs.Value = true;
                            }

                            choice.Option(FilesystemOfUserPartition3.Smartfs, "ARCH_BOARD_FLASH_PART3_FS_SMARTFS", "smartfs");
                            if (choice.Is(FilesystemOfUserPartition3.Smartfs))
                            {
                                Symbols.FsSmartfs.Value = true;
                                Symbols.MtdSmart.Value = true;
                            }

                            if (!Symbols.MtdConfigNone.Value)
                            {
                                choice.Option(FilesystemOfUserPartition3.Mtdconfig, "ARCH_BOARD_FLASH_PART3_FS_MTDCONFIG", "mtdconfig");
                            }
                        });

                        ArchBoardFlashPart4Size = this.Config<int>("ARCH_BOARD_FLASH_PART4_SIZE")
                            .Prompt("Size of user partition 4")
                            .Default(0);

                        if (Symbols.ArchBoardFlashPart4Size.Raw > RuleValue.From("0"))
                        {
                            ArchBoardFlashPart4Name = this.Config<string>("ARCH_BOARD_FLASH_PART4_NAME")
                                .Prompt("Name of user partition 4")
                                .Default("part4");

                            ArchBoardFlashPart4Mnt = this.Config<string>("ARCH_BOARD_FLASH_PART4_MNT")
                                .Prompt("Mount point for user partition 4")
                                .Default("/mnt/part4");

                            ArchBoardFlashPart4Fs = this.Config<string>("ARCH_BOARD_FLASH_PART4_FS")
                                .Default("rawfs", when: static () => Symbols.ArchBoardFlashPart4FsRawfs.Value)
                                .Default("nxffs", when: static () => Symbols.ArchBoardFlashPart4FsNxffs.Value)
                                .Default("smartfs", when: static () => Symbols.ArchBoardFlashPart4FsSmartfs.Value)
                                .Default("mtdconfig", when: static () => Symbols.ArchBoardFlashPart4FsMtdconfig.Value);

                            SelectedFilesystemOfUserPartition4 = this.Choice<FilesystemOfUserPartition4>(choice =>
                            {
                                choice.Prompt("Filesystem of user partition 4");
                                choice.Default(FilesystemOfUserPartition4.Rawfs);

                                choice.Option(FilesystemOfUserPartition4.Rawfs, "ARCH_BOARD_FLASH_PART4_FS_RAWFS", "rawfs");

                                choice.Option(FilesystemOfUserPartition4.Nxffs, "ARCH_BOARD_FLASH_PART4_FS_NXFFS", "nxffs");
                                if (choice.Is(FilesystemOfUserPartition4.Nxffs))
                                {
                                    Symbols.FsNxffs.Value = true;
                                }

                                choice.Option(FilesystemOfUserPartition4.Smartfs, "ARCH_BOARD_FLASH_PART4_FS_SMARTFS", "smartfs");
                                if (choice.Is(FilesystemOfUserPartition4.Smartfs))
                                {
                                    Symbols.FsSmartfs.Value = true;
                                    Symbols.MtdSmart.Value = true;
                                }

                                if (!Symbols.MtdConfigNone.Value)
                                {
                                    choice.Option(FilesystemOfUserPartition4.Mtdconfig, "ARCH_BOARD_FLASH_PART4_FS_MTDCONFIG", "mtdconfig");
                                }
                            });
                        }
                    }
                }
            }

            if (Symbols.LcdSsd1680.Value && Symbols.ArchBoardNucleoWl55jc.Value)
            {
                EInkSsd1680PinsConfig = this.Add(new NucleoWl55jcEInkSsd1680PinsConfigMenu());
            }
        }
    }
}

internal sealed class NucleoWl55jcEInkSsd1680PinsConfigMenu : Menu
{
    public enum PortThatHandlesChipSelectLineOutput { Disabled, Porta, Portb, Portc, Portd }
    public enum PortThatHandlesDataCommandLine { Disabled, Porta, Portb, Portc, Portd }
    public enum PortThatHandlesResetLineOutput { Disabled, Porta, Portb, Portc, Portd }
    public enum PortThatHandlesBusyLineInput { Disabled, Porta, Portb, Portc, Portd }
    public enum PortThatHandlesPowerLine { Disabled, Porta, Portb, Portc, Portd }
    public Choice<PortThatHandlesChipSelectLineOutput> SelectedPortThatHandlesChipSelectLineOutput { get; private set; } = null!;
    public Config<int> Ssd1680GpioPinCs { get; private set; } = null!;
    public Choice<PortThatHandlesDataCommandLine> SelectedPortThatHandlesDataCommandLine { get; private set; } = null!;
    public Config<int> Ssd1680GpioPinDtaCmd { get; private set; } = null!;
    public Choice<PortThatHandlesResetLineOutput> SelectedPortThatHandlesResetLineOutput { get; private set; } = null!;
    public Config<int> Ssd1680GpioPinRst { get; private set; } = null!;
    public Choice<PortThatHandlesBusyLineInput> SelectedPortThatHandlesBusyLineInput { get; private set; } = null!;
    public Config<int> Ssd1680GpioPinBusy { get; private set; } = null!;
    public Choice<PortThatHandlesPowerLine> SelectedPortThatHandlesPowerLine { get; private set; } = null!;
    public Config<int> Ssd1680GpioPinPwr { get; private set; } = null!;
    public Config<int> Ssd1680SpiBus { get; private set; } = null!;

    internal NucleoWl55jcEInkSsd1680PinsConfigMenu() : base("E-ink SSD1680 pins config")
    {
        SelectedPortThatHandlesChipSelectLineOutput = this.Choice<PortThatHandlesChipSelectLineOutput>(choice =>
        {
            choice.Prompt("Port that handles Chip Select line (output)");
            choice.Default(PortThatHandlesChipSelectLineOutput.Porta, when: static () => Symbols.ArchBoardNucleoWl55jc.Value);

            choice.Option(PortThatHandlesChipSelectLineOutput.Disabled, "SSD1680_GPIO_CS_DISABLED", "Not available");

            choice.Option(PortThatHandlesChipSelectLineOutput.Porta, "SSD1680_GPIO_CS_PORTA", "Port A");

            choice.Option(PortThatHandlesChipSelectLineOutput.Portb, "SSD1680_GPIO_CS_PORTB", "Port B");

            choice.Option(PortThatHandlesChipSelectLineOutput.Portc, "SSD1680_GPIO_CS_PORTC", "Port C");

            choice.Option(PortThatHandlesChipSelectLineOutput.Portd, "SSD1680_GPIO_CS_PORTD", "Port D");
        });

        if (SelectedPortThatHandlesChipSelectLineOutput.Is(PortThatHandlesChipSelectLineOutput.Porta) || SelectedPortThatHandlesChipSelectLineOutput.Is(PortThatHandlesChipSelectLineOutput.Portb) || SelectedPortThatHandlesChipSelectLineOutput.Is(PortThatHandlesChipSelectLineOutput.Portc) || SelectedPortThatHandlesChipSelectLineOutput.Is(PortThatHandlesChipSelectLineOutput.Portd))
        {
            Ssd1680GpioPinCs = this.Config<int>("SSD1680_GPIO_PIN_CS")
                .Prompt("Pin that select the chip on SPI bus (output)")
                .Default(static () => RuleValue.From("4"), when: static () => Symbols.ArchBoardNucleoWl55jc.Value)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("15"));
        }

        SelectedPortThatHandlesDataCommandLine = this.Choice<PortThatHandlesDataCommandLine>(choice =>
        {
            choice.Prompt("Port that handles Data/!Command line");
            choice.Default(PortThatHandlesDataCommandLine.Porta, when: static () => Symbols.ArchBoardNucleoWl55jc.Value);

            choice.Option(PortThatHandlesDataCommandLine.Disabled, "SSD1680_GPIO_DTA_CMD_DISABLED", "Not available");

            choice.Option(PortThatHandlesDataCommandLine.Porta, "SSD1680_GPIO_DTA_CMD_PORTA", "Port A");

            choice.Option(PortThatHandlesDataCommandLine.Portb, "SSD1680_GPIO_DTA_CMD_PORTB", "Port B");

            choice.Option(PortThatHandlesDataCommandLine.Portc, "SSD1680_GPIO_DTA_CMD_PORTC", "Port C");

            choice.Option(PortThatHandlesDataCommandLine.Portd, "SSD1680_GPIO_DTA_CMD_PORTD", "Port D");
        });

        if (SelectedPortThatHandlesDataCommandLine.Is(PortThatHandlesDataCommandLine.Porta) || SelectedPortThatHandlesDataCommandLine.Is(PortThatHandlesDataCommandLine.Portb) || SelectedPortThatHandlesDataCommandLine.Is(PortThatHandlesDataCommandLine.Portc) || SelectedPortThatHandlesDataCommandLine.Is(PortThatHandlesDataCommandLine.Portd))
        {
            Ssd1680GpioPinDtaCmd = this.Config<int>("SSD1680_GPIO_PIN_DTA_CMD")
                .Prompt("Pin that switch between command and data on 4-wire SPI bus")
                .Default(static () => RuleValue.From("9"), when: static () => Symbols.ArchBoardNucleoWl55jc.Value)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("15"));
        }

        SelectedPortThatHandlesResetLineOutput = this.Choice<PortThatHandlesResetLineOutput>(choice =>
        {
            choice.Prompt("Port that handles reset line (output)");
            choice.Default(PortThatHandlesResetLineOutput.Portc, when: static () => Symbols.ArchBoardNucleoWl55jc.Value);

            choice.Option(PortThatHandlesResetLineOutput.Disabled, "SSD1680_GPIO_RST_DISABLED", "Not available");

            choice.Option(PortThatHandlesResetLineOutput.Porta, "SSD1680_GPIO_RST_PORTA", "Port A");

            choice.Option(PortThatHandlesResetLineOutput.Portb, "SSD1680_GPIO_RST_PORTB", "Port B");

            choice.Option(PortThatHandlesResetLineOutput.Portc, "SSD1680_GPIO_RST_PORTC", "Port C");

            choice.Option(PortThatHandlesResetLineOutput.Portd, "SSD1680_GPIO_RST_PORTD", "Port D");
        });

        if (SelectedPortThatHandlesResetLineOutput.Is(PortThatHandlesResetLineOutput.Porta) || SelectedPortThatHandlesResetLineOutput.Is(PortThatHandlesResetLineOutput.Portb) || SelectedPortThatHandlesResetLineOutput.Is(PortThatHandlesResetLineOutput.Portc) || SelectedPortThatHandlesResetLineOutput.Is(PortThatHandlesResetLineOutput.Portd))
        {
            Ssd1680GpioPinRst = this.Config<int>("SSD1680_GPIO_PIN_RST")
                .Prompt("Pin that handles the reset line (output)")
                .Default(static () => RuleValue.From("2"), when: static () => Symbols.ArchBoardNucleoWl55jc.Value)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("15"));
        }

        SelectedPortThatHandlesBusyLineInput = this.Choice<PortThatHandlesBusyLineInput>(choice =>
        {
            choice.Prompt("Port that handles busy line (input)");
            choice.Default(PortThatHandlesBusyLineInput.Portc, when: static () => Symbols.ArchBoardNucleoWl55jc.Value);

            choice.Option(PortThatHandlesBusyLineInput.Disabled, "SSD1680_GPIO_BUSY_DISABLED", "Not available");

            choice.Option(PortThatHandlesBusyLineInput.Porta, "SSD1680_GPIO_BUSY_PORTA", "Port A");

            choice.Option(PortThatHandlesBusyLineInput.Portb, "SSD1680_GPIO_BUSY_PORTB", "Port B");

            choice.Option(PortThatHandlesBusyLineInput.Portc, "SSD1680_GPIO_BUSY_PORTC", "Port C");

            choice.Option(PortThatHandlesBusyLineInput.Portd, "SSD1680_GPIO_BUSY_PORTD", "Port D");
        });

        if (SelectedPortThatHandlesBusyLineInput.Is(PortThatHandlesBusyLineInput.Porta) || SelectedPortThatHandlesBusyLineInput.Is(PortThatHandlesBusyLineInput.Portb) || SelectedPortThatHandlesBusyLineInput.Is(PortThatHandlesBusyLineInput.Portc) || SelectedPortThatHandlesBusyLineInput.Is(PortThatHandlesBusyLineInput.Portd))
        {
            Ssd1680GpioPinBusy = this.Config<int>("SSD1680_GPIO_PIN_BUSY")
                .Prompt("Pin that handles the busy line (input)")
                .Default(static () => RuleValue.From("1"), when: static () => Symbols.ArchBoardNucleoWl55jc.Value)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("15"));
        }

        SelectedPortThatHandlesPowerLine = this.Choice<PortThatHandlesPowerLine>(choice =>
        {
            choice.Prompt("Port that handles power line");
            choice.Default(PortThatHandlesPowerLine.Disabled, when: static () => Symbols.ArchBoardNucleoWl55jc.Value);

            choice.Option(PortThatHandlesPowerLine.Disabled, "SSD1680_GPIO_PWR_DISABLED", "Not available");

            choice.Option(PortThatHandlesPowerLine.Porta, "SSD1680_GPIO_PWR_PORTA", "Port A");

            choice.Option(PortThatHandlesPowerLine.Portb, "SSD1680_GPIO_PWR_PORTB", "Port B");

            choice.Option(PortThatHandlesPowerLine.Portc, "SSD1680_GPIO_PWR_PORTC", "Port C");

            choice.Option(PortThatHandlesPowerLine.Portd, "SSD1680_GPIO_PWR_PORTD", "Port D");
        });

        if (SelectedPortThatHandlesPowerLine.Is(PortThatHandlesPowerLine.Porta) || SelectedPortThatHandlesPowerLine.Is(PortThatHandlesPowerLine.Portb) || SelectedPortThatHandlesPowerLine.Is(PortThatHandlesPowerLine.Portc) || SelectedPortThatHandlesPowerLine.Is(PortThatHandlesPowerLine.Portd))
        {
            Ssd1680GpioPinPwr = this.Config<int>("SSD1680_GPIO_PIN_PWR")
                .Prompt("Pin that handles the pwr on/off line (output)")
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("31"));
        }

        Ssd1680SpiBus = this.Config<int>("SSD1680_SPI_BUS")
            .Prompt("Spi bus no")
            .Range(static () => RuleValue.From("1"), static () => RuleValue.From("2"))
            .Default(static () => RuleValue.From("1"));
    }
}
