using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Arch.RiscV.Src.Mpfs;

internal sealed class MpfsMenu : Menu
{
    public enum MpfsChipSelection { Fcvg484, Fcg484, Fcsg325, Fcsg536 }
    public enum ChooseDdrType { Ddr3, Ddr3l, Ddr4, Lpddr3, Lpddr4 }
    public enum MpfsEmmcsdMux { Sdcard, Emmc }
    public Choice<MpfsChipSelection> SelectedMpfsChipSelection { get; private set; } = null!;
    public Config<bool> MpfsEnableDpfpu { get; private set; } = null!;
    public Config<bool> MpfsBootloader { get; private set; } = null!;
    public Config<bool> MpfsClkinit { get; private set; } = null!;
    public Config<bool> MpfsL2Clear { get; private set; } = null!;
    public Config<bool> MpfsBoardPmp { get; private set; } = null!;
    public Config<bool> MpfsOpensbi { get; private set; } = null!;
    public Config<bool> MpfsHart0Sbi { get; private set; } = null!;
    public Config<bool> MpfsHart1Sbi { get; private set; } = null!;
    public Config<bool> MpfsHart2Sbi { get; private set; } = null!;
    public Config<bool> MpfsHart3Sbi { get; private set; } = null!;
    public Config<bool> MpfsHart4Sbi { get; private set; } = null!;
    public Config<Hex> MpfsHart0Entrypoint { get; private set; } = null!;
    public Config<Hex> MpfsHart1Entrypoint { get; private set; } = null!;
    public Config<Hex> MpfsHart2Entrypoint { get; private set; } = null!;
    public Config<Hex> MpfsHart3Entrypoint { get; private set; } = null!;
    public Config<Hex> MpfsHart4Entrypoint { get; private set; } = null!;
    public Config<int> MpfsBootHart { get; private set; } = null!;
    public Config<bool> MpfsDdrInit { get; private set; } = null!;
    public Choice<ChooseDdrType> SelectedChooseDdrType { get; private set; } = null!;
    public Config<int> MpfsDdrType { get; private set; } = null!;
    public Config<bool> MpfsDdrManualBclsclkTraining { get; private set; } = null!;
    public Config<bool> MpfsDdrManualAddcmdTraining { get; private set; } = null!;
    public Config<bool> MpfsE51EnableCache { get; private set; } = null!;
    public Config<bool> MpfsEnableCache { get; private set; } = null!;
    public Config<bool> MpfsEmmcsdMuxGpio { get; private set; } = null!;
    public Choice<MpfsEmmcsdMux> SelectedMpfsEmmcsdMux { get; private set; } = null!;
    public Config<bool> MpfsEmmcsdCd { get; private set; } = null!;
    public Config<bool> MpfsRomfsMount { get; private set; } = null!;
    public MpfsPeripheralSupportMenu PeripheralSupport { get; private set; } = null!;
    public Config<bool> MpfsDma { get; private set; } = null!;
    public MpfsEthernetMacConfigurationMenu EthernetMacConfiguration { get; private set; } = null!;
    public Config<bool> MpfsMpucfg { get; private set; } = null!;
    public Config<bool> MpfsRcc { get; private set; } = null!;
    public Config<bool> MpfsHaveCorermii { get; private set; } = null!;
    public Config<int> MpfsCorermiiAddress { get; private set; } = null!;

