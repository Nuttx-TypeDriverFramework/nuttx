using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Arch.Arm64.Src.Imx9;

internal sealed class Imx9Menu : Menu
{
    public Imx9IMx9ChipSelectionMenu IMx9ChipSelection { get; private set; } = null!;
    public Config<bool> Imx9HaveMu { get; private set; } = null!;
    public Config<bool> Imx9BinRomfs { get; private set; } = null!;
    public Config<bool> Imx9DmaAlloc { get; private set; } = null!;
    public Imx9DmaAllocatorConfigurationMenu DmaAllocatorConfiguration { get; private set; } = null!;
    public Config<bool> Imx9FlexioPwm { get; private set; } = null!;
    public Config<bool> Imx9HaveAtfFirmware { get; private set; } = null!;
    public Config<bool> Imx9Bootloader { get; private set; } = null!;
    public Config<int> BootloaderSysClock { get; private set; } = null!;
    public Config<bool> Imx9DdrTraining { get; private set; } = null!;
    public Config<bool> Imx9Romapi { get; private set; } = null!;
    public Config<bool> Imx9AhabBoot { get; private set; } = null!;
    public Config<Hex> ImxAhabCntrAddr { get; private set; } = null!;
    public Imx9IMx9PeripheralSelectionMenu IMx9PeripheralSelection { get; private set; } = null!;

    internal Imx9Menu()
    {
        if (Symbols.ArchChipImx9.Value)
        {
            IMx9ChipSelection = this.Add(new Imx9IMx9ChipSelectionMenu());

            Imx9HaveMu = this.Config<bool>("IMX9_HAVE_MU")
                .Default(false);

            if (Symbols.FsRomfs.Value)
            {
                Imx9BinRomfs = this.Config<bool>("IMX9_BIN_ROMFS")
                    .Prompt("Register the /bin ROMFS file system at /dev/ram0")
                    .Default(false)
                    .Help("Register a ROMFS image at /dev/ram0 for use with CONFIG_INIT_MOUNT*.\nThe image must be placed into <arch/board/bin_romfsimg.h>.");
            }

            if (Symbols.Gran.Value)
            {
                Imx9DmaAlloc = this.Config<bool>("IMX9_DMA_ALLOC")
                    .Prompt("Enable DMA capable memory allocator")
                    .Default(true, when: static () => Symbols.ConfigFatDmamemory.Raw);
            }

            if (Imx9DmaAlloc.Value)
            {
                DmaAllocatorConfiguration = this.Add(new Imx9DmaAllocatorConfigurationMenu());
            }

            Imx9FlexioPwm = this.Config<bool>("IMX9_FLEXIO_PWM")
                .Default(false);

            Imx9HaveAtfFirmware = this.Config<bool>("IMX9_HAVE_ATF_FIRMWARE")
                .Prompt("ARM ATF services support in bootloader")
                .Default(true)
                .Help("Configure this n if using Nuttx bootloader that does not\nimplement EL3 services. By default this is y when using uboot as\na bootloader.");
            if (Symbols.Imx9HaveAtfFirmware.Value)
            {
                Symbols.Arm64HavePsci.Value = true;
            }

            Imx9Bootloader = this.Config<bool>("IMX9_BOOTLOADER")
                .Prompt("Bootloader")
                .Default(false)
                .Help("Configure NuttX as the bootloader. NuttX will be compiled\ninto OCRAM if we are in EL3.");
            if (Symbols.Imx9Bootloader.Value)
            {
                if (Symbols.ArchArm64ExceptionLevel.Raw == RuleValue.From("3"))
                {
                    Symbols.Arm64Decodefiq.Value = true;
                }
                if (Symbols.ArchArm64ExceptionLevel.Raw == RuleValue.From("3"))
                {
                    Symbols.Imx9DdrTraining.Value = true;
                }
            }

            if (Imx9Bootloader.Value)
            {
                BootloaderSysClock = this.Config<int>("BOOTLOADER_SYS_CLOCK")
                    .Prompt("Bootloader system clock for timer")
                    .Default(1700000000)
                    .Help("If the sysclk is set to a certain value, this should be it.\nThe value is used by the timer interrupt infrastructure.");
            }

            if (Imx9Bootloader.Value)
            {
                Imx9DdrTraining = this.Config<bool>("IMX9_DDR_TRAINING")
                    .Prompt("DDR Training")
                    .Default(false)
                    .Help("Perform DDR training to prepare the external memory for use.");
            }

            if (Imx9Bootloader.Value)
            {
                Imx9Romapi = this.Config<bool>("IMX9_ROMAPI")
                    .Prompt("ROM API functionality")
                    .Default(false)
                    .Help("Enable wrappers that call the on\u2011chip ROM API for image download\nand boot\u2011information queries. Required for AHAB secure boot\nunless an alternative generic device loader is supplied.");
            }

            if (Imx9Bootloader.Value)
            {
                Imx9AhabBoot = this.Config<bool>("IMX9_AHAB_BOOT")
                    .Prompt("Support i.MX9 AHAB features")
                    .Default(false)
                    .Help("Enable AHAB functionality");
                if (Symbols.Imx9AhabBoot.Value)
                {
                    Symbols.Imx9Romapi.Value = true;
                }
            }

            if (Imx9AhabBoot.Value)
            {
                ImxAhabCntrAddr = this.Config<Hex>("IMX_AHAB_CNTR_ADDR")
                    .Prompt("Load address of the AHAB container in RAM")
                    .Default(static () => RuleValue.From("0x80000000"))
                    .Help("Physical address where the AHAB container header is loaded into memory.");
            }

            IMx9PeripheralSelection = this.Add(new Imx9IMx9PeripheralSelectionMenu());
        }
    }
}

internal sealed class Imx9IMx9ChipSelectionMenu : Menu
{
    public enum IMx9CoreConfiguration { Imx93, Imx95 }
    public Choice<IMx9CoreConfiguration> SelectedIMx9CoreConfiguration { get; private set; } = null!;

    internal Imx9IMx9ChipSelectionMenu() : base("i.MX9 Chip Selection")
    {
        SelectedIMx9CoreConfiguration = this.Choice<IMx9CoreConfiguration>(choice =>
        {
            choice.Prompt("i.MX9 Core Configuration");
            choice.Default(IMx9CoreConfiguration.Imx93);

            choice.Option(IMx9CoreConfiguration.Imx93, "ARCH_CHIP_IMX93", "i.MX9 Application Processor")
                .Help("EL3/OCRAM is a bad combination for atomic instructions, they don't work.\nInstead, use A53 that will have no atomic instruction set available.");
            if (choice.Is(IMx9CoreConfiguration.Imx93))
            {
                Symbols.ArchHaveMulticpu.Value = true;
                Symbols.Armv8aHaveGicv3.Raw = "y";
                if (!Symbols.Imx9Bootloader.Value)
                {
                    Symbols.ArchCortexA55.Value = true;
                }
                if (Symbols.Imx9Bootloader.Value)
                {
                    Symbols.ArchCortexA53.Value = true;
                }
                Symbols.ArchHaveReset.Value = true;
            }

            choice.Option(IMx9CoreConfiguration.Imx95, "ARCH_CHIP_IMX95", "i.MX9 Application Processor");
            if (choice.Is(IMx9CoreConfiguration.Imx95))
            {
                Symbols.ArchHaveMulticpu.Value = true;
                Symbols.Armv8aHaveGicv3.Raw = "y";
                Symbols.ArchCortexA55.Value = true;
                Symbols.ArchHaveReset.Value = true;
                Symbols.Imx9HaveMu.Value = true;
            }
        });
    }
}