    internal MpfsMenu()
    {
        this.Comment("Polarfire Configuration Options");

        if (Symbols.ArchChipMpfs.Value)
        {
            SelectedMpfsChipSelection = this.Choice<MpfsChipSelection>(choice =>
            {
                choice.Prompt("MPFS Chip Selection");
                choice.Default(MpfsChipSelection.Fcvg484);

                choice.Option(MpfsChipSelection.Fcvg484, "ARCH_CHIP_MPFS250T_FCVG484", "MPFS250T_FCVG484")
                    .Help("MPFS250T 484, 19x19x0.8 mm package");

                choice.Option(MpfsChipSelection.Fcg484, "ARCH_CHIP_MPFS250T_FCG484", "MPFS250T_FCG484")
                    .Help("MPFS250T 484, 23x23x1 mm package");

                choice.Option(MpfsChipSelection.Fcsg325, "ARCH_CHIP_MPFS250T_FCSG325", "MPFS250T_FCSG325")
                    .Help("MPFS250T 325, 11x11 / 11x14.5, 0.5 mm package");

                choice.Option(MpfsChipSelection.Fcsg536, "ARCH_CHIP_MPFS250T_FCSG536", "MPFS250T_FCSG536")
                    .Help("MPFS250T 536, 16x16x0.5 mm package");
            });
        }

        MpfsEnableDpfpu = this.Config<bool>("MPFS_ENABLE_DPFPU")
            .Prompt("MPFS DP_FPU Support")
            .Default(false)
            .Help("Enable the RISC-V Double-Precision Floating Point Unit (DP-FPU).");
        if (Symbols.MpfsEnableDpfpu.Value)
        {
            Symbols.ArchHaveFpu.Value = true;
            Symbols.ArchHaveDpfpu.Value = true;
        }

        MpfsBootloader = this.Config<bool>("MPFS_BOOTLOADER")
            .Prompt("Initialize HW")
            .Default(false)
            .Help("This NuttX image is used as a bootloader, which will boot only on one hart, putting the others in WFI");

        if (MpfsBootloader.Value)
        {
            MpfsClkinit = this.Config<bool>("MPFS_CLKINIT")
                .Prompt("Initialize system clocks")
                .Default(true)
                .Help("This initializes the system clocks at mpfs_start.c file. The option may be also turned off\nif some other entity has already set them up.");
        }

        if (MpfsBootloader.Value)
        {
            MpfsL2Clear = this.Config<bool>("MPFS_L2_CLEAR")
                .Prompt("Clear the L2 cache at boot")
                .Default(true)
                .Help("L2 should be zero-initialized on the first boot so that the ECC will be happy.");
        }

        if (Symbols.ArchUseMpu.Value && MpfsBootloader.Value)
        {
            MpfsBoardPmp = this.Config<bool>("MPFS_BOARD_PMP")
                .Prompt("Enable board specific PMP configuration")
                .Default(false)
                .Help("If true, the board must provide \"mpfs_board_pmp_setup\" for PMP\nconfiguration and \"mpfs_board_pmp_error\" for PMP error handling.\nIf false, set ALL memory accessible for every\nconfigured HART. Only the bootloader should do this.");
        }

        if (MpfsBootloader.Value && Symbols.Opensbi.Value)
        {
            MpfsOpensbi = this.Config<bool>("MPFS_OPENSBI")
                .Prompt("Use OpenSBI")
                .Default(false)
                .Help("This uses a ld-envm-opensbi.script linker script and the mpfs_opensbi.c code to use external OpenSBI.");
        }

        if (MpfsOpensbi.Value)
        {
            MpfsHart0Sbi = this.Config<bool>("MPFS_HART0_SBI")
                .Prompt("HART0 boots via SBI")
                .Default(false);
        }

        if (MpfsOpensbi.Value)
        {
            MpfsHart1Sbi = this.Config<bool>("MPFS_HART1_SBI")
                .Prompt("HART1 boots via SBI")
                .Default(false);
        }

        if (MpfsOpensbi.Value)
        {
            MpfsHart2Sbi = this.Config<bool>("MPFS_HART2_SBI")
                .Prompt("HART2 boots via SBI")
                .Default(false);
        }

        if (MpfsOpensbi.Value)
        {
            MpfsHart3Sbi = this.Config<bool>("MPFS_HART3_SBI")
                .Prompt("HART3 boots via SBI")
                .Default(false);
        }

        if (MpfsOpensbi.Value)
        {
            MpfsHart4Sbi = this.Config<bool>("MPFS_HART4_SBI")
                .Prompt("HART4 boots via SBI")
                .Default(false);
        }

        if (MpfsBootloader.Value)
        {
            MpfsHart0Entrypoint = this.Config<Hex>("MPFS_HART0_ENTRYPOINT")
                .Prompt("Application entry point for HART0")
                .Default(static () => RuleValue.From("0xffffffffffffffff"))
                .Help("The default address of the entry point for HART0");
        }

        if (MpfsBootloader.Value)
        {
            MpfsHart1Entrypoint = this.Config<Hex>("MPFS_HART1_ENTRYPOINT")
                .Prompt("Application entry point for HART1")
                .Default(static () => RuleValue.From("0xffffffffffffffff"))
                .Help("The default address of the entry point for HART1");
        }

        if (MpfsBootloader.Value)
        {
            MpfsHart2Entrypoint = this.Config<Hex>("MPFS_HART2_ENTRYPOINT")
                .Prompt("Application entry point for HART2")
                .Default(static () => RuleValue.From("0xffffffffffffffff"))
                .Help("The default address of the entry point for HART2");
        }

        if (MpfsBootloader.Value)
        {
            MpfsHart3Entrypoint = this.Config<Hex>("MPFS_HART3_ENTRYPOINT")
                .Prompt("Application entry point for HART3")
                .Default(static () => RuleValue.From("0xffffffffffffffff"))
                .Help("The default address of the entry point for HART3");
        }

        if (MpfsBootloader.Value)
        {
            MpfsHart4Entrypoint = this.Config<Hex>("MPFS_HART4_ENTRYPOINT")
                .Prompt("Application entry point for HART4")
                .Default(static () => RuleValue.From("0xffffffffffffffff"))
                .Help("The default address of the entry point for HART4");
        }

        if (MpfsBootloader.Value)
        {
            MpfsBootHart = this.Config<int>("MPFS_BOOT_HART")
                .Prompt("HART used for booting")
                .Default(0)
                .Help("The HART number which does the HW initialiization and wakes up the other harts (Default 0, E51 core)");
        }

        MpfsDdrInit = this.Config<bool>("MPFS_DDR_INIT")
            .Prompt("Initialize DDR")
            .Default(false)
            .Help("Initializes and performs DDR training on the associated DDR memory.");

        if (MpfsDdrInit.Value)
        {
            SelectedChooseDdrType = this.Choice<ChooseDdrType>(choice =>
            {
                choice.Prompt("Choose DDR type");
                choice.Default(ChooseDdrType.Lpddr4);

                choice.Option(ChooseDdrType.Ddr3, "MPFS_DDR_TYPE_DDR3", "Use DDR3");

                choice.Option(ChooseDdrType.Ddr3l, "MPFS_DDR_TYPE_DDR3L", "Use DDR3L");

                choice.Option(ChooseDdrType.Ddr4, "MPFS_DDR_TYPE_DDR4", "Use DDR4");

                choice.Option(ChooseDdrType.Lpddr3, "MPFS_DDR_TYPE_LPDDR3", "Use LPDDR3");

                choice.Option(ChooseDdrType.Lpddr4, "MPFS_DDR_TYPE_LPDDR4", "Use LPDDR4");
            });
        }

        if (MpfsDdrInit.Value)
        {
            MpfsDdrType = this.Config<int>("MPFS_DDR_TYPE")
                .Default(0, when: () => SelectedChooseDdrType.Is(ChooseDdrType.Ddr3))
                .Default(1, when: () => SelectedChooseDdrType.Is(ChooseDdrType.Ddr3l))
                .Default(2, when: () => SelectedChooseDdrType.Is(ChooseDdrType.Ddr4))
                .Default(3, when: () => SelectedChooseDdrType.Is(ChooseDdrType.Lpddr3))
                .Default(4, when: () => SelectedChooseDdrType.Is(ChooseDdrType.Lpddr4));
        }

        MpfsDdrManualBclsclkTraining = this.Config<bool>("MPFS_DDR_MANUAL_BCLSCLK_TRAINING")
            .Prompt("Use manual bclk/sclk training")
            .Default(false)
            .Help("This adds code for manual bclk/sclk training. To use it also enable bit 0 in LIBERO_SETTING_TRAINING_SKIP_SETTING to skip the automatic one");

        if (Symbols.DdrManualBclsclkTraining.Raw)
        {
            MpfsDdrManualAddcmdTraining = this.Config<bool>("MPFS_DDR_MANUAL_ADDCMD_TRAINING")
                .Prompt("Use manual addcmd training")
                .Default(false)
                .Help("This adds code for manual addcmd training. To use it also enable bit 1 in LIBERO_SETTING_TRAINING_SKIP_SETTING to skip the automatic one");
        }

        MpfsE51EnableCache = this.Config<bool>("MPFS_E51_ENABLE_CACHE")
            .Prompt("Enable L1 cache on E51 core")
            .Default(true)
            .Help("Enables L1 cache for E51 core. Note: if this is disabled, also L2 cache won't work on E51, regardless of cache lane configuration.");

        if (MpfsBootloader.Value)
        {
            MpfsEnableCache = this.Config<bool>("MPFS_ENABLE_CACHE")
                .Prompt("Enable L2 cache")
                .Default(true)
                .Help("Enables L2 cache in L2LIM memory");
        }

        MpfsEmmcsdMuxGpio = this.Config<bool>("MPFS_EMMCSD_MUX_GPIO")
            .Prompt("GPIO driven EMMCSD mux")
            .Default(false)
            .Help("External mux GPIO between e.MMC and SD-card");

        SelectedMpfsEmmcsdMux = this.Choice<MpfsEmmcsdMux>("MPFS_EMMCSD_MUX", choice =>
        {
            choice.Prompt("Configure SD/eMMC mux");

            choice.Option(MpfsEmmcsdMux.Sdcard, "MPFS_EMMCSD_MUX_SDCARD", "SD card");

            choice.Option(MpfsEmmcsdMux.Emmc, "MPFS_EMMCSD_MUX_EMMC", "eMMC");
        });

        MpfsEmmcsdCd = this.Config<bool>("MPFS_EMMCSD_CD")
            .Prompt("Board supports card detect")
            .Default(true)
            .Help("Set to n if SD-card detect line is not connected");

        if (Symbols.FsRomfs.Value)
        {
            MpfsRomfsMount = this.Config<bool>("MPFS_ROMFS_MOUNT")
                .Prompt("Mount the ROMFS file system")
                .Default(false)
                .Help("Mount a ROMFS image to /bin mount point. The image must be placed into\n<arch/board/boot_romfsimg.h>");
        }

        PeripheralSupport = this.Add(new MpfsPeripheralSupportMenu());

        MpfsDma = this.Config<bool>("MPFS_DMA")
            .Prompt("MPFS DMA (PDMA)")
            .Default(false)
            .Help("Enable DMA Support. MPFS DMA is Memory-to-Memory only.");
        if (Symbols.MpfsDma.Value)
        {
            Symbols.ArchDma.Value = true;
        }

        if (Symbols.MpfsEthmac.Value)
        {
            EthernetMacConfiguration = this.Add(new MpfsEthernetMacConfigurationMenu());
        }

        MpfsMpucfg = this.Config<bool>("MPFS_MPUCFG")
            .Prompt("Enable MPUCFG driver")
            .Default(false)
            .Help("Enable driver to set MPUCFG entries.");

        MpfsRcc = this.Config<bool>("MPFS_RCC")
            .Prompt("Enable Reset and Clock Controller (RCC) driver")
            .Default(true)
            .Help("Enable driver for reset / clock controller.");

        MpfsHaveCorermii = this.Config<bool>("MPFS_HAVE_CORERMII")
            .Prompt("CoreRMII FPGA IP block configured")
            .Default(false);

        if (MpfsHaveCorermii.Value)
        {
            MpfsCorermiiAddress = this.Config<int>("MPFS_CORERMII_ADDRESS")
                .Prompt("CoreRMII Phy address")
                .Default(1);
        }
    }
}