internal sealed class Imx9DmaAllocatorConfigurationMenu : Menu
{
    public Config<int> Imx9DmaAllocPoolSize { get; private set; } = null!;
    public Config<string> Imx9DmaAllocSect { get; private set; } = null!;

    internal Imx9DmaAllocatorConfigurationMenu() : base("DMA Allocator Configuration")
    {
        Imx9DmaAllocPoolSize = this.Config<int>("IMX9_DMA_ALLOC_POOL_SIZE")
            .Prompt("DMA allocator memory pool size in bytes")
            .Default(4096);

        Imx9DmaAllocSect = this.Config<string>("IMX9_DMA_ALLOC_SECT")
            .Prompt("Section for DMA allocator memory pool, default is .bss")
            .Default(".bss");
    }
}

internal sealed class Imx9IMx9PeripheralSelectionMenu : Menu
{
    public enum DShotTimestampSource { Systime, Boardtime, None }
    public Config<bool> Imx9Edma { get; private set; } = null!;
    public Imx9UsdhcMenu Usdhc { get; private set; } = null!;
    public Imx9LpuartMenu Lpuart { get; private set; } = null!;
    public Config<bool> Imx9Flexspi { get; private set; } = null!;
    public Config<bool> Imx9FlexspiNor { get; private set; } = null!;
    public Config<bool> Imx9Flexio1Pwm { get; private set; } = null!;
    public Config<bool> Imx9Flexio2Pwm { get; private set; } = null!;
    public Config<int> Imx9Flexio1PwmNchannels { get; private set; } = null!;
    public Config<Hex> Imx9Flexio1PwmChannelPins { get; private set; } = null!;
    public Config<int> Imx9Flexio2PwmNchannels { get; private set; } = null!;
    public Config<Hex> Imx9Flexio2PwmChannelPins { get; private set; } = null!;
    public Config<bool> Imx9FlexioDshot { get; private set; } = null!;
    public Choice<DShotTimestampSource> SelectedDShotTimestampSource { get; private set; } = null!;
    public Config<bool> Imx9Flexio1Dshot { get; private set; } = null!;
    public Config<int> Imx9Flexio1DshotNchannels { get; private set; } = null!;
    public Config<int> Imx9Flexio1DshotTxTimer { get; private set; } = null!;
    public Config<Hex> Imx9Flexio1DshotChannelPins { get; private set; } = null!;
    public Config<bool> Imx9Flexio2Dshot { get; private set; } = null!;
    public Config<int> Imx9Flexio2DshotNchannels { get; private set; } = null!;
    public Config<Hex> Imx9Flexio2DshotChannelPins { get; private set; } = null!;
    public Config<int> Imx9Flexio2DshotTxTimer { get; private set; } = null!;
    public Config<bool> Imx9TpmPwm { get; private set; } = null!;
    public Config<bool> Imx9Tpm1Pwm { get; private set; } = null!;
    public Config<int> Imx9Tpm1PwmNchannels { get; private set; } = null!;
    public Config<Hex> Imx9Tpm1PwmChmux { get; private set; } = null!;
    public Config<bool> Imx9Tpm2Pwm { get; private set; } = null!;
    public Config<int> Imx9Tpm2PwmNchannels { get; private set; } = null!;
    public Config<Hex> Imx9Tpm2PwmChmux { get; private set; } = null!;
    public Config<bool> Imx9Tpm3Pwm { get; private set; } = null!;
    public Config<int> Imx9Tpm3PwmNchannels { get; private set; } = null!;
    public Config<Hex> Imx9Tpm3PwmChmux { get; private set; } = null!;
    public Config<bool> Imx9Tpm4Pwm { get; private set; } = null!;
    public Config<int> Imx9Tpm4PwmNchannels { get; private set; } = null!;
    public Config<Hex> Imx9Tpm4PwmChmux { get; private set; } = null!;
    public Config<bool> Imx9Tpm5Pwm { get; private set; } = null!;
    public Config<int> Imx9Tpm5PwmNchannels { get; private set; } = null!;
    public Config<Hex> Imx9Tpm5PwmChmux { get; private set; } = null!;
    public Config<bool> Imx9Tpm6Pwm { get; private set; } = null!;
    public Config<int> Imx9Tpm6PwmNchannels { get; private set; } = null!;
    public Config<Hex> Imx9Tpm6PwmChmux { get; private set; } = null!;
    public Config<bool> Imx9SarAdc { get; private set; } = null!;
    public Config<bool> Imx9Usbdev { get; private set; } = null!;
    public Config<bool> Imx9UsbdevUsbc1 { get; private set; } = null!;
    public Config<bool> Imx9UsbdevUsbc2 { get; private set; } = null!;
    public Imx9UsbDeviceControllerDriverDcdOptionsMenu UsbDeviceControllerDriverDcdOptions { get; private set; } = null!;
    public Config<bool> Imx9Enet { get; private set; } = null!;
    public Config<bool> Imx9GpioIrq { get; private set; } = null!;
    public Config<bool> Imx9Lpi2c { get; private set; } = null!;
    public Config<bool> Imx9Lpspi { get; private set; } = null!;
    public Config<bool> Imx9Mu { get; private set; } = null!;
    public Config<bool> Imx9Scmi { get; private set; } = null!;
    public Config<bool> Imx9ClkOverScmi { get; private set; } = null!;
    public Config<bool> Imx9IomuxOverScmi { get; private set; } = null!;
    public Imx9Lpi2cPeripheralsMenu Lpi2cPeripherals { get; private set; } = null!;
    public Imx9LpspiPeripheralsMenu LpspiPeripherals { get; private set; } = null!;
    public Imx9EDMAConfigurationMenu EDMAConfiguration { get; private set; } = null!;
    public Imx9Lpi2cConfigurationMenu Lpi2cConfiguration { get; private set; } = null!;
    public Imx9LpspiConfigurationMenu LpspiConfiguration { get; private set; } = null!;
    public Imx9EthernetConfigurationMenu EthernetConfiguration { get; private set; } = null!;
    public Config<bool> Imx9Flexcan { get; private set; } = null!;
    public Imx9FlexcanPeripheralsMenu FlexcanPeripherals { get; private set; } = null!;
    public Imx9Flexcan1ConfigurationMenu Flexcan1Configuration { get; private set; } = null!;
    public Imx9Flexcan2ConfigurationMenu Flexcan2Configuration { get; private set; } = null!;