internal sealed class MpfsPeripheralSupportMenu : Menu
{
    public Config<bool> MpfsHaveUart0 { get; private set; } = null!;
    public Config<bool> MpfsHaveUart1 { get; private set; } = null!;
    public Config<bool> MpfsHaveUart2 { get; private set; } = null!;
    public Config<bool> MpfsHaveUart3 { get; private set; } = null!;
    public Config<bool> MpfsHaveUart4 { get; private set; } = null!;
    public Config<bool> MpfsSpi0 { get; private set; } = null!;
    public Config<bool> MpfsSpi1 { get; private set; } = null!;
    public Config<bool> MpfsUart0 { get; private set; } = null!;
    public Config<bool> MpfsUart1 { get; private set; } = null!;
    public Config<bool> MpfsUart2 { get; private set; } = null!;
    public Config<bool> MpfsUart3 { get; private set; } = null!;
    public Config<bool> MpfsUart4 { get; private set; } = null!;
    public Config<bool> MpfsI2c0 { get; private set; } = null!;
    public Config<bool> MpfsI2c1 { get; private set; } = null!;
    public Config<bool> MpfsCorei2c { get; private set; } = null!;
    public Config<Hex> MpfsCorei2cBase { get; private set; } = null!;
    public Config<Hex> MpfsCorei2cInstOffset { get; private set; } = null!;
    public Config<int> MpfsCorei2cInstances { get; private set; } = null!;
    public Config<int> MpfsCorei2cIrqnum { get; private set; } = null!;
    public Config<bool> MpfsEmmcsd { get; private set; } = null!;
    public Config<bool> MpfsCoremmc { get; private set; } = null!;
    public Config<Hex> MpfsCoremmcBase { get; private set; } = null!;
    public Config<int> MpfsCoremmcIrqnum { get; private set; } = null!;
    public Config<int> MpfsCoremmcWrcompleteIrqnum { get; private set; } = null!;
    public Config<int> MpfsFpgaFic0ClkFreq { get; private set; } = null!;
    public Config<bool> MpfsIhcClient { get; private set; } = null!;
    public Config<bool> MpfsIhcSbi { get; private set; } = null!;
    public Config<int> MpfsIhcLinuxOnHart1 { get; private set; } = null!;
    public Config<int> MpfsIhcLinuxOnHart2 { get; private set; } = null!;
    public Config<int> MpfsIhcLinuxOnHart3 { get; private set; } = null!;
    public Config<int> MpfsIhcLinuxOnHart4 { get; private set; } = null!;
    public Config<int> MpfsIhcNuttxOnHart1 { get; private set; } = null!;
    public Config<int> MpfsIhcNuttxOnHart2 { get; private set; } = null!;
    public Config<int> MpfsIhcNuttxOnHart3 { get; private set; } = null!;
    public Config<int> MpfsIhcNuttxOnHart4 { get; private set; } = null!;
    public Config<bool> MpfsIhcTwoRpmsgChannels { get; private set; } = null!;
    public Config<bool> MpfsIhcRpmsgCh2 { get; private set; } = null!;
    public Config<bool> MpfsIhcWithHss { get; private set; } = null!;
    public Config<Hex> MpfsCh1VringShmemAddr { get; private set; } = null!;
    public Config<Hex> MpfsCh1Vring0DescAddr { get; private set; } = null!;
    public Config<Hex> MpfsCh1Vring1DescAddr { get; private set; } = null!;
    public Config<Hex> MpfsCh2VringShmemAddr { get; private set; } = null!;
    public Config<Hex> MpfsCh2Vring0DescAddr { get; private set; } = null!;
    public Config<Hex> MpfsCh2Vring1DescAddr { get; private set; } = null!;
    public Config<bool> MpfsEthmac { get; private set; } = null!;
    public Config<bool> MpfsEthmac0 { get; private set; } = null!;
    public Config<bool> MpfsEthmac1 { get; private set; } = null!;
    public Config<bool> MpfsHaveCorespi { get; private set; } = null!;
    public Config<bool> MpfsCorespi { get; private set; } = null!;
    public Config<Hex> MpfsCorespiBase { get; private set; } = null!;
    public Config<Hex> MpfsCorespiInstOffset { get; private set; } = null!;
    public Config<int> MpfsCorespiInstances { get; private set; } = null!;
    public Config<int> MpfsCorespiIrqnum { get; private set; } = null!;
    public Config<int> MpfsCorespiIrqnumOffset { get; private set; } = null!;
    public Config<bool> MpfsHaveCorepwm { get; private set; } = null!;
    public Config<bool> MpfsCorepwm0 { get; private set; } = null!;
    public Config<Hex> MpfsCorepwm0Base { get; private set; } = null!;
    public Config<int> MpfsCorepwm0Regwidth { get; private set; } = null!;
    public Config<int> MpfsCorepwm0Nchannels { get; private set; } = null!;
    public Config<bool> MpfsCorepwm1 { get; private set; } = null!;
    public Config<Hex> MpfsCorepwm1Base { get; private set; } = null!;
    public Config<int> MpfsCorepwm1Regwidth { get; private set; } = null!;
    public Config<int> MpfsCorepwm1Nchannels { get; private set; } = null!;
    public Config<bool> MpfsMssCan { get; private set; } = null!;
    public Config<bool> MpfsMssCan0 { get; private set; } = null!;
    public Config<bool> MpfsMssCan1 { get; private set; } = null!;
    public Config<int> MpfsMssCanBitrate0 { get; private set; } = null!;
    public Config<int> MpfsMssCanBitrate1 { get; private set; } = null!;