    internal Imx9IMx9PeripheralSelectionMenu() : base("i.MX9 Peripheral Selection")
    {
        Imx9Edma = this.Config<bool>("IMX9_EDMA")
            .Prompt("eDMA")
            .Default(false);
        if (Symbols.Imx9Edma.Value)
        {
            Symbols.ArchDma.Value = true;
        }

        Usdhc = this.Add(new Imx9UsdhcMenu());

        Lpuart = this.Add(new Imx9LpuartMenu());

        Imx9Flexspi = this.Config<bool>("IMX9_FLEXSPI")
            .Prompt("ENABLE FLEXSPI interface")
            .Default(false);

        Imx9FlexspiNor = this.Config<bool>("IMX9_FLEXSPI_NOR")
            .Prompt("Enable NOR flash on FLEXSPI interface")
            .Default(false);
        if (Symbols.Imx9FlexspiNor.Value)
        {
            Symbols.Imx9Flexspi.Value = true;
        }

        if (Symbols.Pwm.Value)
        {
            Imx9Flexio1Pwm = this.Config<bool>("IMX9_FLEXIO1_PWM")
                .Prompt("Enable FLEXIO1 based PWM generation")
                .Default(false);
            if (Symbols.Imx9Flexio1Pwm.Value)
            {
                Symbols.Imx9FlexioPwm.Value = true;
            }
        }

        if (Symbols.Pwm.Value)
        {
            Imx9Flexio2Pwm = this.Config<bool>("IMX9_FLEXIO2_PWM")
                .Prompt("Enable FLEXIO2 based PWM generation")
                .Default(false);
            if (Symbols.Imx9Flexio2Pwm.Value)
            {
                Symbols.Imx9FlexioPwm.Value = true;
            }
        }

        if (Imx9Flexio1Pwm.Value)
        {
            Imx9Flexio1PwmNchannels = this.Config<int>("IMX9_FLEXIO1_PWM_NCHANNELS")
                .Prompt("Number of channels for FLEXIO1")
                .Default(4)
                .Range(static () => RuleValue.From("1"), static () => RuleValue.From("7"));
        }

        if (Imx9Flexio1Pwm.Value)
        {
            Imx9Flexio1PwmChannelPins = this.Config<Hex>("IMX9_FLEXIO1_PWM_CHANNEL_PINS")
                .Prompt("FlexIO outputs used for FLEXIO1 timers")
                .Default(static () => RuleValue.From("0x0000000007060504"));
        }

        if (Imx9Flexio2Pwm.Value)
        {
            Imx9Flexio2PwmNchannels = this.Config<int>("IMX9_FLEXIO2_PWM_NCHANNELS")
                .Prompt("Number of channels for FLEXIO2")
                .Default(1)
                .Range(static () => RuleValue.From("1"), static () => RuleValue.From("7"));
        }

        if (Imx9Flexio2Pwm.Value)
        {
            Imx9Flexio2PwmChannelPins = this.Config<Hex>("IMX9_FLEXIO2_PWM_CHANNEL_PINS")
                .Prompt("FlexIO outputs used for FLEXIO2 timers")
                .Default(static () => RuleValue.From("0x0000000000000000"));
        }

        Imx9FlexioDshot = this.Config<bool>("IMX9_FLEXIO_DSHOT")
            .Default(false);
        if (Symbols.Imx9FlexioDshot.Value)
        {
            Symbols.Dshot.Value = true;
        }

        if (Imx9FlexioDshot.Value)
        {
            SelectedDShotTimestampSource = this.Choice<DShotTimestampSource>(choice =>
            {
                choice.Prompt("DShot timestamp source");
                choice.Default(DShotTimestampSource.Systime);

                choice.Option(DShotTimestampSource.Systime, "IMX9_FLEXIO_DSHOT_TS_SYSTIME", "Use clock_systime")
                    .Help("Use clock_systime for dshot response timestamping");

                choice.Option(DShotTimestampSource.Boardtime, "IMX9_FLEXIO_DSHOT_TS_BOARDTIME", "Use board provided timestamping function")
                    .Help("Board-specific sources provide \"board_systime_timespec\"\nfunction, which is called to get timestamp. This can be used\ne.g. if some special time base is required for the timestamping.");

                choice.Option(DShotTimestampSource.None, "IMX9_FLEXIO_DSHOT_TS_NONE", "Timestamping disabled")
                    .Help("No timestamping, timestamps stay at 0");
            });
        }

        Imx9Flexio1Dshot = this.Config<bool>("IMX9_FLEXIO1_DSHOT")
            .Prompt("Enable FLEXIO1 based DShot")
            .Default(false);
        if (Symbols.Imx9Flexio1Dshot.Value)
        {
            Symbols.Imx9FlexioDshot.Value = true;
        }

        if (Imx9Flexio1Dshot.Value)
        {
            Imx9Flexio1DshotNchannels = this.Config<int>("IMX9_FLEXIO1_DSHOT_NCHANNELS")
                .Prompt("Number of channels for FLEXIO1 DShot")
                .Default(4)
                .Range(static () => RuleValue.From("1"), static () => RuleValue.From("8"));
        }

        if (Imx9Flexio1Dshot.Value)
        {
            Imx9Flexio1DshotTxTimer = this.Config<int>("IMX9_FLEXIO1_DSHOT_TX_TIMER")
                .Prompt("FlexIO timer to use for TX on all channels")
                .Default(6)
                .Range(static () => RuleValue.From("-1"), static () => RuleValue.From("7"))
                .Help("If set to -1, each DSHOT channel uses it's own individual timer.\nWhen set to timer 0-7, all the DSHOT TX channels use this common\ntimer to clock out the TX messages. This reduces interrupt load\nand synchronizes all the channels to send out messages simultaneously.");
        }

        if (Imx9Flexio1Dshot.Value)
        {
            Imx9Flexio1DshotChannelPins = this.Config<Hex>("IMX9_FLEXIO1_DSHOT_CHANNEL_PINS")
                .Prompt("FlexIO outputs used for FLEXIO1 DShot channels")
                .Default(static () => RuleValue.From("0x0000000007060504"))
                .Help("Packed pin-index array: one byte per channel, byte 0 is channel 0.");
        }

        Imx9Flexio2Dshot = this.Config<bool>("IMX9_FLEXIO2_DSHOT")
            .Prompt("Enable FLEXIO2 based DShot")
            .Default(false);
        if (Symbols.Imx9Flexio2Dshot.Value)
        {
            Symbols.Imx9FlexioDshot.Value = true;
        }

        if (Imx9Flexio2Dshot.Value)
        {
            Imx9Flexio2DshotNchannels = this.Config<int>("IMX9_FLEXIO2_DSHOT_NCHANNELS")
                .Prompt("Number of channels for FLEXIO2 DShot")
                .Default(8)
                .Range(static () => RuleValue.From("1"), static () => RuleValue.From("8"));
        }

        if (Imx9Flexio2Dshot.Value)
        {
            Imx9Flexio2DshotChannelPins = this.Config<Hex>("IMX9_FLEXIO2_DSHOT_CHANNEL_PINS")
                .Prompt("FlexIO outputs used for FLEXIO2 DShot channels")
                .Default(static () => RuleValue.From("0x0000000007060504"))
                .Help("Packed pin-index array: one byte per channel, byte 0 is channel 0.");
        }

        if (Imx9Flexio2Dshot.Value)
        {
            Imx9Flexio2DshotTxTimer = this.Config<int>("IMX9_FLEXIO2_DSHOT_TX_TIMER")
                .Prompt("FlexIO timer to use for TX on all channels")
                .Default(6)
                .Range(static () => RuleValue.From("-1"), static () => RuleValue.From("7"))
                .Help("If set to -1, each DSHOT channel uses it's own individual timer.\nWhen set to timer 0-7, all the DSHOT TX channels use this common\ntimer to clock out the TX messages. This reduces interrupt load\nand synchronizes all the channels to send out messages simultaneously.");
        }

        Imx9TpmPwm = this.Config<bool>("IMX9_TPM_PWM")
            .Default(false);

        if (Symbols.Pwm.Value)
        {
            Imx9Tpm1Pwm = this.Config<bool>("IMX9_TPM1_PWM")
                .Prompt("Enable TPM1 based PWM generation")
                .Default(false);
            if (Symbols.Imx9Tpm1Pwm.Value)
            {
                Symbols.Imx9TpmPwm.Value = true;
            }
        }

        if (Imx9Tpm1Pwm.Value)
        {
            Imx9Tpm1PwmNchannels = this.Config<int>("IMX9_TPM1_PWM_NCHANNELS")
                .Prompt("Number of channels for TPM1")
                .Default(1);
        }

        if (Imx9Tpm1Pwm.Value)
        {
            Imx9Tpm1PwmChmux = this.Config<Hex>("IMX9_TPM1_PWM_CHMUX")
                .Prompt("Channel mux for TPM1")
                .Default(static () => RuleValue.From("0x03020100"));
        }

        if (Symbols.Pwm.Value)
        {
            Imx9Tpm2Pwm = this.Config<bool>("IMX9_TPM2_PWM")
                .Prompt("Enable TPM2 based PWM generation")
                .Default(false);
            if (Symbols.Imx9Tpm2Pwm.Value)
            {
                Symbols.Imx9TpmPwm.Value = true;
            }
        }

        if (Imx9Tpm2Pwm.Value)
        {
            Imx9Tpm2PwmNchannels = this.Config<int>("IMX9_TPM2_PWM_NCHANNELS")
                .Prompt("Number of channels for TPM2")
                .Default(1);
        }

        if (Imx9Tpm2Pwm.Value)
        {
            Imx9Tpm2PwmChmux = this.Config<Hex>("IMX9_TPM2_PWM_CHMUX")
                .Prompt("Channel mux for TPM2")
                .Default(static () => RuleValue.From("0x03020100"));
        }

        if (Symbols.Pwm.Value)
        {
            Imx9Tpm3Pwm = this.Config<bool>("IMX9_TPM3_PWM")
                .Prompt("Enable TPM3 based PWM generation")
                .Default(false);
            if (Symbols.Imx9Tpm3Pwm.Value)
            {
                Symbols.Imx9TpmPwm.Value = true;
            }
        }

        if (Imx9Tpm3Pwm.Value)
        {
            Imx9Tpm3PwmNchannels = this.Config<int>("IMX9_TPM3_PWM_NCHANNELS")
                .Prompt("Number of channels for TPM3")
                .Default(1);
        }

        if (Imx9Tpm3Pwm.Value)
        {
            Imx9Tpm3PwmChmux = this.Config<Hex>("IMX9_TPM3_PWM_CHMUX")
                .Prompt("Channel mux for TPM3")
                .Default(static () => RuleValue.From("0x03020100"));
        }

        if (Symbols.Pwm.Value)
        {
            Imx9Tpm4Pwm = this.Config<bool>("IMX9_TPM4_PWM")
                .Prompt("Enable TPM4 based PWM generation")
                .Default(false);
            if (Symbols.Imx9Tpm4Pwm.Value)
            {
                Symbols.Imx9TpmPwm.Value = true;
            }
        }

        if (Imx9Tpm4Pwm.Value)
        {
            Imx9Tpm4PwmNchannels = this.Config<int>("IMX9_TPM4_PWM_NCHANNELS")
                .Prompt("Number of channels for TPM4")
                .Default(1);
        }

        if (Imx9Tpm4Pwm.Value)
        {
            Imx9Tpm4PwmChmux = this.Config<Hex>("IMX9_TPM4_PWM_CHMUX")
                .Prompt("Channel mux for TPM4")
                .Default(static () => RuleValue.From("0x03020100"));
        }

        if (Symbols.Pwm.Value)
        {
            Imx9Tpm5Pwm = this.Config<bool>("IMX9_TPM5_PWM")
                .Prompt("Enable TPM5 based PWM generation")
                .Default(false);
            if (Symbols.Imx9Tpm5Pwm.Value)
            {
                Symbols.Imx9TpmPwm.Value = true;
            }
        }

        if (Imx9Tpm5Pwm.Value)
        {
            Imx9Tpm5PwmNchannels = this.Config<int>("IMX9_TPM5_PWM_NCHANNELS")
                .Prompt("Number of channels for TPM5")
                .Default(1);
        }

        if (Imx9Tpm5Pwm.Value)
        {
            Imx9Tpm5PwmChmux = this.Config<Hex>("IMX9_TPM5_PWM_CHMUX")
                .Prompt("Channel mux for TPM5")
                .Default(static () => RuleValue.From("0x03020100"));
        }

        if (Symbols.Pwm.Value)
        {
            Imx9Tpm6Pwm = this.Config<bool>("IMX9_TPM6_PWM")
                .Prompt("Enable TPM6 based PWM generation")
                .Default(false);
            if (Symbols.Imx9Tpm6Pwm.Value)
            {
                Symbols.Imx9TpmPwm.Value = true;
            }
        }

        if (Imx9Tpm6Pwm.Value)
        {
            Imx9Tpm6PwmNchannels = this.Config<int>("IMX9_TPM6_PWM_NCHANNELS")
                .Prompt("Number of channels for TPM6")
                .Default(1);
        }

        if (Imx9Tpm6Pwm.Value)
        {
            Imx9Tpm6PwmChmux = this.Config<Hex>("IMX9_TPM6_PWM_CHMUX")
                .Prompt("Channel mux for TPM6")
                .Default(static () => RuleValue.From("0x03020100"));
        }

        if (Symbols.ArchChipImx93.Value)
        {
            Imx9SarAdc = this.Config<bool>("IMX9_SAR_ADC")
                .Prompt("i.MX9 SAR ADC")
                .Default(false);
        }

        Imx9Usbdev = this.Config<bool>("IMX9_USBDEV")
            .Default(false);
        if (Symbols.Imx9Usbdev.Value)
        {
            Symbols.Usbdev.Value = true;
        }

        Imx9UsbdevUsbc1 = this.Config<bool>("IMX9_USBDEV_USBC1")
            .Prompt("USB Device using controller 1")
            .Default(false);
        if (Symbols.Imx9UsbdevUsbc1.Value)
        {
            Symbols.Imx9Usbdev.Value = true;
        }

        if (!Imx9UsbdevUsbc1.Value)
        {
            Imx9UsbdevUsbc2 = this.Config<bool>("IMX9_USBDEV_USBC2")
                .Prompt("USB Device using controller 2")
                .Default(false);
            if (Symbols.Imx9UsbdevUsbc2.Value)
            {
                Symbols.Imx9Usbdev.Value = true;
            }
        }

        if (Imx9Usbdev.Value)
        {
            UsbDeviceControllerDriverDcdOptions = this.Add(new Imx9UsbDeviceControllerDriverDcdOptionsMenu());
        }

        Imx9Enet = this.Config<bool>("IMX9_ENET")
            .Prompt("Ethernet")
            .Default(false);
        if (Symbols.Imx9Enet.Value)
        {
            Symbols.ArchHavePhy.Value = true;
            Symbols.ArchHaveNetdevStatistics.Value = true;
        }

        Imx9GpioIrq = this.Config<bool>("IMX9_GPIO_IRQ")
            .Prompt("GPIO Interrupt Support")
            .Default(false);

        Imx9Lpi2c = this.Config<bool>("IMX9_LPI2C")
            .Prompt("LPI2C support")
            .Default(false);

        Imx9Lpspi = this.Config<bool>("IMX9_LPSPI")
            .Prompt("LPSPI support")
            .Default(false);

        if (Symbols.Imx9HaveMu.Value)
        {
            Imx9Mu = this.Config<bool>("IMX9_MU")
                .Prompt("Mailbox support")
                .Default(true);
        }

        if (Imx9Mu.Value)
        {
            Imx9Scmi = this.Config<bool>("IMX9_SCMI")
                .Prompt("SCMI Interface")
                .Default(true);
        }

        if (Imx9Scmi.Value)
        {
            Imx9ClkOverScmi = this.Config<bool>("IMX9_CLK_OVER_SCMI")
                .Prompt("Configure CLK over SCMI")
                .Default(true);

            Imx9IomuxOverScmi = this.Config<bool>("IMX9_IOMUX_OVER_SCMI")
                .Prompt("Configure IOMUX over SCMI")
                .Default(true);
        }

        Lpi2cPeripherals = this.Add(new Imx9Lpi2cPeripheralsMenu());

        LpspiPeripherals = this.Add(new Imx9LpspiPeripheralsMenu());

        if (Imx9Edma.Value)
        {
            EDMAConfiguration = this.Add(new Imx9EDMAConfigurationMenu());
        }

        if (Imx9Lpi2c.Value)
        {
            Lpi2cConfiguration = this.Add(new Imx9Lpi2cConfigurationMenu());
        }

        if (Imx9Lpspi.Value)
        {
            LpspiConfiguration = this.Add(new Imx9LpspiConfigurationMenu());
        }

        if (Imx9Enet.Value)
        {
            EthernetConfiguration = this.Add(new Imx9EthernetConfigurationMenu());
        }

        Imx9Flexcan = this.Config<bool>("IMX9_FLEXCAN")
            .Default(false);
        if (Symbols.Imx9Flexcan.Value)
        {
            Symbols.ArchHaveCanErrors.Value = true;
            Symbols.ArchHaveNetdevStatistics.Value = true;
            Symbols.Can.Value = true;
            Symbols.NetCan.Value = true;
            Symbols.NetCanHaveCanfd.Value = true;
            Symbols.NetCanHaveTxDeadline.Value = true;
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
    }
}

internal sealed class Imx9UsdhcMenu : Menu
{
    public Config<bool> Imx9Usdhc { get; private set; } = null!;
    public Config<bool> Imx9Usdhc1 { get; private set; } = null!;
    public Config<bool> Imx9Usdhc2 { get; private set; } = null!;
    public Imx9UsdhcConfigurationMenu UsdhcConfiguration { get; private set; } = null!;