    internal MpfsPeripheralSupportMenu() : base("MPFS Peripheral Support")
    {
        MpfsHaveUart0 = this.Config<bool>("MPFS_HAVE_UART0")
            .Default(false);
        if (Symbols.MpfsHaveUart0.Value)
        {
            Symbols.Uart0Serialdriver.Value = true;
            Symbols.ArchHaveSerialTermios.Value = true;
        }

        MpfsHaveUart1 = this.Config<bool>("MPFS_HAVE_UART1")
            .Default(false);
        if (Symbols.MpfsHaveUart1.Value)
        {
            Symbols.Uart1Serialdriver.Value = true;
            Symbols.ArchHaveSerialTermios.Value = true;
        }

        MpfsHaveUart2 = this.Config<bool>("MPFS_HAVE_UART2")
            .Default(false);
        if (Symbols.MpfsHaveUart2.Value)
        {
            Symbols.Uart2Serialdriver.Value = true;
            Symbols.ArchHaveSerialTermios.Value = true;
        }

        MpfsHaveUart3 = this.Config<bool>("MPFS_HAVE_UART3")
            .Default(false);
        if (Symbols.MpfsHaveUart3.Value)
        {
            Symbols.Uart3Serialdriver.Value = true;
            Symbols.ArchHaveSerialTermios.Value = true;
        }

        MpfsHaveUart4 = this.Config<bool>("MPFS_HAVE_UART4")
            .Default(false);
        if (Symbols.MpfsHaveUart4.Value)
        {
            Symbols.Uart4Serialdriver.Value = true;
            Symbols.ArchHaveSerialTermios.Value = true;
        }

        MpfsSpi0 = this.Config<bool>("MPFS_SPI0")
            .Prompt("SPI 0")
            .Default(false);

        MpfsSpi1 = this.Config<bool>("MPFS_SPI1")
            .Prompt("SPI 1")
            .Default(false);

        MpfsUart0 = this.Config<bool>("MPFS_UART0")
            .Prompt("UART 0")
            .Default(false);
        if (Symbols.MpfsUart0.Value)
        {
            Symbols.ArchHaveUart0.Raw = "y";
            Symbols.ArchHaveSerialTermios.Value = true;
            Symbols.MpfsHaveUart0.Value = true;
        }

        MpfsUart1 = this.Config<bool>("MPFS_UART1")
            .Prompt("UART 1")
            .Default(false);
        if (Symbols.MpfsUart1.Value)
        {
            Symbols.ArchHaveUart1.Raw = "y";
            Symbols.ArchHaveSerialTermios.Value = true;
            Symbols.MpfsHaveUart1.Value = true;
        }

        MpfsUart2 = this.Config<bool>("MPFS_UART2")
            .Prompt("UART 2")
            .Default(false);
        if (Symbols.MpfsUart2.Value)
        {
            Symbols.ArchHaveUart2.Raw = "y";
            Symbols.ArchHaveSerialTermios.Value = true;
            Symbols.MpfsHaveUart2.Value = true;
        }

        MpfsUart3 = this.Config<bool>("MPFS_UART3")
            .Prompt("UART 3")
            .Default(false);
        if (Symbols.MpfsUart3.Value)
        {
            Symbols.ArchHaveUart3.Raw = "y";
            Symbols.ArchHaveSerialTermios.Value = true;
            Symbols.MpfsHaveUart3.Value = true;
        }

        MpfsUart4 = this.Config<bool>("MPFS_UART4")
            .Prompt("UART 4")
            .Default(false);
        if (Symbols.MpfsUart4.Value)
        {
            Symbols.ArchHaveUart4.Raw = "y";
            Symbols.ArchHaveSerialTermios.Value = true;
            Symbols.MpfsHaveUart4.Value = true;
        }

        MpfsI2c0 = this.Config<bool>("MPFS_I2C0")
            .Prompt("I2C 0")
            .Default(false);
        if (Symbols.MpfsI2c0.Value)
        {
            Symbols.ArchHaveI2creset.Value = true;
        }

        MpfsI2c1 = this.Config<bool>("MPFS_I2C1")
            .Prompt("I2C 1")
            .Default(false);
        if (Symbols.MpfsI2c1.Value)
        {
            Symbols.ArchHaveI2creset.Value = true;
        }

        if (!MpfsI2c0.Value)
        {
            if (!MpfsI2c1.Value)
            {
                MpfsCorei2c = this.Config<bool>("MPFS_COREI2C")
                    .Prompt("Core I2C")
                    .Default(false)
                    .Help("Selects the FPGA I2C driver.");
                if (Symbols.MpfsCorei2c.Value)
                {
                    Symbols.ArchHaveI2creset.Value = true;
                }
            }
        }

        if (MpfsCorei2c.Value)
        {
            MpfsCorei2cBase = this.Config<Hex>("MPFS_COREI2C_BASE")
                .Prompt("Base address for the (first) CoreI2C instance")
                .Default(static () => RuleValue.From("0x4B000000"));
        }

        if (MpfsCorei2c.Value)
        {
            MpfsCorei2cInstOffset = this.Config<Hex>("MPFS_COREI2C_INST_OFFSET")
                .Prompt("Offset of instances in memory, base + n * offset finds instance n")
                .Default(static () => RuleValue.From("0x1000"));
        }

        if (MpfsCorei2c.Value)
        {
            MpfsCorei2cInstances = this.Config<int>("MPFS_COREI2C_INSTANCES")
                .Prompt("Amount of CoreI2C instances")
                .Default(3)
                .Range(static () => RuleValue.From("1"), static () => RuleValue.From("8"));
        }

        if (MpfsCorei2c.Value)
        {
            MpfsCorei2cIrqnum = this.Config<int>("MPFS_COREI2C_IRQNUM")
                .Prompt("Number of (first) F2H interrupt")
                .Default(6)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("63"));
        }

        MpfsEmmcsd = this.Config<bool>("MPFS_EMMCSD")
            .Prompt("EMMCSD")
            .Default(false)
            .Help("Selects the MPFS eMMCSD driver.");
        if (Symbols.MpfsEmmcsd.Value)
        {
            Symbols.ArchHaveSdio.Value = true;
            Symbols.SdioBlocksetup.Value = true;
            Symbols.SdioDma.Value = true;
            Symbols.FatDmamemory.Value = true;
            Symbols.FatForceIndirect.Value = true;
            Symbols.Gran.Value = true;
        }

        MpfsCoremmc = this.Config<bool>("MPFS_COREMMC")
            .Prompt("COREMMC")
            .Default(false)
            .Help("Selects the MPFS CoreMMC driver.");
        if (Symbols.MpfsCoremmc.Value)
        {
            Symbols.ArchHaveSdio.Value = true;
            Symbols.ArchHaveSdiowaitWrcomplete.Value = true;
            Symbols.SdioBlocksetup.Value = true;
        }

        if (MpfsCoremmc.Value)
        {
            MpfsCoremmcBase = this.Config<Hex>("MPFS_COREMMC_BASE")
                .Prompt("Base address for the CoreMMC instance")
                .Default(static () => RuleValue.From("0x60030000"));
        }