    internal Imx9UsdhcMenu() : base("USDHC")
    {
        Imx9Usdhc = this.Config<bool>("IMX9_USDHC")
            .Default(false);
        if (Symbols.Imx9Usdhc.Value)
        {
            Symbols.ArchHaveSdioPreflight.Value = true;
        }

        Imx9Usdhc1 = this.Config<bool>("IMX9_USDHC1")
            .Prompt("USDHC1")
            .Default(false)
            .Help("Support USDHC host controller 1");
        if (Symbols.Imx9Usdhc1.Value)
        {
            Symbols.ArchHaveSdio.Value = true;
            Symbols.Imx9Usdhc.Value = true;
        }

        Imx9Usdhc2 = this.Config<bool>("IMX9_USDHC2")
            .Prompt("USDHC2")
            .Default(false)
            .Help("Support USDHC host controller 2");
        if (Symbols.Imx9Usdhc2.Value)
        {
            Symbols.ArchHaveSdio.Value = true;
            Symbols.Imx9Usdhc.Value = true;
        }

        if (Imx9Usdhc.Value)
        {
            UsdhcConfiguration = this.Add(new Imx9UsdhcConfigurationMenu());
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

internal sealed class Imx9UsbDeviceControllerDriverDcdOptionsMenu : Menu
{
    public Config<bool> Imx9UsbdevNovbus { get; private set; } = null!;
    public Config<bool> Imx9UsbdevFrameInterrupt { get; private set; } = null!;
    public Config<bool> Imx9UsbdevRegdebug { get; private set; } = null!;

    internal Imx9UsbDeviceControllerDriverDcdOptionsMenu() : base("USB device controller driver (DCD) options")
    {
        Imx9UsbdevNovbus = this.Config<bool>("IMX9_USBDEV_NOVBUS")
            .Prompt("No USB VBUS sensing")
            .Default(false);

        Imx9UsbdevFrameInterrupt = this.Config<bool>("IMX9_USBDEV_FRAME_INTERRUPT")
            .Prompt("USB frame interrupt")
            .Default(false)
            .Help("Handle USB Start-Of-Frame events.  Enable reading SOF from interrupt\nhandler vs. simply reading on demand. Probably a bad idea... Unless\nthere is some issue with sampling the SOF from hardware asynchronously.");

        if (Symbols.DebugUsbInfo.Value)
        {
            Imx9UsbdevRegdebug = this.Config<bool>("IMX9_USBDEV_REGDEBUG")
                .Prompt("Register level debug")
                .Default(false)
                .Help("Output detailed register-level USB device debug information.  Requires\nalso CONFIG_DEBUG_USB_INFO.");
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
    public Config<int> Imx9Lpi2c5Filtscl { get; private set; } = null!;
    public Config<int> Imx9Lpi2c5Filtsda { get; private set; } = null!;
    public Config<bool> Imx9Lpi2c6 { get; private set; } = null!;
    public Config<int> Imx9Lpi2c6Busyidle { get; private set; } = null!;
    public Config<int> Imx9Lpi2c6Filtscl { get; private set; } = null!;
    public Config<int> Imx9Lpi2c6Filtsda { get; private set; } = null!;
    public Config<bool> Imx9Lpi2c7 { get; private set; } = null!;
    public Config<int> Imx9Lpi2c7Busyidle { get; private set; } = null!;
    public Config<int> Imx9Lpi2c7Filtscl { get; private set; } = null!;
    public Config<int> Imx9Lpi2c7Filtsda { get; private set; } = null!;
    public Config<bool> Imx9Lpi2c8 { get; private set; } = null!;
    public Config<int> Imx9Lpi2c8Busyidle { get; private set; } = null!;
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

internal sealed class Imx9EDMAConfigurationMenu : Menu
{
    public Config<int> Imx9EdmaNtcd { get; private set; } = null!;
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
                .Help("This option sets the number of mesg that can be in a transfer.\nIt is used to allocate space for the 16 bit LPI2C commands\nthat will be DMA-ed to the LPI2C device.");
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
    public Config<int> Imx9LpspiDmaBufferSize { get; private set; } = null!;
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

        if (Imx9LpspiDma.Value)
        {
            Imx9LpspiDmaBufferSize = this.Config<int>("IMX9_LPSPI_DMA_BUFFER_SIZE")
                .Prompt("LPSPI DMA buffer size")
                .Default(4096)
                .Help("Set the LPSPI driver DMA buffer size.");
        }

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

internal sealed class Imx9EthernetConfigurationMenu : Menu
{
    public enum IMx9Enet1InterfaceType { Rmii, Rgmii }
    public enum SelectEnet1PhyLinkDuplexMode { Fd, Hd }
    public enum SelectEnet1PhyLinkSpeed { Value10mbps, Value100mbps, Value1000mbps }
    public Config<bool> Imx9Enet1 { get; private set; } = null!;
    public Config<int> Imx9EnetNrxbuffers { get; private set; } = null!;
    public Config<int> Imx9EnetNtxbuffers { get; private set; } = null!;
    public Config<bool> Imx9EnetUseOtpMac { get; private set; } = null!;
    public Config<bool> Imx9EnetHpwork { get; private set; } = null!;
    public Config<bool> Imx9EnetPhyinit { get; private set; } = null!;
    public Config<Hex> Imx9Enet1OtpMacAddr { get; private set; } = null!;
    public Config<bool> Imx9Enet1Promiscuous { get; private set; } = null!;
    public Choice<IMx9Enet1InterfaceType> SelectedIMx9Enet1InterfaceType { get; private set; } = null!;
    public Config<bool> Imx9Enet1RgmiiId { get; private set; } = null!;
    public Config<bool> Imx9Enet1TxClockIsInput { get; private set; } = null!;
    public Config<bool> Imx9Enet1PhyAutoneg { get; private set; } = null!;
    public Choice<SelectEnet1PhyLinkDuplexMode> SelectedSelectEnet1PhyLinkDuplexMode { get; private set; } = null!;
    public Choice<SelectEnet1PhyLinkSpeed> SelectedSelectEnet1PhyLinkSpeed { get; private set; } = null!;
    public Config<bool> Imx9Enet1PhyForceSpeed { get; private set; } = null!;

    internal Imx9EthernetConfigurationMenu() : base("Ethernet Configuration")
    {
        if (Symbols.Imx9Enet.Value)
        {
            Imx9Enet1 = this.Config<bool>("IMX9_ENET1")
                .Prompt("Ethernet MAC (non-QoS)")
                .Default(true);
        }

        Imx9EnetNrxbuffers = this.Config<int>("IMX9_ENET_NRXBUFFERS")
            .Prompt("Number of Rx buffers")
            .Default(6);

        Imx9EnetNtxbuffers = this.Config<int>("IMX9_ENET_NTXBUFFERS")
            .Prompt("Number of Tx buffers")
            .Default(2);

        if (Symbols.Imx9Enet.Value)
        {
            Imx9EnetUseOtpMac = this.Config<bool>("IMX9_ENET_USE_OTP_MAC")
                .Prompt("Use MAC address from OCOTP")
                .Default(false);
        }

        if (Symbols.Imx9Enet.Value)
        {
            if (Symbols.SchedHpwork.Value)
            {
                Imx9EnetHpwork = this.Config<bool>("IMX9_ENET_HPWORK")
                    .Prompt("Use high priority work queue for ethernet")
                    .Default(false)
                    .Help("Use high-priority work-queue for ethernet packet handling.\nEnable if low-latency ethernet packet handling is required.");
            }
        }

        Imx9EnetPhyinit = this.Config<bool>("IMX9_ENET_PHYINIT")
            .Prompt("Board-specific PHY Initialization for ENET")
            .Default(false)
            .Help("Some boards require specialized initialization of the PHY before it\ncan be used.  This may include such things as configuring GPIOs,\nresetting the PHY, etc.  If CONFIG_IMX9_ENET_PHYINIT is defined in\nthe configuration then the board specific logic must provide\nimx9_phy_boardinitialize();  The i.MX9 ENET driver will call this\nfunction one time before it first uses the PHY.");

        if (Imx9EnetUseOtpMac.Value)
        {
            Imx9Enet1OtpMacAddr = this.Config<Hex>("IMX9_ENET1_OTP_MAC_ADDR")
                .Prompt("MAC address offset in OCOTP")
                .Default(static () => RuleValue.From("0x4ec"));
        }

        if (Imx9Enet1.Value)
        {
            Imx9Enet1Promiscuous = this.Config<bool>("IMX9_ENET1_PROMISCUOUS")
                .Prompt("Set promiscuous mode")
                .Default(false);
        }

        if (Imx9Enet1.Value)
        {
            SelectedIMx9Enet1InterfaceType = this.Choice<IMx9Enet1InterfaceType>(choice =>
            {
                choice.Prompt("i.MX9 ENET1 interface type");
                choice.Default(IMx9Enet1InterfaceType.Rmii);

                choice.Option(IMx9Enet1InterfaceType.Rmii, "IMX9_ENET1_RMII", "RMII");

                choice.Option(IMx9Enet1InterfaceType.Rgmii, "IMX9_ENET1_RGMII", "RGMII");
            });
        }

        if (SelectedIMx9Enet1InterfaceType.Is(IMx9Enet1InterfaceType.Rgmii))
        {
            if (SelectedIMx9Enet1InterfaceType.Is(IMx9Enet1InterfaceType.Rgmii))
            {
                Imx9Enet1RgmiiId = this.Config<bool>("IMX9_ENET1_RGMII_ID")
                    .Prompt("Enable the PHY internal delay on both TX & RX signals")
                    .Default(false)
                    .Help("In RGMII-ID mode, the PHY introduces an internal delay eliminating\nthe need for a timing skew between the data and clock signals otherwise\ngenerated by the PCB design. This is currently only implemented for the\nRTL8211F chip; enabling or disabling it on any other PHYs will not make\nany difference.");
            }
        }

        Imx9Enet1TxClockIsInput = this.Config<bool>("IMX9_ENET1_TX_CLOCK_IS_INPUT")
            .Prompt("ENET1 TX clock is input")
            .Default(true, when: () => SelectedIMx9Enet1InterfaceType.Is(IMx9Enet1InterfaceType.Rmii))
            .Default(false, when: () => SelectedIMx9Enet1InterfaceType.Is(IMx9Enet1InterfaceType.Rgmii))
            .Help("The ethernet TX clock can be either driven by the PHY, in\nwhich case it is input to the MAC. Or it can be driven by\nthe MAC, in which case it is output. Typical configuration is\ninput for RMII and output for RGMII.");

        Imx9Enet1PhyAutoneg = this.Config<bool>("IMX9_ENET1_PHY_AUTONEG")
            .Prompt("ENET1 PHY autonegotiation enable")
            .Default(true)
            .Help("Enable PHY autonegotiation. If set to n, configure the speed\nand duplex mode manually. Note that only disabling this doesn't\ndisable the autonegotiation completely; it just sets the MAC\nspeed and duplex, and disables autonegotiation advertisement\nfor other than the configured mode. To disable autonegotiation\ncompletely, also set the FORCE_SPEED flag.");

        if (!Imx9Enet1PhyAutoneg.Value)
        {
            SelectedSelectEnet1PhyLinkDuplexMode = this.Choice<SelectEnet1PhyLinkDuplexMode>(choice =>
            {
                choice.Prompt("Select ENET1 PHY link duplex mode");
                choice.Default(SelectEnet1PhyLinkDuplexMode.Fd);

                choice.Option(SelectEnet1PhyLinkDuplexMode.Fd, "IMX9_ENET1_PHY_FD", "Full Duplex");

                choice.Option(SelectEnet1PhyLinkDuplexMode.Hd, "IMX9_ENET1_PHY_HD", "Half Duplex");
            });
        }

        if (!Imx9Enet1PhyAutoneg.Value)
        {
            SelectedSelectEnet1PhyLinkSpeed = this.Choice<SelectEnet1PhyLinkSpeed>(choice =>
            {
                choice.Prompt("Select ENET1 PHY link speed");
                choice.Default(SelectEnet1PhyLinkSpeed.Value100mbps, when: () => SelectedIMx9Enet1InterfaceType.Is(IMx9Enet1InterfaceType.Rmii));
                choice.Default(SelectEnet1PhyLinkSpeed.Value1000mbps, when: () => SelectedIMx9Enet1InterfaceType.Is(IMx9Enet1InterfaceType.Rgmii));

                choice.Option(SelectEnet1PhyLinkSpeed.Value10mbps, "IMX9_ENET1_PHY_10MBPS", "10 MBPS");

                choice.Option(SelectEnet1PhyLinkSpeed.Value100mbps, "IMX9_ENET1_PHY_100MBPS", "100 MBPS");

                if (SelectedIMx9Enet1InterfaceType.Is(IMx9Enet1InterfaceType.Rgmii))
                {
                    choice.Option(SelectEnet1PhyLinkSpeed.Value1000mbps, "IMX9_ENET1_PHY_1000MBPS", "1000 MBPS");
                }
            });
        }

        if (!Imx9Enet1PhyAutoneg.Value)
        {
            Imx9Enet1PhyForceSpeed = this.Config<bool>("IMX9_ENET1_PHY_FORCE_SPEED")
                .Prompt("Disable PHY autonegotiation and force speed and duplex")
                .Default(false)
                .Help("This disables PHY autonegotiation completely. Note that\nif the link partner has got autonegotiation enabled, the\nduplex mode is not auto-detected by the link partner. Only\nenable if you really know what you are doing!");
        }
    }
}

internal sealed class Imx9FlexcanPeripheralsMenu : Menu
{
    public Config<bool> Imx9Flexcan1 { get; private set; } = null!;
    public Config<bool> Imx9Flexcan2 { get; private set; } = null!;
    public Config<int> Imx9FlexcanTxmb { get; private set; } = null!;
    public Config<int> Imx9FlexcanRxmb { get; private set; } = null!;

    internal Imx9FlexcanPeripheralsMenu() : base("FLEXCAN Peripherals")
    {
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

        if (Imx9Flexcan1.Value || Imx9Flexcan2.Value)
        {
            Imx9FlexcanTxmb = this.Config<int>("IMX9_FLEXCAN_TXMB")
                .Prompt("Number of TX message buffers")
                .Default(4)
                .Help("This defines number of TX messages buffers. Please note that\nmaximum number of all message buffers is 13 (one MB has to\nbe reserved for chip errata ERR005829).");

            Imx9FlexcanRxmb = this.Config<int>("IMX9_FLEXCAN_RXMB")
                .Prompt("Number of RX message buffers")
                .Default(16)
                .Help("This defines number of RX messages buffers. Please note that\nmaximum number of all message buffers is 13 (one MB has to\nbe reserved for chip errata ERR005829).");
        }
    }
}

internal sealed class Imx9Flexcan1ConfigurationMenu : Menu
{
    public Config<int> Imx9Flexcan1Bitrate { get; private set; } = null!;
    public Config<int> Imx9Flexcan1Samplep { get; private set; } = null!;
    public Config<int> Imx9Flexcan1ArbiBitrate { get; private set; } = null!;
    public Config<int> Imx9Flexcan1ArbiSamplep { get; private set; } = null!;
    public Config<int> Imx9Flexcan1DataBitrate { get; private set; } = null!;
    public Config<int> Imx9Flexcan1DataSamplep { get; private set; } = null!;
    public Config<bool> Imx9Flexcan1Srxdis { get; private set; } = null!;

    internal Imx9Flexcan1ConfigurationMenu() : base("FLEXCAN1 Configuration")
    {
        if (!Symbols.NetCanCanfd.Value)
        {
            Imx9Flexcan1Bitrate = this.Config<int>("IMX9_FLEXCAN1_BITRATE")
                .Prompt("CAN bitrate")
                .Default(1000000);
        }

        if (!Symbols.NetCanCanfd.Value)
        {
            Imx9Flexcan1Samplep = this.Config<int>("IMX9_FLEXCAN1_SAMPLEP")
                .Prompt("CAN sample point")
                .Default(75);
        }

        if (Symbols.NetCanCanfd.Value)
        {
            Imx9Flexcan1ArbiBitrate = this.Config<int>("IMX9_FLEXCAN1_ARBI_BITRATE")
                .Prompt("CAN FD Arbitration phase bitrate")
                .Default(1000000);
        }

        if (Symbols.NetCanCanfd.Value)
        {
            Imx9Flexcan1ArbiSamplep = this.Config<int>("IMX9_FLEXCAN1_ARBI_SAMPLEP")
                .Prompt("CAN FD Arbitration phase sample point")
                .Default(75);
        }

        if (Symbols.NetCanCanfd.Value)
        {
            Imx9Flexcan1DataBitrate = this.Config<int>("IMX9_FLEXCAN1_DATA_BITRATE")
                .Prompt("CAN FD Data phase bitrate")
                .Default(4000000);
        }

        if (Symbols.NetCanCanfd.Value)
        {
            Imx9Flexcan1DataSamplep = this.Config<int>("IMX9_FLEXCAN1_DATA_SAMPLEP")
                .Prompt("CAN FD Data phase sample point")
                .Default(75);
        }

        Imx9Flexcan1Srxdis = this.Config<bool>("IMX9_FLEXCAN1_SRXDIS")
            .Prompt("CAN1 Self reception disable")
            .Default(false)
            .Help("Configure this y if you want that CAN1 doesn't receive the\nframes which it sent itself");
    }
}

internal sealed class Imx9Flexcan2ConfigurationMenu : Menu
{
    public Config<int> Imx9Flexcan2Bitrate { get; private set; } = null!;
    public Config<int> Imx9Flexcan2Samplep { get; private set; } = null!;
    public Config<int> Imx9Flexcan2ArbiBitrate { get; private set; } = null!;
    public Config<int> Imx9Flexcan2ArbiSamplep { get; private set; } = null!;
    public Config<int> Imx9Flexcan2DataBitrate { get; private set; } = null!;
    public Config<int> Imx9Flexcan2DataSamplep { get; private set; } = null!;
    public Config<bool> Imx9Flexcan2Srxdis { get; private set; } = null!;

    internal Imx9Flexcan2ConfigurationMenu() : base("FLEXCAN2 Configuration")
    {
        if (!Symbols.NetCanCanfd.Value)
        {
            Imx9Flexcan2Bitrate = this.Config<int>("IMX9_FLEXCAN2_BITRATE")
                .Prompt("CAN bitrate")
                .Default(1000000);
        }

        if (!Symbols.NetCanCanfd.Value)
        {
            Imx9Flexcan2Samplep = this.Config<int>("IMX9_FLEXCAN2_SAMPLEP")
                .Prompt("CAN sample point")
                .Default(75);
        }

        if (Symbols.NetCanCanfd.Value)
        {
            Imx9Flexcan2ArbiBitrate = this.Config<int>("IMX9_FLEXCAN2_ARBI_BITRATE")
                .Prompt("CAN FD Arbitration phase bitrate")
                .Default(1000000);
        }

        if (Symbols.NetCanCanfd.Value)
        {
            Imx9Flexcan2ArbiSamplep = this.Config<int>("IMX9_FLEXCAN2_ARBI_SAMPLEP")
                .Prompt("CAN FD Arbitration phase sample point")
                .Default(75);
        }

        if (Symbols.NetCanCanfd.Value)
        {
            Imx9Flexcan2DataBitrate = this.Config<int>("IMX9_FLEXCAN2_DATA_BITRATE")
                .Prompt("CAN FD Data phase bitrate")
                .Default(4000000);
        }

        if (Symbols.NetCanCanfd.Value)
        {
            Imx9Flexcan2DataSamplep = this.Config<int>("IMX9_FLEXCAN2_DATA_SAMPLEP")
                .Prompt("CAN FD Data phase sample point")
                .Default(75);
        }

        Imx9Flexcan2Srxdis = this.Config<bool>("IMX9_FLEXCAN2_SRXDIS")
            .Prompt("CAN2 Self reception disable")
            .Default(false)
            .Help("Configure this y if you want that CAN2 doesn't receive the\nframes which it sent itself");
    }
}

internal sealed class Imx9UsdhcConfigurationMenu : Menu
{
    public enum BusWidthForUsdhc1 { Only, D4, D8 }
    public enum BusWidthForUsdhc2 { Only, D4 }
    public Config<bool> Imx9UsdhcDma { get; private set; } = null!;
    public Choice<BusWidthForUsdhc1> SelectedBusWidthForUsdhc1 { get; private set; } = null!;
    public Config<bool> Imx9Usdhc1InvertCd { get; private set; } = null!;
    public Choice<BusWidthForUsdhc2> SelectedBusWidthForUsdhc2 { get; private set; } = null!;
    public Config<bool> Imx9Usdhc2InvertCd { get; private set; } = null!;

    internal Imx9UsdhcConfigurationMenu() : base("USDHC Configuration")
    {
        Imx9UsdhcDma = this.Config<bool>("IMX9_USDHC_DMA")
            .Prompt("Support DMA data transfers")
            .Default(true)
            .Help("Support DMA data transfers.\nEnable SD card DMA data transfers.  This is marginally optional.\nFor most usages, SD accesses will cause data overruns if used without\nDMA.");
        if (Symbols.Imx9UsdhcDma.Value)
        {
            Symbols.SdioDma.Value = true;
        }

        if (Symbols.Imx9Usdhc1.Value)
        {
            SelectedBusWidthForUsdhc1 = this.Choice<BusWidthForUsdhc1>(choice =>
            {
                choice.Prompt("Bus width for USDHC1");
                choice.Default(BusWidthForUsdhc1.Only);

                choice.Option(BusWidthForUsdhc1.Only, "IMX9_USDHC1_WIDTH_D1_ONLY", "One bit");

                choice.Option(BusWidthForUsdhc1.D4, "IMX9_USDHC1_WIDTH_D1_D4", "Four bit");

                choice.Option(BusWidthForUsdhc1.D8, "IMX9_USDHC1_WIDTH_D1_D8", "Eight bit");
            });
        }

        if (Symbols.Imx9Usdhc1.Value)
        {
            Imx9Usdhc1InvertCd = this.Config<bool>("IMX9_USDHC1_INVERT_CD")
                .Prompt("Invert the USDHC1 CD")
                .Default(false)
                .Help("If the board defines PIN_USDHC1_CD the CD_B input to the USDHC it is\nassumed to be active low. Selecting IMX9_USDHC1_INVERT_CD will make it\nactive high.\n\nIf the board defines PIN_USDHC1_CD_GPIO it is assumed to be active low.\nSelecting IMX9_USDHC1_INVERT_CD will make it active high.");
        }

        if (Symbols.Imx9Usdhc2.Value)
        {
            SelectedBusWidthForUsdhc2 = this.Choice<BusWidthForUsdhc2>(choice =>
            {
                choice.Prompt("Bus width for USDHC2");
                choice.Default(BusWidthForUsdhc2.D4);
                choice.Help("USDHC2 supports up to 4-bit data width only according to chip\nspec. No 8-bit option is provided.");

                choice.Option(BusWidthForUsdhc2.Only, "IMX9_USDHC2_WIDTH_D1_ONLY", "One bit");

                choice.Option(BusWidthForUsdhc2.D4, "IMX9_USDHC2_WIDTH_D1_D4", "Four bit");
            });
        }

        if (Symbols.Imx9Usdhc2.Value)
        {
            Imx9Usdhc2InvertCd = this.Config<bool>("IMX9_USDHC2_INVERT_CD")
                .Prompt("Invert the USDHC2 CD")
                .Default(false)
                .Help("If the board defines PIN_USDHC2_CD the CD_B input to the USDHC it is\nassumed to be active low. Selecting IMX9_USDHC_INVERT_CD will make it\nactive high.\n\nIf the board defines PIN_USDHC2_CD_GPIO it is assumed to be active low.\nSelecting IMX9_USDHC2_INVERT_CD will make it active high.");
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