        if (MpfsCoremmc.Value)
        {
            MpfsCoremmcIrqnum = this.Config<int>("MPFS_COREMMC_IRQNUM")
                .Prompt("Number of F2H interrupt")
                .Default(5)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("63"));
        }

        if (MpfsCoremmc.Value)
        {
            if (Symbols.MmcsdSdiowaitWrcomplete.Value)
            {
                MpfsCoremmcWrcompleteIrqnum = this.Config<int>("MPFS_COREMMC_WRCOMPLETE_IRQNUM")
                    .Prompt("Number of F2H interrupt")
                    .Default(4)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("63"))
                    .Help("In case SD card's DAT0 line is connected to an F2H IRQ in the FPGA\ndesign, select CONFIG_MMCSD_SDIOWAIT_WRCOMPLETE and configure the\ncorrect IRQ line here.");
            }
        }

        MpfsFpgaFic0ClkFreq = this.Config<int>("MPFS_FPGA_FIC0_CLK_FREQ")
            .Prompt("FIC0 clk freq")
            .Default(125000000)
            .Help("Frequency of FPGA FIC0 clock.");

        if (Symbols.Rptun.Value && !Symbols.MpfsBootloader.Value)
        {
            MpfsIhcClient = this.Config<bool>("MPFS_IHC_CLIENT")
                .Prompt("IHC slave")
                .Default(false)
                .Help("Selects and enables the Inter-Hart-Communication (IHC) slave driver.");
        }

        if (Symbols.MpfsBootloader.Value)
        {
            MpfsIhcSbi = this.Config<bool>("MPFS_IHC_SBI")
                .Prompt("IHC OpenSBI handler")
                .Default(false)
                .Help("Selects and enables the Inter-Hart-Communication (IHC) driver on hart0.");
        }

        if (MpfsIhcClient.Value || MpfsIhcSbi.Value)
        {
            MpfsIhcLinuxOnHart1 = this.Config<int>("MPFS_IHC_LINUX_ON_HART1")
                .Prompt("Linux on hart1")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("Set this to 1 if U-boot / Linux is running on hart1");
        }

        if (MpfsIhcClient.Value || MpfsIhcSbi.Value)
        {
            MpfsIhcLinuxOnHart2 = this.Config<int>("MPFS_IHC_LINUX_ON_HART2")
                .Prompt("Linux on hart2")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("Set this to 1 if U-boot / Linux is running on hart2");
        }

        if (MpfsIhcClient.Value || MpfsIhcSbi.Value)
        {
            MpfsIhcLinuxOnHart3 = this.Config<int>("MPFS_IHC_LINUX_ON_HART3")
                .Prompt("Linux on hart3")
                .Default(1)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("Set this to 1 if U-boot / Linux is running on hart3");
        }

        if (MpfsIhcClient.Value || MpfsIhcSbi.Value)
        {
            MpfsIhcLinuxOnHart4 = this.Config<int>("MPFS_IHC_LINUX_ON_HART4")
                .Prompt("Linux on hart4")
                .Default(1)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("Set this to 1 if U-boot / Linux is running on hart4");
        }

        if (MpfsIhcClient.Value || MpfsIhcSbi.Value)
        {
            MpfsIhcNuttxOnHart1 = this.Config<int>("MPFS_IHC_NUTTX_ON_HART1")
                .Prompt("NuttX on hart1")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("Set this to 1 if NuttX is running on hart1");
        }

        if (MpfsIhcClient.Value || MpfsIhcSbi.Value)
        {
            MpfsIhcNuttxOnHart2 = this.Config<int>("MPFS_IHC_NUTTX_ON_HART2")
                .Prompt("NuttX on hart2")
                .Default(1)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("Set this to 1 if NuttX is running on hart2");
        }

        if (MpfsIhcClient.Value || MpfsIhcSbi.Value)
        {
            MpfsIhcNuttxOnHart3 = this.Config<int>("MPFS_IHC_NUTTX_ON_HART3")
                .Prompt("NuttX on hart3")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("Set this to 1 if NuttX is running on hart3");
        }

        if (MpfsIhcClient.Value || MpfsIhcSbi.Value)
        {
            MpfsIhcNuttxOnHart4 = this.Config<int>("MPFS_IHC_NUTTX_ON_HART4")
                .Prompt("NuttX on hart4")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("Set this to 1 if NuttX is running on hart4");
        }

        if (MpfsIhcSbi.Value)
        {
            MpfsIhcTwoRpmsgChannels = this.Config<bool>("MPFS_IHC_TWO_RPMSG_CHANNELS")
                .Prompt("Two rpmsg channels")
                .Default(false)
                .Help("Use this only if using 2 x RPMSG channels.  This is only associated with the\nOpenSBI (hart0) bootloader code that handles the traps from the Linux kernel.");
        }

        if (MpfsIhcClient.Value)
        {
            MpfsIhcRpmsgCh2 = this.Config<bool>("MPFS_IHC_RPMSG_CH2")
                .Prompt("Mark this NuttX as RPMSG channel 2")
                .Default(false)
                .Help("Use this only if using 2 x RPMSG channels.  This makes the NuttX work as the\nRPMSG channel 2 client.");
        }

        if (MpfsIhcClient.Value)
        {
            MpfsIhcWithHss = this.Config<bool>("MPFS_IHC_WITH_HSS")
                .Prompt("IHC with HSS")
                .Default(false)
                .Help("Set this to true if using IHC with HSS bootloader");
        }

        if (MpfsIhcClient.Value)
        {
            MpfsCh1VringShmemAddr = this.Config<Hex>("MPFS_CH1_VRING_SHMEM_ADDR")
                .Prompt("Channel 1 Vring shared memory start")
                .Default(static () => RuleValue.From("0xA2410000"));
        }

        if (MpfsIhcClient.Value)
        {
            MpfsCh1Vring0DescAddr = this.Config<Hex>("MPFS_CH1_VRING0_DESC_ADDR")
                .Prompt("Channel 1 Vring0 descriptor area")
                .Default(static () => RuleValue.From("0xA2400000"));
        }

        if (MpfsIhcClient.Value)
        {
            MpfsCh1Vring1DescAddr = this.Config<Hex>("MPFS_CH1_VRING1_DESC_ADDR")
                .Prompt("Channel 1 Vring1 descriptor area")
                .Default(static () => RuleValue.From("0xA2408000"));
        }

        if (MpfsIhcClient.Value && MpfsIhcRpmsgCh2.Value)
        {
            MpfsCh2VringShmemAddr = this.Config<Hex>("MPFS_CH2_VRING_SHMEM_ADDR")
                .Prompt("Channel 2 Vring shared memory start")
                .Default(static () => RuleValue.From("0xA2460000"));
        }

        if (MpfsIhcClient.Value && MpfsIhcRpmsgCh2.Value)
        {
            MpfsCh2Vring0DescAddr = this.Config<Hex>("MPFS_CH2_VRING0_DESC_ADDR")
                .Prompt("Channel 2 Vring0 descriptor area")
                .Default(static () => RuleValue.From("0xA2450000"));
        }

        if (MpfsIhcClient.Value && MpfsIhcRpmsgCh2.Value)
        {
            MpfsCh2Vring1DescAddr = this.Config<Hex>("MPFS_CH2_VRING1_DESC_ADDR")
                .Prompt("Channel 2 Vring1 descriptor area")
                .Default(static () => RuleValue.From("0xA2458000"));
        }

        MpfsEthmac = this.Config<bool>("MPFS_ETHMAC")
            .Default(false);
        if (Symbols.MpfsEthmac.Value)
        {
            Symbols.Netdevices.Value = true;
            Symbols.ArchHavePhy.Value = true;
        }

        MpfsEthmac0 = this.Config<bool>("MPFS_ETHMAC_0")
            .Prompt("Ethernet MAC 0")
            .Default(false)
            .Help("Enable MPFS ethernet MAC-0.");
        if (Symbols.MpfsEthmac0.Value)
        {
            Symbols.MpfsEthmac.Value = true;
        }

        MpfsEthmac1 = this.Config<bool>("MPFS_ETHMAC_1")
            .Prompt("Ethernet MAC 1")
            .Default(false)
            .Help("Enable MPFS ethernet MAC-1.");
        if (Symbols.MpfsEthmac1.Value)
        {
            Symbols.MpfsEthmac.Value = true;
        }

        MpfsHaveCorespi = this.Config<bool>("MPFS_HAVE_CORESPI")
            .Prompt("CoreSPI FPGA IP block configured")
            .Default(false);

        if (MpfsHaveCorespi.Value)
        {
            if (MpfsHaveCorespi.Value)
            {
                MpfsCorespi = this.Config<bool>("MPFS_CORESPI")
                    .Prompt("CoreSPI FPGA IP block configured")
                    .Default(false);
            }

            if (MpfsCorespi.Value)
            {
                MpfsCorespiBase = this.Config<Hex>("MPFS_CORESPI_BASE")
                    .Prompt("Base address for the (first) CoreSPI instance")
                    .Default(static () => RuleValue.From("0x4B008000"));
            }

            if (MpfsCorespi.Value)
            {
                MpfsCorespiInstOffset = this.Config<Hex>("MPFS_CORESPI_INST_OFFSET")
                    .Prompt("Offset of instances in memory, base + n * offset finds instance n")
                    .Default(static () => RuleValue.From("0x1000"));
            }

            if (MpfsCorespi.Value)
            {
                MpfsCorespiInstances = this.Config<int>("MPFS_CORESPI_INSTANCES")
                    .Prompt("Amount of CoreSPI instances")
                    .Default(1)
                    .Range(static () => RuleValue.From("1"), static () => RuleValue.From("8"));
            }

            if (MpfsCorespi.Value)
            {
                MpfsCorespiIrqnum = this.Config<int>("MPFS_CORESPI_IRQNUM")
                    .Prompt("Number of (first) F2H interrupt")
                    .Default(20)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("63"));
            }

            if (MpfsCorespi.Value)
            {
                MpfsCorespiIrqnumOffset = this.Config<int>("MPFS_CORESPI_IRQNUM_OFFSET")
                    .Prompt("Offset of interrupt source for instance n")
                    .Default(1);
            }
        }

        this.Comment("CorePWM Options");

        MpfsHaveCorepwm = this.Config<bool>("MPFS_HAVE_COREPWM")
            .Prompt("CorePWM FPGA IP block configured")
            .Default(false);

        if (MpfsHaveCorepwm.Value)
        {
            MpfsCorepwm0 = this.Config<bool>("MPFS_COREPWM0")
                .Prompt("CorePWM0 FPGA IP block configured")
                .Default(false);
        }

        if (MpfsCorepwm0.Value)
        {
            MpfsCorepwm0Base = this.Config<Hex>("MPFS_COREPWM0_BASE")
                .Prompt("Base address for the instance")
                .Default(static () => RuleValue.From("0x44000000"));
        }

        if (MpfsCorepwm0.Value)
        {
            MpfsCorepwm0Regwidth = this.Config<int>("MPFS_COREPWM0_REGWIDTH")
                .Prompt("Width of the PWM register (8, 16 or 32 bits)")
                .Default(32)
                .Range(static () => RuleValue.From("8"), static () => RuleValue.From("32"));
        }

        if (MpfsCorepwm0.Value)
        {
            MpfsCorepwm0Nchannels = this.Config<int>("MPFS_COREPWM0_NCHANNELS")
                .Prompt("Number of Output Channels for CorePWM0")
                .Default(8)
                .Range(static () => RuleValue.From("1"), static () => RuleValue.From("16"));
        }

        if (MpfsHaveCorepwm.Value)
        {
            MpfsCorepwm1 = this.Config<bool>("MPFS_COREPWM1")
                .Prompt("CorePWM1 FPGA IP block configured")
                .Default(false);
        }

        if (MpfsCorepwm1.Value)
        {
            MpfsCorepwm1Base = this.Config<Hex>("MPFS_COREPWM1_BASE")
                .Prompt("Base address for the instance")
                .Default(static () => RuleValue.From("0x45000000"));
        }

        if (MpfsCorepwm1.Value)
        {
            MpfsCorepwm1Regwidth = this.Config<int>("MPFS_COREPWM1_REGWIDTH")
                .Prompt("Width of the PWM register (8, 16 or 32 bits)")
                .Default(32)
                .Range(static () => RuleValue.From("8"), static () => RuleValue.From("32"));
        }

        if (MpfsCorepwm1.Value)
        {
            MpfsCorepwm1Nchannels = this.Config<int>("MPFS_COREPWM1_NCHANNELS")
                .Prompt("Number of Output Channels for CorePWM1")
                .Default(2)
                .Range(static () => RuleValue.From("1"), static () => RuleValue.From("16"));
        }

        this.Comment("MSS CAN 2.0 Options");

        MpfsMssCan = this.Config<bool>("MPFS_MSS_CAN")
            .Default(false);
        if (Symbols.MpfsMssCan.Value)
        {
            Symbols.Can.Value = true;
            Symbols.NetCan.Value = true;
            Symbols.NetCanHaveCanfd.Value = true;
            Symbols.ArchHaveCanErrors.Value = true;
            Symbols.NetCanHaveTxDeadline.Value = true;
        }

        MpfsMssCan0 = this.Config<bool>("MPFS_MSS_CAN0")
            .Prompt("Enable MSS CAN block 0")
            .Default(false);
        if (Symbols.MpfsMssCan0.Value)
        {
            Symbols.MpfsMssCan.Value = true;
        }

        MpfsMssCan1 = this.Config<bool>("MPFS_MSS_CAN1")
            .Prompt("Enable MSS CAN block 1")
            .Default(false);
        if (Symbols.MpfsMssCan1.Value)
        {
            Symbols.MpfsMssCan.Value = true;
        }

        if (MpfsMssCan0.Value)
        {
            MpfsMssCanBitrate0 = this.Config<int>("MPFS_MSS_CAN_BITRATE0")
                .Prompt("MSS CAN block 0 bitrate")
                .Default(1000000);
        }

        if (MpfsMssCan1.Value)
        {
            MpfsMssCanBitrate1 = this.Config<int>("MPFS_MSS_CAN_BITRATE1")
                .Prompt("MSS CAN block 1 bitrate")
                .Default(1000000);
        }
    }
}

internal sealed class MpfsEthernetMacConfigurationMenu : Menu
{
    public enum MiiInterfaceMode { Sgmii, Gmii }
    public enum MacSpeed { Eth10mbps, Eth100mbps, Eth1000mbps }
    public Choice<MiiInterfaceMode> SelectedMiiInterfaceMode { get; private set; } = null!;
    public Config<int> MpfsPhyaddr { get; private set; } = null!;
    public Config<bool> MpfsMacNoBroadcast { get; private set; } = null!;
    public Config<bool> MpfsMacAutoneg { get; private set; } = null!;
    public Config<bool> MpfsMacAutonegDisable1000mbps { get; private set; } = null!;
    public Config<bool> MpfsPhyinit { get; private set; } = null!;
    public Config<int> MpfsPhyRxTimeoutWa { get; private set; } = null!;
    public Config<bool> MpfsEth0PhyKsz9477 { get; private set; } = null!;
    public Config<bool> MpfsEth1PhyKsz9477 { get; private set; } = null!;
    public Config<int> MpfsEth0PhyKsz9477I2cBus { get; private set; } = null!;
    public Config<int> MpfsEth1PhyKsz9477I2cBus { get; private set; } = null!;
    public Config<bool> MpfsMacEthfd { get; private set; } = null!;
    public Choice<MacSpeed> SelectedMacSpeed { get; private set; } = null!;
    public Config<bool> MpfsEthmacHpwork { get; private set; } = null!;
    public Config<int> MpfsEthmacMdcClockSourceHz { get; private set; } = null!;
    public Config<int> MpfsEthmacNtxbuffers { get; private set; } = null!;
    public Config<int> MpfsEthmacNrxbuffers { get; private set; } = null!;
    public Config<bool> MpfsEthmac64bitAddressMode { get; private set; } = null!;
    public Config<bool> MpfsEthmacRegdebug { get; private set; } = null!;

    internal MpfsEthernetMacConfigurationMenu() : base("Ethernet MAC configuration")
    {
        SelectedMiiInterfaceMode = this.Choice<MiiInterfaceMode>(choice =>
        {
            choice.Prompt("MII Interface mode");

            choice.Option(MiiInterfaceMode.Sgmii, "MPFS_MAC_SGMII", "SGMII")
                .Help("Use Ethernet SGMII interface.");

            choice.Option(MiiInterfaceMode.Gmii, "MPFS_MAC_GMII", "GMII")
                .Help("Use Ethernet GMII interface.");
        });

        MpfsPhyaddr = this.Config<int>("MPFS_PHYADDR")
            .Prompt("PHY address")
            .Default(1)
            .Help("The 5-bit address of the PHY on the board.  Default: 1");

        MpfsMacNoBroadcast = this.Config<bool>("MPFS_MAC_NO_BROADCAST")
            .Prompt("Disable Broadcast")
            .Default(false)
            .Help("Select to disable receipt of broadcast packets.");

        if (!Symbols.MpfsEth0PhyKsz9477.Value)
        {
            if (!Symbols.MpfsEth1PhyKsz9477.Value)
            {
                MpfsMacAutoneg = this.Config<bool>("MPFS_MAC_AUTONEG")
                    .Prompt("Use autonegotiation")
                    .Default(true)
                    .Help("Use PHY autonegotiation to determine speed and mode");
            }
        }

        if (MpfsMacAutoneg.Value)
        {
            MpfsMacAutonegDisable1000mbps = this.Config<bool>("MPFS_MAC_AUTONEG_DISABLE_1000MBPS")
                .Prompt("Disable Gigabit mode")
                .Default(false)
                .Help("Select to disable Gigabit speed support.\nIf disabled then autonegotiation don't advertise 1GB mode");
        }

        MpfsPhyinit = this.Config<bool>("MPFS_PHYINIT")
            .Prompt("Use board phyinit")
            .Default(false)
            .Help("call mpfs_phy_boardinitialize() on init");

        MpfsPhyRxTimeoutWa = this.Config<int>("MPFS_PHY_RX_TIMEOUT_WA")
            .Prompt("RX restart timeout workaround")
            .Default(0)
            .Help("This is a workaround for LAN8742A rev A and B silicon errata.\nReset ETH interface in case no RX packets have been received\nin configured time. Set to 0 to disable.");

        MpfsEth0PhyKsz9477 = this.Config<bool>("MPFS_ETH0_PHY_KSZ9477")
            .Prompt("Use ksz9477 switch as an SGMII PHY for ETH0")
            .Default(false)
            .Help("Select to use ksz9477 connected to SGMII");
        if (Symbols.MpfsEth0PhyKsz9477.Value)
        {
            Symbols.NetKsz9477.Value = true;
        }

        MpfsEth1PhyKsz9477 = this.Config<bool>("MPFS_ETH1_PHY_KSZ9477")
            .Prompt("Use ksz9477 switch as an SGMII PHY for ETH1")
            .Default(false)
            .Help("Select to use ksz9477 connected to SGMII");
        if (Symbols.MpfsEth1PhyKsz9477.Value)
        {
            Symbols.NetKsz9477.Value = true;
        }

        if (MpfsEth0PhyKsz9477.Value)
        {
            MpfsEth0PhyKsz9477I2cBus = this.Config<int>("MPFS_ETH0_PHY_KSZ9477_I2C_BUS")
                .Prompt("Management I2C bus number for ksz9477 switch")
                .Default(5)
                .Help("The i2c port number for switch management");
        }

        if (MpfsEth1PhyKsz9477.Value)
        {
            MpfsEth1PhyKsz9477I2cBus = this.Config<int>("MPFS_ETH1_PHY_KSZ9477_I2C_BUS")
                .Prompt("Management I2C bus number for ksz9477 switch")
                .Default(5)
                .Help("The i2c port number for switch management");
        }

        if (!MpfsMacAutoneg.Value)
        {
            MpfsMacEthfd = this.Config<bool>("MPFS_MAC_ETHFD")
                .Prompt("Full duplex")
                .Default(false)
                .Help("If MPFS_MAC_AUTONEG is not defined, then this may be defined to\nselect full duplex mode. Default: half-duplex");

            SelectedMacSpeed = this.Choice<MacSpeed>(choice =>
            {
                choice.Prompt("MAC Speed");
                choice.Default(MacSpeed.Eth1000mbps, when: () => MpfsEth0PhyKsz9477.Value || MpfsEth1PhyKsz9477.Value);
                choice.Default(MacSpeed.Eth100mbps);
                choice.Help("If autonegotiation is not used, then you must select the fixed speed\nof the PHY");

                choice.Option(MacSpeed.Eth10mbps, "MPFS_MAC_ETH10MBPS", "10 Mbps")
                    .Help("If MPFS_MAC_AUTONEG is not defined, then this may be defined to select 10 MBps\nspeed.  Default: 100 Mbps");

                choice.Option(MacSpeed.Eth100mbps, "MPFS_MAC_ETH100MBPS", "100 Mbps")
                    .Help("If MPFS_MAC_AUTONEG is not defined, then this may be defined to select 100 MBps\nspeed.  Default: 100 Mbps");

                choice.Option(MacSpeed.Eth1000mbps, "MPFS_MAC_ETH1000MBPS", "1000 Mbps")
                    .Help("If MPFS_MAC_AUTONEG is not defined, then this may be defined to select 1000 MBps\nspeed.  Default: 100 Mbps");
            });
        }

        if (Symbols.MpfsEthmac.Value)
        {
            MpfsEthmacHpwork = this.Config<bool>("MPFS_ETHMAC_HPWORK")
                .Prompt("Use HP workqueue")
                .Default(false)
                .Help("Select HPWORK workqueue for eth ISR work");
        }

        if (Symbols.MpfsEthmac.Value)
        {
            MpfsEthmacMdcClockSourceHz = this.Config<int>("MPFS_ETHMAC_MDC_CLOCK_SOURCE_HZ")
                .Prompt("MDC Clock Source (Hz)")
                .Default(125000000)
                .Range(static () => RuleValue.From("1000000"), static () => RuleValue.From("240000000"))
                .Help("Select the MDC clock source frequency.");
        }

        if (Symbols.MpfsEthmac.Value)
        {
            MpfsEthmacNtxbuffers = this.Config<int>("MPFS_ETHMAC_NTXBUFFERS")
                .Prompt("Number of TX DMA Buffers")
                .Default(8)
                .Help("Select the number of TX DMA buffers.");
        }

        if (Symbols.MpfsEthmac.Value)
        {
            MpfsEthmacNrxbuffers = this.Config<int>("MPFS_ETHMAC_NRXBUFFERS")
                .Prompt("Number of RX DMA Buffers")
                .Default(16)
                .Help("Select the number of RX DMA buffers.");
        }

        if (Symbols.MpfsEthmac.Value)
        {
            MpfsEthmac64bitAddressMode = this.Config<bool>("MPFS_ETHMAC_64BIT_ADDRESS_MODE")
                .Prompt("64-bit DMA address mode")
                .Default(false)
                .Help("Select to enable 64-bit DMA address mode. This is only needed if the\nNuttx memory address is above 4GB.");
        }

        if (Symbols.DebugNetInfo.Value)
        {
            MpfsEthmacRegdebug = this.Config<bool>("MPFS_ETHMAC_REGDEBUG")
                .Prompt("Register-Level Debug")
                .Default(false)
                .Help("Enable very low-level register access debug.  Depends on\nCONFIG_DEBUG_FEATURES.");
        }
    }
}
