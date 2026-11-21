using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Arch.Arm.Src.Imxrt;

internal sealed class ImxrtMenu : Menu
{
    public enum IMxRtChipSelection { Mimxrt1021cag4a, Mimxrt1021caf4a, Mimxrt1021daf5a, Mimxrt1021dag5a, Mimxrt1051dvl6a, Mimxrt1051cvl5a, Mimxrt1052dvl6a, Mimxrt1052cvl5a, Mimxrt1061dvl6a, Mimxrt1061cvl5a, Mimxrt1062dvl6a, Mimxrt1062cvl5a, Mimxrt1064dvl6a, Mimxrt1064cvl5a, Mimxrt1176dvmaa }
    public Choice<IMxRtChipSelection> SelectedIMxRtChipSelection { get; private set; } = null!;
    public Config<bool> ArchFamilyMimxrt1021d { get; private set; } = null!;
    public Config<bool> ArchFamilyMimxrt1021c { get; private set; } = null!;
    public Config<bool> ArchFamilyIMXRT102x { get; private set; } = null!;
    public Config<bool> ArchFamilyMIMXRT105xDVL6A { get; private set; } = null!;
    public Config<bool> ArchFamilyMIMXRT105xCVL5A { get; private set; } = null!;
    public Config<bool> ArchFamilyIMXRT105x { get; private set; } = null!;
    public Config<bool> ArchFamilyMXRT106xDVL6A { get; private set; } = null!;
    public Config<bool> ArchFamilyMIMXRT106xCVL5A { get; private set; } = null!;
    public Config<bool> ArchFamilyIMXRT117x { get; private set; } = null!;
    public Config<bool> ArchFamilyIMXRT106x { get; private set; } = null!;
    public Config<bool> ImxrtHaveOtaPartition { get; private set; } = null!;
    public Config<bool> ImxrtProgmem { get; private set; } = null!;
    public ImxrtApplicationImageConfigurationMenu ApplicationImageConfiguration { get; private set; } = null!;
    public Config<bool> ImxrtUsdhc { get; private set; } = null!;
    public Config<bool> ImxrtFlexio { get; private set; } = null!;
    public Config<bool> ImxrtHaveLpuart { get; private set; } = null!;
    public Config<bool> ImxrtHaveLpuart9 { get; private set; } = null!;
    public Config<bool> ImxrtHaveLpuart10 { get; private set; } = null!;
    public Config<bool> ImxrtHaveLpuart11 { get; private set; } = null!;
    public Config<bool> ImxrtHaveLpuart12 { get; private set; } = null!;
    public Config<bool> ImxrtFlexcan { get; private set; } = null!;
    public Config<bool> ImxrtFlexcanEcc { get; private set; } = null!;
    public Config<bool> ImxrtFlexcan1Fd { get; private set; } = null!;
    public Config<bool> ImxrtFlexcan2Fd { get; private set; } = null!;
    public Config<bool> ImxrtFlexpwm { get; private set; } = null!;
    public Config<bool> ImxrtLpi2c { get; private set; } = null!;
    public Config<bool> ImxrtLpspi { get; private set; } = null!;
    public Config<bool> ImxrtFlexspi { get; private set; } = null!;
    public Config<bool> ImxrtHaveFlexio3 { get; private set; } = null!;
    public Config<bool> ImxrtHaveFlexspi2 { get; private set; } = null!;
    public Config<bool> ImxrtAdc { get; private set; } = null!;
    public Config<bool> ImxrtEnc { get; private set; } = null!;
    public Config<bool> ImxrtUsbotg { get; private set; } = null!;
    public Config<bool> ImxrtHighspeedGpio { get; private set; } = null!;
    public Config<bool> ImxrtHaveLcd { get; private set; } = null!;
    public Config<bool> ImxrtHaveUsbotg1 { get; private set; } = null!;
    public Config<bool> ImxrtHaveUsbotg2 { get; private set; } = null!;
    public Config<bool> ImxrtSemcInitDone { get; private set; } = null!;
    public Config<bool> ImxrtAdcVer2 { get; private set; } = null!;
    public Config<bool> ImxrtClockconfigVer2 { get; private set; } = null!;
    public Config<bool> ImxrtIomuxVer2 { get; private set; } = null!;
    public ImxrtIMxRtPeripheralSelectionMenu IMxRtPeripheralSelection { get; private set; } = null!;
    public Config<bool> ImxrtGpioIrq { get; private set; } = null!;
    public Config<bool> ImxrtGpio1015Irq { get; private set; } = null!;
    public Config<bool> ImxrtGpio11631Irq { get; private set; } = null!;
    public Config<bool> ImxrtGpio2015Irq { get; private set; } = null!;
    public Config<bool> ImxrtGpio21631Irq { get; private set; } = null!;
    public Config<bool> ImxrtGpio3015Irq { get; private set; } = null!;
    public Config<bool> ImxrtGpio31631Irq { get; private set; } = null!;
    public Config<bool> ImxrtGpio4015Irq { get; private set; } = null!;
    public Config<bool> ImxrtGpio41631Irq { get; private set; } = null!;
    public Config<bool> ImxrtGpio5015Irq { get; private set; } = null!;
    public Config<bool> ImxrtGpio51631Irq { get; private set; } = null!;
    public Config<bool> ImxrtGpio6015Irq { get; private set; } = null!;
    public Config<bool> ImxrtGpio61631Irq { get; private set; } = null!;
    public Config<bool> ImxrtGpio7015Irq { get; private set; } = null!;
    public Config<bool> ImxrtGpio71631Irq { get; private set; } = null!;
    public Config<bool> ImxrtGpio8015Irq { get; private set; } = null!;
    public Config<bool> ImxrtGpio81631Irq { get; private set; } = null!;
    public Config<bool> ImxrtGpio9015Irq { get; private set; } = null!;
    public Config<bool> ImxrtGpio91631Irq { get; private set; } = null!;
    public Config<bool> ImxrtGpio13Irq { get; private set; } = null!;
    public ImxrtEthernetConfigurationMenu EthernetConfiguration { get; private set; } = null!;
    public ImxrtMemoryConfigurationMenu MemoryConfiguration { get; private set; } = null!;
    public ImxrtLpi2cConfigurationMenu Lpi2cConfiguration { get; private set; } = null!;
    public ImxrtUsdhcConfigurationMenu UsdhcConfiguration { get; private set; } = null!;
    public ImxrtEDMAConfigurationMenu EDMAConfiguration { get; private set; } = null!;
    public ImxrtLpspiConfigurationMenu LpspiConfiguration { get; private set; } = null!;
    public Config<int> ImxrtPmSerialActivity { get; private set; } = null!;
    public ImxrtRtcConfigurationMenu RtcConfiguration { get; private set; } = null!;
    public ImxrtLcdConfigurationMenu LcdConfiguration { get; private set; } = null!;
    public ImxrtTimerConfigurationMenu TimerConfiguration { get; private set; } = null!;
    public ImxrtUsbOtg1HostControllerDriverHcdOptionsMenu UsbOtg1HostControllerDriverHcdOptions { get; private set; } = null!;
    public ImxrtUsbOtg2HostControllerDriverHcdOptionsNotSupportedYetMenu UsbOtg2HostControllerDriverHcdOptionsNotSupportedYet { get; private set; } = null!;
    public ImxrtUsbDeviceControllerDriverDcdOptionsMenu UsbDeviceControllerDriverDcdOptions { get; private set; } = null!;
    public ImxrtProgmemMtdConfigurationMenu ProgmemMtdConfiguration { get; private set; } = null!;

    internal ImxrtMenu()
    {
        if (Symbols.ArchChipImxrt.Value)
        {
            this.Comment("i.MX RT Configuration Options");

            if (Symbols.ArchChipImxrt.Value)
            {
                SelectedIMxRtChipSelection = this.Choice<IMxRtChipSelection>(choice =>
                {
                    choice.Prompt("i.MX RT Chip Selection");
                    choice.Default(IMxRtChipSelection.Mimxrt1052dvl6a);

                    choice.Option(IMxRtChipSelection.Mimxrt1021cag4a, "ARCH_CHIP_MIMXRT1021CAG4A", "MIMXRT1021CAG4A");
                    if (choice.Is(IMxRtChipSelection.Mimxrt1021cag4a))
                    {
                        Symbols.ArchFamilyMimxrt1021c.Value = true;
                        Symbols.ImxrtHaveUsbotg1.Value = true;
                    }

                    choice.Option(IMxRtChipSelection.Mimxrt1021caf4a, "ARCH_CHIP_MIMXRT1021CAF4A", "MIMXRT1021CAF4A");
                    if (choice.Is(IMxRtChipSelection.Mimxrt1021caf4a))
                    {
                        Symbols.ArchFamilyMimxrt1021c.Value = true;
                        Symbols.ImxrtHaveUsbotg1.Value = true;
                    }

                    choice.Option(IMxRtChipSelection.Mimxrt1021daf5a, "ARCH_CHIP_MIMXRT1021DAF5A", "MIMXRT1021DAF5A");
                    if (choice.Is(IMxRtChipSelection.Mimxrt1021daf5a))
                    {
                        Symbols.ArchFamilyMimxrt1021d.Value = true;
                        Symbols.ImxrtHaveUsbotg1.Value = true;
                    }

                    choice.Option(IMxRtChipSelection.Mimxrt1021dag5a, "ARCH_CHIP_MIMXRT1021DAG5A", "MIMXRT1021DAG5A");
                    if (choice.Is(IMxRtChipSelection.Mimxrt1021dag5a))
                    {
                        Symbols.ArchFamilyMimxrt1021d.Value = true;
                        Symbols.ImxrtHaveUsbotg1.Value = true;
                    }

                    choice.Option(IMxRtChipSelection.Mimxrt1051dvl6a, "ARCH_CHIP_MIMXRT1051DVL6A", "MIMXRT1051DVL6A");
                    if (choice.Is(IMxRtChipSelection.Mimxrt1051dvl6a))
                    {
                        Symbols.ArchFamilyMimxrt105xdvl6a.Value = true;
                        Symbols.ImxrtHaveUsbotg1.Value = true;
                        Symbols.ImxrtHaveUsbotg2.Value = true;
                    }

                    choice.Option(IMxRtChipSelection.Mimxrt1051cvl5a, "ARCH_CHIP_MIMXRT1051CVL5A", "MIMXRT1051CVL5A");
                    if (choice.Is(IMxRtChipSelection.Mimxrt1051cvl5a))
                    {
                        Symbols.ArchFamilyMimxrt105xcvl5a.Value = true;
                        Symbols.ImxrtHaveUsbotg1.Value = true;
                        Symbols.ImxrtHaveUsbotg2.Value = true;
                    }

                    choice.Option(IMxRtChipSelection.Mimxrt1052dvl6a, "ARCH_CHIP_MIMXRT1052DVL6A", "MIMXRT1052DVL6A");
                    if (choice.Is(IMxRtChipSelection.Mimxrt1052dvl6a))
                    {
                        Symbols.ArchFamilyMimxrt105xdvl6a.Value = true;
                        Symbols.ImxrtHaveLcd.Value = true;
                        Symbols.ImxrtHaveUsbotg1.Value = true;
                        Symbols.ImxrtHaveUsbotg2.Value = true;
                    }

                    choice.Option(IMxRtChipSelection.Mimxrt1052cvl5a, "ARCH_CHIP_MIMXRT1052CVL5A", "MIMXRT1052CVL5A");
                    if (choice.Is(IMxRtChipSelection.Mimxrt1052cvl5a))
                    {
                        Symbols.ArchFamilyMimxrt105xcvl5a.Value = true;
                        Symbols.ImxrtHaveLcd.Value = true;
                        Symbols.ImxrtHaveUsbotg1.Value = true;
                        Symbols.ImxrtHaveUsbotg2.Value = true;
                    }

                    choice.Option(IMxRtChipSelection.Mimxrt1061dvl6a, "ARCH_CHIP_MIMXRT1061DVL6A", "MIMXRT1061DVL6A");
                    if (choice.Is(IMxRtChipSelection.Mimxrt1061dvl6a))
                    {
                        Symbols.ArchFamilyMxrt106xdvl6a.Value = true;
                        Symbols.ImxrtHaveUsbotg1.Value = true;
                        Symbols.ImxrtHaveUsbotg2.Value = true;
                    }

                    choice.Option(IMxRtChipSelection.Mimxrt1061cvl5a, "ARCH_CHIP_MIMXRT1061CVL5A", "MIMXRT1061CVL5A");
                    if (choice.Is(IMxRtChipSelection.Mimxrt1061cvl5a))
                    {
                        Symbols.ArchFamilyMimxrt106xcvl5a.Value = true;
                        Symbols.ImxrtHaveUsbotg1.Value = true;
                        Symbols.ImxrtHaveUsbotg2.Value = true;
                    }

                    choice.Option(IMxRtChipSelection.Mimxrt1062dvl6a, "ARCH_CHIP_MIMXRT1062DVL6A", "MIMXRT1062DVL6A");
                    if (choice.Is(IMxRtChipSelection.Mimxrt1062dvl6a))
                    {
                        Symbols.ArchFamilyMxrt106xdvl6a.Value = true;
                        Symbols.ImxrtHaveLcd.Value = true;
                        Symbols.ImxrtHaveUsbotg1.Value = true;
                        Symbols.ImxrtHaveUsbotg2.Value = true;
                    }

                    choice.Option(IMxRtChipSelection.Mimxrt1062cvl5a, "ARCH_CHIP_MIMXRT1062CVL5A", "MIMXRT1062DVL6A");
                    if (choice.Is(IMxRtChipSelection.Mimxrt1062cvl5a))
                    {
                        Symbols.ArchFamilyMimxrt106xcvl5a.Value = true;
                        Symbols.ImxrtHaveLcd.Value = true;
                        Symbols.ImxrtHaveUsbotg1.Value = true;
                        Symbols.ImxrtHaveUsbotg2.Value = true;
                    }

                    choice.Option(IMxRtChipSelection.Mimxrt1064dvl6a, "ARCH_CHIP_MIMXRT1064DVL6A", "MIMXRT1064DVL6A");
                    if (choice.Is(IMxRtChipSelection.Mimxrt1064dvl6a))
                    {
                        Symbols.ArchFamilyMxrt106xdvl6a.Value = true;
                        Symbols.ImxrtHaveLcd.Value = true;
                        Symbols.ImxrtHaveUsbotg1.Value = true;
                        Symbols.ImxrtHaveUsbotg2.Value = true;
                    }

                    choice.Option(IMxRtChipSelection.Mimxrt1064cvl5a, "ARCH_CHIP_MIMXRT1064CVL5A", "MIMXRT1064DVL6A");
                    if (choice.Is(IMxRtChipSelection.Mimxrt1064cvl5a))
                    {
                        Symbols.ArchFamilyMimxrt106xcvl5a.Value = true;
                        Symbols.ImxrtHaveLcd.Value = true;
                        Symbols.ImxrtHaveUsbotg1.Value = true;
                        Symbols.ImxrtHaveUsbotg2.Value = true;
                    }

                    choice.Option(IMxRtChipSelection.Mimxrt1176dvmaa, "ARCH_CHIP_MIMXRT1176DVMAA", "MIMXRT1176DVMAA");
                    if (choice.Is(IMxRtChipSelection.Mimxrt1176dvmaa))
                    {
                        Symbols.ArchFamilyImxrt117x.Value = true;
                        Symbols.ImxrtHaveLcd.Value = true;
                        Symbols.ImxrtHaveUsbotg1.Value = true;
                        Symbols.ImxrtHaveUsbotg2.Value = true;
                    }
                });
            }

            ArchFamilyMimxrt1021d = this.Config<bool>("ARCH_FAMILY_MIMXRT1021D")
                .Default(false)
                .Help("i.MX RT1020 Crossover Processors for Consumer Products");
            if (Symbols.ArchFamilyMimxrt1021d.Value)
            {
                Symbols.ArchFamilyImxrt102x.Value = true;
            }

            ArchFamilyMimxrt1021c = this.Config<bool>("ARCH_FAMILY_MIMXRT1021C")
                .Default(false)
                .Help("i.MX RT1020 Crossover Processors for Industrial Products");
            if (Symbols.ArchFamilyMimxrt1021c.Value)
            {
                Symbols.ArchFamilyImxrt102x.Value = true;
            }

            ArchFamilyIMXRT102x = this.Config<bool>("ARCH_FAMILY_IMXRT102x")
                .Default(false);
            if (Symbols.ArchFamilyImxrt102x.Value)
            {
                Symbols.ArchHaveFpu.Value = true;
                Symbols.ArchHaveDpfpu.Value = true;
                Symbols.Armv7mHaveIcache.Value = true;
                Symbols.Armv7mHaveDcache.Value = true;
                Symbols.Armv7mHaveItcm.Value = true;
                Symbols.Armv7mHaveDtcm.Value = true;
            }

            ArchFamilyMIMXRT105xDVL6A = this.Config<bool>("ARCH_FAMILY_MIMXRT105xDVL6A")
                .Default(false)
                .Help("i.MX RT1050 Crossover Processors for Consumer Products");
            if (Symbols.ArchFamilyMimxrt105xdvl6a.Value)
            {
                Symbols.ArchFamilyImxrt105x.Value = true;
            }

            ArchFamilyMIMXRT105xCVL5A = this.Config<bool>("ARCH_FAMILY_MIMXRT105xCVL5A")
                .Default(false)
                .Help("i.MX RT1050 Crossover Processors for Industrial Products");
            if (Symbols.ArchFamilyMimxrt105xcvl5a.Value)
            {
                Symbols.ArchFamilyImxrt105x.Value = true;
            }

            ArchFamilyIMXRT105x = this.Config<bool>("ARCH_FAMILY_IMXRT105x")
                .Default(false);
            if (Symbols.ArchFamilyImxrt105x.Value)
            {
                Symbols.ArchHaveFpu.Value = true;
                Symbols.ArchHaveDpfpu.Value = true;
                Symbols.Armv7mHaveIcache.Value = true;
                Symbols.Armv7mHaveDcache.Value = true;
                Symbols.Armv7mHaveItcm.Value = true;
                Symbols.Armv7mHaveDtcm.Value = true;
            }

            ArchFamilyMXRT106xDVL6A = this.Config<bool>("ARCH_FAMILY_MXRT106xDVL6A")
                .Default(false)
                .Help("i.MX RT1060 Crossover Processors for Consumer Products");
            if (Symbols.ArchFamilyMxrt106xdvl6a.Value)
            {
                Symbols.ArchFamilyImxrt106x.Value = true;
            }

            ArchFamilyMIMXRT106xCVL5A = this.Config<bool>("ARCH_FAMILY_MIMXRT106xCVL5A")
                .Default(false)
                .Help("i.MX RT1060 Crossover Processors for Industrial Products");
            if (Symbols.ArchFamilyMimxrt106xcvl5a.Value)
            {
                Symbols.ArchFamilyImxrt106x.Value = true;
            }

            ArchFamilyIMXRT117x = this.Config<bool>("ARCH_FAMILY_IMXRT117x")
                .Default(false);
            if (Symbols.ArchFamilyImxrt117x.Value)
            {
                Symbols.ArchHaveFpu.Value = true;
                Symbols.ArchHaveDpfpu.Value = true;
                Symbols.Armv7mHaveIcache.Value = true;
                Symbols.Armv7mHaveDcache.Value = true;
                Symbols.Armv7mHaveItcm.Value = true;
                Symbols.Armv7mHaveDtcm.Value = true;
                Symbols.ImxrtHighspeedGpio.Value = true;
                Symbols.ImxrtHaveFlexspi2.Value = true;
                Symbols.ImxrtAdcVer2.Value = true;
                Symbols.ImxrtClockconfigVer2.Value = true;
                Symbols.ImxrtIomuxVer2.Value = true;
                Symbols.ImxrtHaveLpuart9.Value = true;
                Symbols.ImxrtHaveLpuart10.Value = true;
                Symbols.ImxrtHaveLpuart11.Value = true;
                Symbols.ImxrtHaveLpuart12.Value = true;
                Symbols.ImxrtFlexcanEcc.Value = true;
                Symbols.ImxrtFlexcan1Fd.Value = true;
                Symbols.ImxrtFlexcan2Fd.Value = true;
            }

            ArchFamilyIMXRT106x = this.Config<bool>("ARCH_FAMILY_IMXRT106x")
                .Default(false);
            if (Symbols.ArchFamilyImxrt106x.Value)
            {
                Symbols.ArchHaveFpu.Value = true;
                Symbols.ArchHaveDpfpu.Value = true;
                Symbols.Armv7mHaveIcache.Value = true;
                Symbols.Armv7mHaveDcache.Value = true;
                Symbols.Armv7mHaveItcm.Value = true;
                Symbols.Armv7mHaveDtcm.Value = true;
                Symbols.ImxrtHighspeedGpio.Value = true;
                Symbols.ImxrtHaveFlexspi2.Value = true;
                Symbols.ImxrtHaveFlexio3.Value = true;
            }

            ImxrtHaveOtaPartition = this.Config<bool>("IMXRT_HAVE_OTA_PARTITION")
                .Default(false);

            ImxrtProgmem = this.Config<bool>("IMXRT_PROGMEM")
                .Prompt("Flash progmem support")
                .Default(false)
                .Help("Add progmem support, start block and end block options are provided to\nobtain an uniform flash memory mapping.");
            if (Symbols.ImxrtProgmem.Value)
            {
                Symbols.ArchHaveProgmem.Value = true;
            }

            ApplicationImageConfiguration = this.Add(new ImxrtApplicationImageConfigurationMenu());

            ImxrtUsdhc = this.Config<bool>("IMXRT_USDHC")
                .Default(false);
            if (Symbols.ImxrtUsdhc.Value)
            {
                Symbols.ArchHaveSdioPreflight.Value = true;
            }

            ImxrtFlexio = this.Config<bool>("IMXRT_FLEXIO")
                .Default(false);

            ImxrtHaveLpuart = this.Config<bool>("IMXRT_HAVE_LPUART")
                .Default(false);

            ImxrtHaveLpuart9 = this.Config<bool>("IMXRT_HAVE_LPUART9")
                .Default(false);

            ImxrtHaveLpuart10 = this.Config<bool>("IMXRT_HAVE_LPUART10")
                .Default(false);

            ImxrtHaveLpuart11 = this.Config<bool>("IMXRT_HAVE_LPUART11")
                .Default(false);

            ImxrtHaveLpuart12 = this.Config<bool>("IMXRT_HAVE_LPUART12")
                .Default(false);

            ImxrtFlexcan = this.Config<bool>("IMXRT_FLEXCAN")
                .Default(false);
            if (Symbols.ImxrtFlexcan.Value)
            {
                Symbols.ArchHaveNetdevStatistics.Value = true;
            }

            ImxrtFlexcanEcc = this.Config<bool>("IMXRT_FLEXCAN_ECC")
                .Default(false);

            ImxrtFlexcan1Fd = this.Config<bool>("IMXRT_FLEXCAN1_FD")
                .Default(false);

            ImxrtFlexcan2Fd = this.Config<bool>("IMXRT_FLEXCAN2_FD")
                .Default(false);

            ImxrtFlexpwm = this.Config<bool>("IMXRT_FLEXPWM")
                .Default(false);

            ImxrtLpi2c = this.Config<bool>("IMXRT_LPI2C")
                .Default(false);

            ImxrtLpspi = this.Config<bool>("IMXRT_LPSPI")
                .Default(false);

            ImxrtFlexspi = this.Config<bool>("IMXRT_FLEXSPI")
                .Default(false);

            ImxrtHaveFlexio3 = this.Config<bool>("IMXRT_HAVE_FLEXIO3")
                .Default(false);

            ImxrtHaveFlexspi2 = this.Config<bool>("IMXRT_HAVE_FLEXSPI2")
                .Default(false);

            ImxrtAdc = this.Config<bool>("IMXRT_ADC")
                .Default(false);

            ImxrtEnc = this.Config<bool>("IMXRT_ENC")
                .Default(false);

            ImxrtUsbotg = this.Config<bool>("IMXRT_USBOTG")
                .Default(false);

            ImxrtHighspeedGpio = this.Config<bool>("IMXRT_HIGHSPEED_GPIO")
                .Default(false);

            ImxrtHaveLcd = this.Config<bool>("IMXRT_HAVE_LCD")
                .Default(false);

            ImxrtHaveUsbotg1 = this.Config<bool>("IMXRT_HAVE_USBOTG1")
                .Default(false);

            ImxrtHaveUsbotg2 = this.Config<bool>("IMXRT_HAVE_USBOTG2")
                .Default(false);

            ImxrtSemcInitDone = this.Config<bool>("IMXRT_SEMC_INIT_DONE")
                .Default(false);

            ImxrtAdcVer2 = this.Config<bool>("IMXRT_ADC_VER2")
                .Default(false);

            ImxrtClockconfigVer2 = this.Config<bool>("IMXRT_CLOCKCONFIG_VER2")
                .Default(false);

            ImxrtIomuxVer2 = this.Config<bool>("IMXRT_IOMUX_VER2")
                .Default(false);

            IMxRtPeripheralSelection = this.Add(new ImxrtIMxRtPeripheralSelectionMenu());

            ImxrtGpioIrq = this.Config<bool>("IMXRT_GPIO_IRQ", isMenu: true)
                .Prompt("GPIO Interrupt Support")
                .Default(false);

            if (ImxrtGpioIrq.Value)
            {
                ImxrtGpio1015Irq = this.Config<bool>("IMXRT_GPIO1_0_15_IRQ")
                    .Prompt("GPIO1 Pins 0-15 interrupts")
                    .Default(false);

                ImxrtGpio11631Irq = this.Config<bool>("IMXRT_GPIO1_16_31_IRQ")
                    .Prompt("GPIO1 Pins 16-31 interrupts")
                    .Default(false);

                ImxrtGpio2015Irq = this.Config<bool>("IMXRT_GPIO2_0_15_IRQ")
                    .Prompt("GPIO2 Pins 0-15 interrupts")
                    .Default(false);

                ImxrtGpio21631Irq = this.Config<bool>("IMXRT_GPIO2_16_31_IRQ")
                    .Prompt("GPIO2 Pins 16-31 interrupts")
                    .Default(false);

                ImxrtGpio3015Irq = this.Config<bool>("IMXRT_GPIO3_0_15_IRQ")
                    .Prompt("GPIO3 Pins 0-15 interrupts")
                    .Default(false);

                ImxrtGpio31631Irq = this.Config<bool>("IMXRT_GPIO3_16_31_IRQ")
                    .Prompt("GPIO3 Pins 16-31 interrupts")
                    .Default(false);

                ImxrtGpio4015Irq = this.Config<bool>("IMXRT_GPIO4_0_15_IRQ")
                    .Prompt("GPIO4 Pins 0-15 interrupts")
                    .Default(false);

                ImxrtGpio41631Irq = this.Config<bool>("IMXRT_GPIO4_16_31_IRQ")
                    .Prompt("GPIO4 Pins 16-31 interrupts")
                    .Default(false);

                ImxrtGpio5015Irq = this.Config<bool>("IMXRT_GPIO5_0_15_IRQ")
                    .Prompt("GPIO5 Pins 0-15 interrupts")
                    .Default(false);

                ImxrtGpio51631Irq = this.Config<bool>("IMXRT_GPIO5_16_31_IRQ")
                    .Prompt("GPIO5 Pins 16-31 interrupts")
                    .Default(false);

                if (ImxrtHighspeedGpio.Value)
                {
                    ImxrtGpio6015Irq = this.Config<bool>("IMXRT_GPIO6_0_15_IRQ")
                        .Prompt("GPIO6 Pins 0-15 interrupts")
                        .Default(false);
                }

                if (ImxrtHighspeedGpio.Value)
                {
                    ImxrtGpio61631Irq = this.Config<bool>("IMXRT_GPIO6_16_31_IRQ")
                        .Prompt("GPIO6 Pins 16-31 interrupts")
                        .Default(false);
                }

                if (ImxrtHighspeedGpio.Value)
                {
                    ImxrtGpio7015Irq = this.Config<bool>("IMXRT_GPIO7_0_15_IRQ")
                        .Prompt("GPIO7 Pins 0-15 interrupts")
                        .Default(false);
                }

                if (ImxrtHighspeedGpio.Value)
                {
                    ImxrtGpio71631Irq = this.Config<bool>("IMXRT_GPIO7_16_31_IRQ")
                        .Prompt("GPIO7 Pins 16-31 interrupts")
                        .Default(false);
                }

                if (ImxrtHighspeedGpio.Value)
                {
                    ImxrtGpio8015Irq = this.Config<bool>("IMXRT_GPIO8_0_15_IRQ")
                        .Prompt("GPIO8 Pins 0-15 interrupts")
                        .Default(false);
                }

                if (ImxrtHighspeedGpio.Value)
                {
                    ImxrtGpio81631Irq = this.Config<bool>("IMXRT_GPIO8_16_31_IRQ")
                        .Prompt("GPIO8 Pins 16-31 interrupts")
                        .Default(false);
                }

                if (ImxrtHighspeedGpio.Value)
                {
                    ImxrtGpio9015Irq = this.Config<bool>("IMXRT_GPIO9_0_15_IRQ")
                        .Prompt("GPIO9 Pins 0-15 interrupts")
                        .Default(false);
                }

                if (ImxrtHighspeedGpio.Value)
                {
                    ImxrtGpio91631Irq = this.Config<bool>("IMXRT_GPIO9_16_31_IRQ")
                        .Prompt("GPIO9 Pins 16-31 interrupts")
                        .Default(false);
                }

                if (ArchFamilyIMXRT117x.Value)
                {
                    ImxrtGpio13Irq = this.Config<bool>("IMXRT_GPIO13_IRQ")
                        .Prompt("GPIO13 Pins 0-31 interrupts")
                        .Default(false);
                }
            }

            if (Symbols.ImxrtEnet.Value)
            {
                EthernetConfiguration = this.Add(new ImxrtEthernetConfigurationMenu());
            }

            MemoryConfiguration = this.Add(new ImxrtMemoryConfigurationMenu());

            if (ImxrtLpi2c.Value)
            {
                Lpi2cConfiguration = this.Add(new ImxrtLpi2cConfigurationMenu());
            }

            if (ImxrtUsdhc.Value)
            {
                UsdhcConfiguration = this.Add(new ImxrtUsdhcConfigurationMenu());
            }

            if (Symbols.ImxrtEdma.Value)
            {
                EDMAConfiguration = this.Add(new ImxrtEDMAConfigurationMenu());
            }

            if (ImxrtLpspi.Value)
            {
                LpspiConfiguration = this.Add(new ImxrtLpspiConfigurationMenu());
            }

            if (Symbols.Pm.Value)
            {
                ImxrtPmSerialActivity = this.Config<int>("IMXRT_PM_SERIAL_ACTIVITY")
                    .Prompt("PM serial activity")
                    .Default(10)
                    .Help("PM activity reported to power management logic on every serial\ninterrupt.");
            }

            if (Symbols.ImxrtSnvsHprtc.Value)
            {
                RtcConfiguration = this.Add(new ImxrtRtcConfigurationMenu());
            }

            if (Symbols.ImxrtLcd.Value)
            {
                LcdConfiguration = this.Add(new ImxrtLcdConfigurationMenu());
            }

            TimerConfiguration = this.Add(new ImxrtTimerConfigurationMenu());

            if (Symbols.ImxrtUsbotg1.Value && Symbols.Usbhost.Value)
            {
                UsbOtg1HostControllerDriverHcdOptions = this.Add(new ImxrtUsbOtg1HostControllerDriverHcdOptionsMenu());
            }

            if (Symbols.ImxrtUsbotg2.Value && Symbols.Usbhost.Value)
            {
                UsbOtg2HostControllerDriverHcdOptionsNotSupportedYet = this.Add(new ImxrtUsbOtg2HostControllerDriverHcdOptionsNotSupportedYetMenu());
            }

            if (Symbols.ImxrtUsbdev.Value)
            {
                UsbDeviceControllerDriverDcdOptions = this.Add(new ImxrtUsbDeviceControllerDriverDcdOptionsMenu());
            }

            ProgmemMtdConfiguration = this.Add(new ImxrtProgmemMtdConfigurationMenu());
        }
    }
}

internal sealed class ImxrtApplicationImageConfigurationMenu : Menu
{
    public enum ApplicationImageFormat { Legacy, Mcuboot }
    public Choice<ApplicationImageFormat> SelectedApplicationImageFormat { get; private set; } = null!;

    internal ImxrtApplicationImageConfigurationMenu() : base("Application Image Configuration")
    {
        SelectedApplicationImageFormat = this.Choice<ApplicationImageFormat>(choice =>
        {
            choice.Prompt("Application Image Format");
            choice.Default(ApplicationImageFormat.Legacy);
            choice.Help("Depending on the chosen 2nd stage bootloader, the application may\nbe required to be perform a specific startup routine. Furthermore,\nthe image binary must be formatted according to the definition from\nthe 2nd stage bootloader.");

            choice.Option(ApplicationImageFormat.Legacy, "IMXRT_APP_FORMAT_LEGACY", "Legacy format")
                .Help("This is the legacy application image format.");

            if (Symbols.Experimental.Value)
            {
                choice.Option(ApplicationImageFormat.Mcuboot, "IMXRT_APP_FORMAT_MCUBOOT", "MCUboot-bootable format")
                    .Help("The MCUboot support of loading the firmware images.");
                if (choice.Is(ApplicationImageFormat.Mcuboot))
                {
                    Symbols.ImxrtHaveOtaPartition.Value = true;
                }
            }

            if (!Symbols.Experimental.Value)
            {
                choice.Comment("MCUboot support depends on CONFIG_EXPERIMENTAL");
            }
        });
    }
}

internal sealed class ImxrtIMxRtPeripheralSelectionMenu : Menu
{
    public Config<bool> ImxrtEdma { get; private set; } = null!;
    public Config<bool> ImxrtUsbotg1 { get; private set; } = null!;
    public Config<bool> ImxrtUsbotg2 { get; private set; } = null!;
    public Config<bool> ImxrtUsbdev { get; private set; } = null!;
    public Config<bool> ImxrtEnet { get; private set; } = null!;
    public Config<bool> ImxrtLcd { get; private set; } = null!;
    public Config<bool> ImxrtWdog { get; private set; } = null!;
    public ImxrtFlexIOPeripheralsMenu FlexIOPeripherals { get; private set; } = null!;
    public ImxrtLpuartPeripheralsMenu LpuartPeripherals { get; private set; } = null!;
    public ImxrtLpuartConfigurationMenu LpuartConfiguration { get; private set; } = null!;
    public ImxrtFlexcanPeripheralsMenu FlexcanPeripherals { get; private set; } = null!;
    public ImxrtFlexcan1ConfigurationMenu Flexcan1Configuration { get; private set; } = null!;
    public ImxrtFlexcan2ConfigurationMenu Flexcan2Configuration { get; private set; } = null!;
    public ImxrtFlexcan3ConfigurationMenu Flexcan3Configuration { get; private set; } = null!;
    public ImxrtFlexpwmPeripheralsMenu FlexpwmPeripherals { get; private set; } = null!;
    public ImxrtFlexpwm1ConfigurationMenu Flexpwm1Configuration { get; private set; } = null!;
    public ImxrtFlexpwm2ConfigurationMenu Flexpwm2Configuration { get; private set; } = null!;
    public ImxrtFlexpwm3ConfigurationMenu Flexpwm3Configuration { get; private set; } = null!;
    public ImxrtFlexpwm4ConfigurationMenu Flexpwm4Configuration { get; private set; } = null!;
    public ImxrtLpi2cPeripheralsMenu Lpi2cPeripherals { get; private set; } = null!;
    public ImxrtLpspiPeripheralsMenu LpspiPeripherals { get; private set; } = null!;
    public ImxrtFlexspiPeripheralsMenu FlexspiPeripherals { get; private set; } = null!;
    public ImxrtAdcPeripheralsMenu AdcPeripherals { get; private set; } = null!;
    public Config<bool> ImxrtSemc { get; private set; } = null!;
    public Config<bool> ImxrtSnvsLpsrtc { get; private set; } = null!;
    public Config<bool> ImxrtSnvsHprtc { get; private set; } = null!;
    public Config<bool> ImxrtUsdhc1 { get; private set; } = null!;
    public Config<bool> ImxrtUsdhc2 { get; private set; } = null!;
    public ImxrtEncPeripheralsMenu EncPeripherals { get; private set; } = null!;

    internal ImxrtIMxRtPeripheralSelectionMenu() : base("i.MX RT Peripheral Selection")
    {
        ImxrtEdma = this.Config<bool>("IMXRT_EDMA")
            .Prompt("eDMA")
            .Default(false);
        if (Symbols.ImxrtEdma.Value)
        {
            Symbols.ArchDma.Value = true;
        }

        if (Symbols.ImxrtHaveUsbotg1.Value)
        {
            ImxrtUsbotg1 = this.Config<bool>("IMXRT_USBOTG1")
                .Prompt("USB EHCI OTG1")
                .Default(false);
            if (Symbols.ImxrtUsbotg1.Value)
            {
                Symbols.ImxrtUsbotg.Value = true;
                if (Symbols.Usbhost.Value)
                {
                    Symbols.UsbhostHaveAsynch.Value = true;
                }
                Symbols.UsbhostAsynch.Value = true;
                Symbols.UsbhostWaiter.Value = true;
            }
        }

        if (Symbols.ImxrtHaveUsbotg2.Value)
        {
            ImxrtUsbotg2 = this.Config<bool>("IMXRT_USBOTG2")
                .Prompt("USB EHCI OTG2: NOT SUPPORTED YET")
                .Default(false);
            if (Symbols.ImxrtUsbotg2.Value)
            {
                Symbols.ImxrtUsbotg.Value = true;
                if (Symbols.Usbhost.Value)
                {
                    Symbols.UsbhostHaveAsynch.Value = true;
                }
                Symbols.UsbhostAsynch.Value = true;
                Symbols.UsbhostWaiter.Value = true;
            }
        }

        ImxrtUsbdev = this.Config<bool>("IMXRT_USBDEV")
            .Prompt("USB Device")
            .Default(false);

        ImxrtEnet = this.Config<bool>("IMXRT_ENET")
            .Prompt("Ethernet")
            .Default(false);
        if (Symbols.ImxrtEnet.Value)
        {
            Symbols.ArchHavePhy.Value = true;
            Symbols.ArchHaveNetdevStatistics.Value = true;
        }

        if (Symbols.ImxrtHaveLcd.Value)
        {
            ImxrtLcd = this.Config<bool>("IMXRT_LCD")
                .Prompt("LCD controller")
                .Default(false);
        }

        if (Symbols.Watchdog.Value)
        {
            ImxrtWdog = this.Config<bool>("IMXRT_WDOG")
                .Prompt("Watchdog 1")
                .Default(false);
        }

        FlexIOPeripherals = this.Add(new ImxrtFlexIOPeripheralsMenu());

        LpuartPeripherals = this.Add(new ImxrtLpuartPeripheralsMenu());

        if (Symbols.ImxrtHaveLpuart.Value)
        {
            LpuartConfiguration = this.Add(new ImxrtLpuartConfigurationMenu());
        }

        FlexcanPeripherals = this.Add(new ImxrtFlexcanPeripheralsMenu());

        if (Symbols.ImxrtFlexcan1.Value)
        {
            Flexcan1Configuration = this.Add(new ImxrtFlexcan1ConfigurationMenu());
        }

        if (Symbols.ImxrtFlexcan2.Value)
        {
            Flexcan2Configuration = this.Add(new ImxrtFlexcan2ConfigurationMenu());
        }

        if (Symbols.ImxrtFlexcan3.Value)
        {
            Flexcan3Configuration = this.Add(new ImxrtFlexcan3ConfigurationMenu());
        }

        FlexpwmPeripherals = this.Add(new ImxrtFlexpwmPeripheralsMenu());

        if (Symbols.ImxrtFlexpwm1.Value)
        {
            Flexpwm1Configuration = this.Add(new ImxrtFlexpwm1ConfigurationMenu());
        }

        if (Symbols.ImxrtFlexpwm2.Value)
        {
            Flexpwm2Configuration = this.Add(new ImxrtFlexpwm2ConfigurationMenu());
        }

        if (Symbols.ImxrtFlexpwm3.Value)
        {
            Flexpwm3Configuration = this.Add(new ImxrtFlexpwm3ConfigurationMenu());
        }

        if (Symbols.ImxrtFlexpwm4.Value)
        {
            Flexpwm4Configuration = this.Add(new ImxrtFlexpwm4ConfigurationMenu());
        }

        Lpi2cPeripherals = this.Add(new ImxrtLpi2cPeripheralsMenu());

        LpspiPeripherals = this.Add(new ImxrtLpspiPeripheralsMenu());

        FlexspiPeripherals = this.Add(new ImxrtFlexspiPeripheralsMenu());

        AdcPeripherals = this.Add(new ImxrtAdcPeripheralsMenu());

        ImxrtSemc = this.Config<bool>("IMXRT_SEMC")
            .Prompt("Smart External Memory Controller (SEMC)")
            .Default(false);

        ImxrtSnvsLpsrtc = this.Config<bool>("IMXRT_SNVS_LPSRTC")
            .Prompt("LP SRTC")
            .Default(false);
        if (Symbols.ImxrtSnvsLpsrtc.Value)
        {
            Symbols.ImxrtSnvsHprtc.Value = true;
        }

        ImxrtSnvsHprtc = this.Config<bool>("IMXRT_SNVS_HPRTC")
            .Prompt("HP RTC")
            .Default(false);

        ImxrtUsdhc1 = this.Config<bool>("IMXRT_USDHC1")
            .Prompt("USDHC1")
            .Default(false)
            .Help("Support USDHC host controller 1");
        if (Symbols.ImxrtUsdhc1.Value)
        {
            Symbols.ArchHaveSdio.Value = true;
            Symbols.ImxrtUsdhc.Value = true;
        }

        ImxrtUsdhc2 = this.Config<bool>("IMXRT_USDHC2")
            .Prompt("USDHC2")
            .Default(false)
            .Help("Support USDHC host controller 2");
        if (Symbols.ImxrtUsdhc2.Value)
        {
            Symbols.ArchHaveSdio.Value = true;
            Symbols.ImxrtUsdhc.Value = true;
        }

        EncPeripherals = this.Add(new ImxrtEncPeripheralsMenu());
    }
}

internal sealed class ImxrtEthernetConfigurationMenu : Menu
{
    public enum IMxRtEthernetInterface { Enet1, Enet2 }
    public enum IMxRtEthernetTxClockSource { MacProvidesTxc, PhyProvidesTxc }
    public Choice<IMxRtEthernetInterface> SelectedIMxRtEthernetInterface { get; private set; } = null!;
    public Choice<IMxRtEthernetTxClockSource> SelectedIMxRtEthernetTxClockSource { get; private set; } = null!;
    public Config<int> ImxrtEnetNrxbuffers { get; private set; } = null!;
    public Config<int> ImxrtEnetNtxbuffers { get; private set; } = null!;
    public Config<bool> ImxrtEnetEnhancedbd { get; private set; } = null!;
    public Config<int> ImxrtEnetNethifs { get; private set; } = null!;
    public Config<bool> ImxrtEnetPhyinit { get; private set; } = null!;
    public Config<bool> ImxrtPhyPolling { get; private set; } = null!;

    internal ImxrtEthernetConfigurationMenu() : base("Ethernet Configuration")
    {
        if (Symbols.ImxrtEnet.Value)
        {
            SelectedIMxRtEthernetInterface = this.Choice<IMxRtEthernetInterface>(choice =>
            {
                choice.Prompt("i.MX RT Ethernet Interface");
                choice.Default(IMxRtEthernetInterface.Enet1);

                choice.Option(IMxRtEthernetInterface.Enet1, "IMXRT_ENET1", "ENET 1");

                choice.Option(IMxRtEthernetInterface.Enet2, "IMXRT_ENET2", "ENET 2");
            });
        }

        if (Symbols.ImxrtEnet.Value)
        {
            SelectedIMxRtEthernetTxClockSource = this.Choice<IMxRtEthernetTxClockSource>(choice =>
            {
                choice.Prompt("i.MX RT Ethernet TX Clock Source");
                choice.Default(IMxRtEthernetTxClockSource.MacProvidesTxc);

                choice.Option(IMxRtEthernetTxClockSource.MacProvidesTxc, "IMXRT_MAC_PROVIDES_TXC", "i.MX RT Ethernet provides TX Clock");

                choice.Option(IMxRtEthernetTxClockSource.PhyProvidesTxc, "IMXRT_PHY_PROVIDES_TXC", "External PHY provides TX Clock");
            });
        }

        ImxrtEnetNrxbuffers = this.Config<int>("IMXRT_ENET_NRXBUFFERS")
            .Prompt("Number Rx buffers")
            .Default(6);

        ImxrtEnetNtxbuffers = this.Config<int>("IMXRT_ENET_NTXBUFFERS")
            .Prompt("Number Tx buffers")
            .Default(2);

        ImxrtEnetEnhancedbd = this.Config<bool>("IMXRT_ENET_ENHANCEDBD")
            .Default(static () => !Symbols.Armv7mDcacheWritethrough.Value);

        ImxrtEnetNethifs = this.Config<int>("IMXRT_ENET_NETHIFS")
            .Default(1);

        ImxrtEnetPhyinit = this.Config<bool>("IMXRT_ENET_PHYINIT")
            .Prompt("Board-specific PHY Initialization")
            .Default(false)
            .Help("Some boards require specialized initialization of the PHY before it\ncan be used.  This may include such things as configuring GPIOs,\nresetting the PHY, etc.  If CONFIG_IMXRT_ENET_PHYINIT is defined in\nthe configuration then the board specific logic must provide\nimxrt_phy_boardinitialize();  The i.MXRT ENET driver will call this\nfunction one time before it first uses the PHY.");

        if (Symbols.ImxrtEnet.Value)
        {
            ImxrtPhyPolling = this.Config<bool>("IMXRT_PHY_POLLING")
                .Prompt("Support network monitoring by polling the PHY")
                .Default(false)
                .Help("Some boards may not have an interrupt connected to the PHY.\nThis option allows the network monitor to be used by polling the\nthe PHY for status.");
            if (Symbols.ImxrtPhyPolling.Value)
            {
                Symbols.ArchPhyPolled.Value = true;
            }
        }
    }
}

internal sealed class ImxrtMemoryConfigurationMenu : Menu
{
    public enum IMxRtBootConfiguration { Ocram, Sdram, Nor, Sram }
    public enum IMxRtPrimaryRam { OcramPrimary, SdramPrimary, SramPrimary }
    public Config<bool> ImxrtInitFlexram { get; private set; } = null!;
    public Config<int> ImxrtDtcm { get; private set; } = null!;
    public Config<int> ImxrtItcm { get; private set; } = null!;
    public Config<bool> ImxrtSemcSdram { get; private set; } = null!;
    public Config<Hex> ImxrtSdramStart { get; private set; } = null!;
    public Config<int> ImxrtSdramSize { get; private set; } = null!;
    public Config<bool> ImxrtSemcSram { get; private set; } = null!;
    public Config<Hex> ImxrtSramStart { get; private set; } = null!;
    public Config<int> ImxrtSramSize { get; private set; } = null!;
    public Config<bool> ImxrtSemcNor { get; private set; } = null!;
    public Choice<IMxRtBootConfiguration> SelectedIMxRtBootConfiguration { get; private set; } = null!;
    public Choice<IMxRtPrimaryRam> SelectedIMxRtPrimaryRam { get; private set; } = null!;
    public ImxrtIMxRtHeapConfigurationMenu IMxRtHeapConfiguration { get; private set; } = null!;
    public Config<bool> ImxrtFlexramPartition { get; private set; } = null!;

    internal ImxrtMemoryConfigurationMenu() : base("Memory Configuration")
    {
        ImxrtInitFlexram = this.Config<bool>("IMXRT_INIT_FLEXRAM")
            .Prompt("Calls out to the board code to set GPR16-18")
            .Help("Some configuration will need to map flexRAM\nthis must be done prior to data/bss etc init.");

        if (Symbols.Armv7mHaveDtcm.Value)
        {
            ImxrtDtcm = this.Config<int>("IMXRT_DTCM")
                .Prompt("FLEXRAM DTCM Size in K")
                .Default(128);
        }

        if (Symbols.Armv7mHaveItcm.Value)
        {
            ImxrtItcm = this.Config<int>("IMXRT_ITCM")
                .Prompt("FLEXRAM ITCM Size in K")
                .Default(128);
        }

        if (Symbols.ImxrtSemc.Value)
        {
            ImxrtSemcSdram = this.Config<bool>("IMXRT_SEMC_SDRAM")
                .Prompt("External SDRAM installed")
                .Default(false);
        }

        if (ImxrtSemcSdram.Value)
        {
            ImxrtSdramStart = this.Config<Hex>("IMXRT_SDRAM_START")
                .Prompt("SDRAM start address")
                .Default(static () => RuleValue.From("0x10000000"));

            ImxrtSdramSize = this.Config<int>("IMXRT_SDRAM_SIZE")
                .Prompt("SDRAM size (bytes)")
                .Default(268435456);
        }

        if (Symbols.ImxrtSemc.Value)
        {
            ImxrtSemcSram = this.Config<bool>("IMXRT_SEMC_SRAM")
                .Prompt("External SRAM installed")
                .Default(false);
        }

        if (ImxrtSemcSram.Value)
        {
            ImxrtSramStart = this.Config<Hex>("IMXRT_SRAM_START")
                .Prompt("SRAM start address")
                .Default(static () => RuleValue.From("0x10000000"));

            ImxrtSramSize = this.Config<int>("IMXRT_SRAM_SIZE")
                .Prompt("SRAM size (bytes)")
                .Default(268435456);
        }

        if (Symbols.ImxrtSemc.Value)
        {
            ImxrtSemcNor = this.Config<bool>("IMXRT_SEMC_NOR")
                .Prompt("External NOR FLASH installed")
                .Default(false);
        }

        SelectedIMxRtBootConfiguration = this.Choice<IMxRtBootConfiguration>(choice =>
        {
            choice.Prompt("i.MX RT Boot Configuration");
            choice.Default(IMxRtBootConfiguration.Nor, when: () => ImxrtSemcNor.Value);
            choice.Default(IMxRtBootConfiguration.Sdram, when: () => ImxrtSemcSdram.Value && !ImxrtSemcNor.Value);
            choice.Default(IMxRtBootConfiguration.Sram, when: () => ImxrtSemcSram.Value && !ImxrtSemcSdram.Value && !ImxrtSemcNor.Value);
            choice.Default(IMxRtBootConfiguration.Ocram, when: () => !ImxrtSemcSram.Value && !ImxrtSemcSdram.Value && !ImxrtSemcNor.Value);
            choice.Help("The startup code needs to know if the code is running from internal\nOCRAM, external SDRAM, external NOR, or external SDRAM in order to\ninitialize properly.  Note that the boot device is not known for\ncases where the code is copied into RAM by a bootloader.");

            if (Symbols.BootRunfromisram.Value)
            {
                choice.Option(IMxRtBootConfiguration.Ocram, "IMXRT_BOOT_OCRAM", "Running from internal OCRAM");
            }

            if (Symbols.BootRunfromsdram.Value)
            {
                if (ImxrtSemcSdram.Value)
                {
                    choice.Option(IMxRtBootConfiguration.Sdram, "IMXRT_BOOT_SDRAM", "Running from external SDRAM");
                }
            }

            if (Symbols.BootRunfromflash.Value)
            {
                if (ImxrtSemcNor.Value)
                {
                    choice.Option(IMxRtBootConfiguration.Nor, "IMXRT_BOOT_NOR", "Running from external NOR FLASH");
                }
            }

            if (Symbols.BootRunfromextsram.Value)
            {
                if (ImxrtSemcSram.Value)
                {
                    choice.Option(IMxRtBootConfiguration.Sram, "IMXRT_BOOT_SRAM", "Running from external SRAM");
                }
            }
        });

        SelectedIMxRtPrimaryRam = this.Choice<IMxRtPrimaryRam>(choice =>
        {
            choice.Prompt("i.MX RT Primary RAM");
            choice.Default(IMxRtPrimaryRam.OcramPrimary);
            choice.Help("The primary RAM is the RAM that contains the system BLOB's .data and\n.bss.  The unused portion of the primary RAM will automatically be\nadded to the system heap.");

            choice.Option(IMxRtPrimaryRam.OcramPrimary, "IMXRT_OCRAM_PRIMARY", "Internal OCRAM primary");

            if (ImxrtSemcSdram.Value)
            {
                choice.Option(IMxRtPrimaryRam.SdramPrimary, "IMXRT_SDRAM_PRIMARY", "External SDRAM primary");
            }

            if (ImxrtSemcSram.Value)
            {
                choice.Option(IMxRtPrimaryRam.SramPrimary, "IMXRT_SRAM_PRIMARY", "External SRAM primary");
            }
        });

        IMxRtHeapConfiguration = this.Add(new ImxrtIMxRtHeapConfigurationMenu());

        if (Symbols.ArchFamilyImxrt117x.Value)
        {
            ImxrtFlexramPartition = this.Config<bool>("IMXRT_FLEXRAM_PARTITION")
                .Prompt("Set FlexRAM Partitioning");
        }
    }
}

internal sealed class ImxrtLpi2cConfigurationMenu : Menu
{
    public Config<bool> ImxrtLpi2cDma { get; private set; } = null!;
    public Config<int> ImxrtLpi2cDmaMaxmsg { get; private set; } = null!;
    public Config<bool> ImxrtLpi2cDyntimeo { get; private set; } = null!;
    public Config<int> ImxrtLpi2cDyntimeoUsecperbyte { get; private set; } = null!;
    public Config<int> ImxrtLpi2cDyntimeoStartstop { get; private set; } = null!;
    public Config<int> ImxrtLpi2cTimeosec { get; private set; } = null!;
    public Config<int> ImxrtLpi2cTimeoms { get; private set; } = null!;
    public Config<int> ImxrtLpi2cTimeoticks { get; private set; } = null!;

    internal ImxrtLpi2cConfigurationMenu() : base("LPI2C Configuration")
    {
        if (Symbols.ImxrtLpi2c.Value && Symbols.ImxrtEdma.Value && !Symbols.I2cPolled.Value)
        {
            ImxrtLpi2cDma = this.Config<bool>("IMXRT_LPI2C_DMA")
                .Prompt("I2C DMA Support")
                .Default(false)
                .Help("This option enables the DMA for I2C transfers.\nNote: The user can define CONFIG_I2C_DMAPRIO: a custom priority value\nfor the I2C dma streams, else the default priority level is set to\nmedium.");
        }

        if (ImxrtLpi2cDma.Value)
        {
            ImxrtLpi2cDmaMaxmsg = this.Config<int>("IMXRT_LPI2C_DMA_MAXMSG")
                .Prompt("Maximum number messages that will be DMAed")
                .Default(8)
                .Help("This option set the number of mesg that can be in a transfer.\nIt is used to allocate space for the 16 bit LPI2C commands\nthat will be DMA-ed to the LPI2C device.");
        }

        if (Symbols.ImxrtLpi2c.Value)
        {
            ImxrtLpi2cDyntimeo = this.Config<bool>("IMXRT_LPI2C_DYNTIMEO")
                .Prompt("Use dynamic timeouts")
                .Default(false);
        }

        if (ImxrtLpi2cDyntimeo.Value)
        {
            ImxrtLpi2cDyntimeoUsecperbyte = this.Config<int>("IMXRT_LPI2C_DYNTIMEO_USECPERBYTE")
                .Prompt("Timeout Microseconds per Byte")
                .Default(500);
        }

        if (ImxrtLpi2cDyntimeo.Value)
        {
            ImxrtLpi2cDyntimeoStartstop = this.Config<int>("IMXRT_LPI2C_DYNTIMEO_STARTSTOP")
                .Prompt("Timeout for Start/Stop (Milliseconds)")
                .Default(1000);
        }

        if (Symbols.ImxrtLpi2c.Value)
        {
            ImxrtLpi2cTimeosec = this.Config<int>("IMXRT_LPI2C_TIMEOSEC")
                .Prompt("Timeout seconds")
                .Default(0);
        }

        if (Symbols.ImxrtLpi2c.Value && !ImxrtLpi2cDyntimeo.Value)
        {
            ImxrtLpi2cTimeoms = this.Config<int>("IMXRT_LPI2C_TIMEOMS")
                .Prompt("Timeout Milliseconds")
                .Default(500);
        }

        if (Symbols.ImxrtLpi2c.Value && !ImxrtLpi2cDyntimeo.Value)
        {
            ImxrtLpi2cTimeoticks = this.Config<int>("IMXRT_LPI2C_TIMEOTICKS")
                .Prompt("Timeout for Done and Stop (ticks)")
                .Default(500);
        }
    }
}

internal sealed class ImxrtUsdhcConfigurationMenu : Menu
{
    public enum BusWidthForUsdhc1 { Only, D4 }
    public enum BusWidthForUsdhc2 { Only, D4, D8 }
    public Config<bool> ImxrtUsdhcDma { get; private set; } = null!;
    public Choice<BusWidthForUsdhc1> SelectedBusWidthForUsdhc1 { get; private set; } = null!;
    public Config<bool> ImxrtUsdhc1InvertCd { get; private set; } = null!;
    public Choice<BusWidthForUsdhc2> SelectedBusWidthForUsdhc2 { get; private set; } = null!;
    public Config<bool> ImxrtUsdhc2InvertCd { get; private set; } = null!;

    internal ImxrtUsdhcConfigurationMenu() : base("USDHC Configuration")
    {
        ImxrtUsdhcDma = this.Config<bool>("IMXRT_USDHC_DMA")
            .Prompt("Support DMA data transfers")
            .Default(true)
            .Help("Support DMA data transfers.\nEnable SD card DMA data transfers.  This is marginally optional.\nFor most usages, SD accesses will cause data overruns if used without\nDMA.");
        if (Symbols.ImxrtUsdhcDma.Value)
        {
            Symbols.SdioDma.Value = true;
        }

        if (Symbols.ImxrtUsdhc1.Value)
        {
            SelectedBusWidthForUsdhc1 = this.Choice<BusWidthForUsdhc1>(choice =>
            {
                choice.Prompt("Bus width for USDHC1");
                choice.Default(BusWidthForUsdhc1.Only);

                choice.Option(BusWidthForUsdhc1.Only, "IMXRT_USDHC1_WIDTH_D1_ONLY", "One bit");

                choice.Option(BusWidthForUsdhc1.D4, "IMXRT_USDHC1_WIDTH_D1_D4", "Four bit");
            });
        }

        if (Symbols.ImxrtUsdhc1.Value)
        {
            ImxrtUsdhc1InvertCd = this.Config<bool>("IMXRT_USDHC1_INVERT_CD")
                .Prompt("Invert the USDHC1 CD")
                .Default(false)
                .Help("If the board defines PIN_USDHC1_CD the CD_B input to the USDHC it is\nassumed to be active low. Selecting IMXRT_USDHC1_INVERT_CD will make it\nactive high.\n\nIf the board defines PIN_USDHC1_CD_GPIO it is assumed to be active low.\nSelecting IMXRT_USDHC1_INVERT_CD will make it active high.");
        }

        if (Symbols.ImxrtUsdhc2.Value)
        {
            SelectedBusWidthForUsdhc2 = this.Choice<BusWidthForUsdhc2>(choice =>
            {
                choice.Prompt("Bus width for USDHC2");
                choice.Default(BusWidthForUsdhc2.D4);

                choice.Option(BusWidthForUsdhc2.Only, "IMXRT_USDHC2_WIDTH_D1_ONLY", "One bit");

                choice.Option(BusWidthForUsdhc2.D4, "IMXRT_USDHC2_WIDTH_D1_D4", "Four bit");

                choice.Option(BusWidthForUsdhc2.D8, "IMXRT_USDHC2_WIDTH_D1_D8", "Eight bit");
            });
        }

        if (Symbols.ImxrtUsdhc2.Value)
        {
            ImxrtUsdhc2InvertCd = this.Config<bool>("IMXRT_USDHC2_INVERT_CD")
                .Prompt("Invert the USDHC2 CD")
                .Default(false)
                .Help("If the board defines PIN_USDHC2_CD the CD_B input to the USDHC it is\nassumed to be active low. Selecting IMXRT_USDHC_INVERT_CD will make it\nactive high.\n\nIf the board defines PIN_USDHC2_CD_GPIO it is assumed to be active low.\nSelecting IMXRT_USDHC2_INVERT_CD will make it active high.");
        }
    }
}

internal sealed class ImxrtEDMAConfigurationMenu : Menu
{
    public Config<int> ImxrtEdmaNtcd { get; private set; } = null!;
    public Config<bool> ImxrtEdmaElink { get; private set; } = null!;
    public Config<bool> ImxrtEdmaErca { get; private set; } = null!;
    public Config<bool> ImxrtEdmaHoe { get; private set; } = null!;
    public Config<bool> ImxrtEdmaClm { get; private set; } = null!;
    public Config<bool> ImxrtEdmaEmlim { get; private set; } = null!;
    public Config<bool> ImxrtEdmaEdbg { get; private set; } = null!;

    internal ImxrtEDMAConfigurationMenu() : base("eDMA Configuration")
    {
        ImxrtEdmaNtcd = this.Config<int>("IMXRT_EDMA_NTCD")
            .Prompt("Number of transfer descriptors")
            .Default(0)
            .Help("Number of pre-allocated transfer descriptors.  Needed for scatter-\ngather DMA.  Make to be set to zero to disable in-memory TCDs in\nwhich case only the TCD channel registers will be used and scatter-\nwill not be supported.");

        ImxrtEdmaElink = this.Config<bool>("IMXRT_EDMA_ELINK")
            .Prompt("Channeling Linking")
            .Default(false)
            .Help("This option enables optional minor or major loop channel linking:\n\nMinor loop channel linking:  As the channel completes the minor\nloop, this flag enables linking to another channel. The link target\nchannel initiates a channel service request via an internal\nmechanism that sets the TCDn_CSR[START] bit of the specified\nchannel.\n\nIf minor loop channel linking is disabled, this link mechanism is\nsuppressed in favor of the major loop channel linking.\n\nMajor loop channel linking:  As the channel completes the minor\nloop, this option enables the linking to another channel. The link\ntarget channel initiates a channel service request via an internal\nmechanism that sets the TCDn_CSR[START] bit of the linked channel.");

        ImxrtEdmaErca = this.Config<bool>("IMXRT_EDMA_ERCA")
            .Prompt("Round Robin Channel Arbitration")
            .Default(false)
            .Help("Normally, a fixed priority arbitration is used for channel\nselection.  If this option is selected, round robin arbitration is\nused for channel selection.");

        ImxrtEdmaHoe = this.Config<bool>("IMXRT_EDMA_HOE")
            .Prompt("Halt On Error")
            .Default(true)
            .Help("Any error causes the HALT bit to set. Subsequently, all service\nrequests are ignored until the HALT bit is cleared.");

        ImxrtEdmaClm = this.Config<bool>("IMXRT_EDMA_CLM")
            .Prompt("Continuous Link Mode")
            .Default(false)
            .Help("By default, A minor loop channel link made to itself goes through\nchannel arbitration before being activated again.  If this option is\nselected, a minor loop channel link made to itself does not go\nthrough channel arbitration before being activated again. Upon minor\nloop completion, the channel activates again if that channel has a\nminor loop channel link enabled and the link channel is itself. This\neffectively applies the minor loop offsets and restarts the next\nminor loop.");

        ImxrtEdmaEmlim = this.Config<bool>("IMXRT_EDMA_EMLIM")
            .Prompt("Minor Loop Mapping")
            .Default(false)
            .Help("Normally TCD word 2 is a 32-bit NBYTES field.  When this option is\nenabled, TCD word 2 is redefined to include individual enable fields,\nan offset field, and the NBYTES field.  The individual enable fields\nallow the minor loop offset to be applied to the source address, the\ndestination address, or both. The NBYTES field is reduced when either\noffset is enabled.");

        ImxrtEdmaEdbg = this.Config<bool>("IMXRT_EDMA_EDBG")
            .Prompt("Enable Debug")
            .Default(false)
            .Help("When in debug mode, the DMA stalls the start of a new channel. Executing\nchannels are allowed to complete. Channel execution resumes when the\nsystem exits debug mode or the EDBG bit is cleared");
    }
}

internal sealed class ImxrtLpspiConfigurationMenu : Menu
{
    public Config<bool> ImxrtLpspiDma { get; private set; } = null!;
    public Config<int> ImxrtLpspiDmathreshold { get; private set; } = null!;
    public Config<bool> ImxrtLpspi1Dma { get; private set; } = null!;
    public Config<bool> ImxrtLpspi2Dma { get; private set; } = null!;
    public Config<bool> ImxrtLpspi3Dma { get; private set; } = null!;
    public Config<bool> ImxrtLpspi4Dma { get; private set; } = null!;

    internal ImxrtLpspiConfigurationMenu() : base("LPSPI Configuration")
    {
        if (Symbols.ImxrtEdma.Value)
        {
            ImxrtLpspiDma = this.Config<bool>("IMXRT_LPSPI_DMA")
                .Prompt("LPSPI DMA")
                .Default(false)
                .Help("Use DMA to improve LPSPI transfer performance.");
        }

        if (ImxrtLpspiDma.Value)
        {
            ImxrtLpspiDmathreshold = this.Config<int>("IMXRT_LPSPI_DMATHRESHOLD")
                .Prompt("LPSPI DMA threshold")
                .Default(4)
                .Help("When SPI DMA is enabled, small DMA transfers will still be performed\nby polling logic.  But we need a threshold value to determine what\nis small.");
        }

        if (Symbols.ImxrtLpspi1.Value && ImxrtLpspiDma.Value)
        {
            ImxrtLpspi1Dma = this.Config<bool>("IMXRT_LPSPI1_DMA")
                .Prompt("LPSPI1 DMA")
                .Default(false)
                .Help("Use DMA to improve LPSPI1 transfer performance.");
        }

        if (Symbols.ImxrtLpspi2.Value && ImxrtLpspiDma.Value)
        {
            ImxrtLpspi2Dma = this.Config<bool>("IMXRT_LPSPI2_DMA")
                .Prompt("LPSPI2 DMA")
                .Default(false)
                .Help("Use DMA to improve LPSPI2 transfer performance.");
        }

        if (Symbols.ImxrtLpspi3.Value && ImxrtLpspiDma.Value)
        {
            ImxrtLpspi3Dma = this.Config<bool>("IMXRT_LPSPI3_DMA")
                .Prompt("LPSPI3 DMA")
                .Default(false)
                .Help("Use DMA to improve LPSPI3 transfer performance.");
        }

        if (Symbols.ImxrtLpspi4.Value && ImxrtLpspiDma.Value)
        {
            ImxrtLpspi4Dma = this.Config<bool>("IMXRT_LPSPI4_DMA")
                .Prompt("LPSPI4 DMA")
                .Default(false)
                .Help("Use DMA to improve SPI4 transfer performance.");
        }
    }
}

internal sealed class ImxrtRtcConfigurationMenu : Menu
{
    public Config<int> ImxrtRtcMagicReg { get; private set; } = null!;
    public Config<Hex> ImxrtRtcMagic { get; private set; } = null!;

    internal ImxrtRtcConfigurationMenu() : base("RTC Configuration")
    {
        ImxrtRtcMagicReg = this.Config<int>("IMXRT_RTC_MAGIC_REG")
            .Prompt("RTC SNVS GPR")
            .Default(0)
            .Range(static () => RuleValue.From("0"), static () => RuleValue.From("3"))
            .Help("The BKP register used to store/check the Magic value to determine if\nRTC is already setup");

        ImxrtRtcMagic = this.Config<Hex>("IMXRT_RTC_MAGIC")
            .Prompt("RTC Magic 1")
            .Default(static () => RuleValue.From("0xfacefeed"))
            .Help("Value used as Magic to determine if the RTC is already setup");
    }
}

internal sealed class ImxrtLcdConfigurationMenu : Menu
{
    public enum InputBitsPerPixel { Bpp8Lut, Bpp8, Bpp15, Bpp16, Bpp24, Bpp32 }
    public enum OutputBusWidth { Value8, Value16, Value18, Value24 }
    public Config<int> ImxrtLcdVideoPllFreq { get; private set; } = null!;
    public Config<Hex> ImxrtLcdVrambase { get; private set; } = null!;
    public Config<int> ImxrtLcdRefreshFreq { get; private set; } = null!;
    public Config<bool> ImxrtLcdBacklight { get; private set; } = null!;
    public Choice<InputBitsPerPixel> SelectedInputBitsPerPixel { get; private set; } = null!;
    public Config<bool> ImxrtLcdBgr { get; private set; } = null!;
    public Choice<OutputBusWidth> SelectedOutputBusWidth { get; private set; } = null!;
    public Config<Hex> ImxrtLcdBackcolor { get; private set; } = null!;
    public Config<int> ImxrtLcdHwidth { get; private set; } = null!;
    public Config<int> ImxrtLcdHpulse { get; private set; } = null!;
    public Config<int> ImxrtLcdHfrontporch { get; private set; } = null!;
    public Config<int> ImxrtLcdHbackporch { get; private set; } = null!;
    public Config<int> ImxrtLcdVheight { get; private set; } = null!;
    public Config<int> ImxrtLcdVpulse { get; private set; } = null!;
    public Config<int> ImxrtLcdVfrontporch { get; private set; } = null!;
    public Config<int> ImxrtLcdVbackporch { get; private set; } = null!;
    public Config<bool> ImxrtVsyncActiveHigh { get; private set; } = null!;
    public Config<bool> ImxrtHsyncActiveHigh { get; private set; } = null!;
    public Config<bool> ImxrtDataenActiveHigh { get; private set; } = null!;
    public Config<bool> ImxrtDataRisingEdge { get; private set; } = null!;

    internal ImxrtLcdConfigurationMenu() : base("LCD Configuration")
    {
        ImxrtLcdVideoPllFreq = this.Config<int>("IMXRT_LCD_VIDEO_PLL_FREQ")
            .Prompt("Video PLL Frequency")
            .Default(92000000)
            .Range(static () => RuleValue.From("41500000"), static () => RuleValue.From("1300000000"))
            .Help("Frequency of Video PLL.");

        ImxrtLcdVrambase = this.Config<Hex>("IMXRT_LCD_VRAMBASE")
            .Prompt("Video RAM base address")
            .Default(static () => RuleValue.From("0x80000000"))
            .Help("Base address of the video RAM frame buffer.\nDefault: SDRAM");

        ImxrtLcdRefreshFreq = this.Config<int>("IMXRT_LCD_REFRESH_FREQ")
            .Prompt("LCD refresh rate (Hz)")
            .Default(60)
            .Help("LCD refresh rate (Hz)");

        ImxrtLcdBacklight = this.Config<bool>("IMXRT_LCD_BACKLIGHT")
            .Prompt("Enable backlight")
            .Default(true)
            .Help("Enable backlight support.  If IMXRT_LCD_BACKLIGHT is selected, then\nthe board-specific logic must provide this IMXRT_backlight()\ninterface so that the LCD driver can turn the backlight on and off\nas necessary.  You should select this option and implement\nIMXRT_backlight() if your board provides GPIO control over the\nbacklight.  This interface provides only ON/OFF control of the\nbacklight.  If you want finer control over the backlight level (for\nexample, using PWM), then this interface would need to be extended.");

        SelectedInputBitsPerPixel = this.Choice<InputBitsPerPixel>(choice =>
        {
            choice.Prompt("Input Bits per pixel");
            choice.Default(InputBitsPerPixel.Bpp16);

            choice.Option(InputBitsPerPixel.Bpp8Lut, "IMXRT_LCD_INPUT_BPP8_LUT", "8 BPP Color Map");
            if (choice.Is(InputBitsPerPixel.Bpp8Lut))
            {
                Symbols.FbCmap.Value = true;
            }

            choice.Option(InputBitsPerPixel.Bpp8, "IMXRT_LCD_INPUT_BPP8", "8 BPP RGB_332");

            choice.Option(InputBitsPerPixel.Bpp15, "IMXRT_LCD_INPUT_BPP15", "16 BPP RGB_555");

            choice.Option(InputBitsPerPixel.Bpp16, "IMXRT_LCD_INPUT_BPP16", "16 BPP RGB_565");

            choice.Option(InputBitsPerPixel.Bpp24, "IMXRT_LCD_INPUT_BPP24", "24 BPP RGB_888");

            choice.Option(InputBitsPerPixel.Bpp32, "IMXRT_LCD_INPUT_BPP32", "32 BPP RGB_0888");
        });

        ImxrtLcdBgr = this.Config<bool>("IMXRT_LCD_BGR")
            .Prompt("Blue-Green-Red color order")
            .Default(false)
            .Help("This option selects BGR color order vs. default RGB");

        SelectedOutputBusWidth = this.Choice<OutputBusWidth>(choice =>
        {
            choice.Prompt("Output Bus width");
            choice.Default(OutputBusWidth.Value16);

            choice.Option(OutputBusWidth.Value8, "IMXRT_LCD_OUTPUT_8", "8 Bit LCD Bus");

            choice.Option(OutputBusWidth.Value16, "IMXRT_LCD_OUTPUT_16", "16 Bit LCD Bus");

            choice.Option(OutputBusWidth.Value18, "IMXRT_LCD_OUTPUT_18", "18 Bit LCD Bus");

            choice.Option(OutputBusWidth.Value24, "IMXRT_LCD_OUTPUT_24", "24 Bit LCD Bus");
        });

        ImxrtLcdBackcolor = this.Config<Hex>("IMXRT_LCD_BACKCOLOR")
            .Prompt("Initial background color")
            .Default(static () => RuleValue.From("0x0"))
            .Help("Initial background color");

        ImxrtLcdHwidth = this.Config<int>("IMXRT_LCD_HWIDTH")
            .Prompt("Display width (pixels)")
            .Default(480)
            .Help("Horizontal width the display in pixels");

        ImxrtLcdHpulse = this.Config<int>("IMXRT_LCD_HPULSE")
            .Prompt("Horizontal pulse")
            .Default(41);

        ImxrtLcdHfrontporch = this.Config<int>("IMXRT_LCD_HFRONTPORCH")
            .Prompt("Horizontal front porch")
            .Default(4);

        ImxrtLcdHbackporch = this.Config<int>("IMXRT_LCD_HBACKPORCH")
            .Prompt("Horizontal back porch")
            .Default(8);

        ImxrtLcdVheight = this.Config<int>("IMXRT_LCD_VHEIGHT")
            .Prompt("Display height (rows)")
            .Default(272)
            .Help("Vertical height of the display in rows");

        ImxrtLcdVpulse = this.Config<int>("IMXRT_LCD_VPULSE")
            .Prompt("Vertical pulse")
            .Default(10);

        ImxrtLcdVfrontporch = this.Config<int>("IMXRT_LCD_VFRONTPORCH")
            .Prompt("Vertical front porch")
            .Default(4);

        ImxrtLcdVbackporch = this.Config<int>("IMXRT_LCD_VBACKPORCH")
            .Prompt("Vertical back porch")
            .Default(2);

        ImxrtVsyncActiveHigh = this.Config<bool>("IMXRT_VSYNC_ACTIVE_HIGH")
            .Prompt("V-sync active high")
            .Default(false);

        ImxrtHsyncActiveHigh = this.Config<bool>("IMXRT_HSYNC_ACTIVE_HIGH")
            .Prompt("H-sync active high")
            .Default(false);

        ImxrtDataenActiveHigh = this.Config<bool>("IMXRT_DATAEN_ACTIVE_HIGH")
            .Prompt("Data enable active high")
            .Default(true);

        ImxrtDataRisingEdge = this.Config<bool>("IMXRT_DATA_RISING_EDGE")
            .Prompt("Data clock rising edge")
            .Default(true);
    }
}

internal sealed class ImxrtTimerConfigurationMenu : Menu
{
    public Config<int> ImxrtTicklessTimer { get; private set; } = null!;
    public Config<int> ImxrtTicklessChannel { get; private set; } = null!;

    internal ImxrtTimerConfigurationMenu() : base("Timer Configuration")
    {
        if (Symbols.SchedTickless.Value)
        {
            ImxrtTicklessTimer = this.Config<int>("IMXRT_TICKLESS_TIMER")
                .Prompt("Tickless hardware timer")
                .Default(1)
                .Range(static () => RuleValue.From("1"), static () => RuleValue.From("2"))
                .Help("If the Tickless OS feature is enabled, then one clock must be\nassigned to provided the GPT timer needed by the OS.");

            ImxrtTicklessChannel = this.Config<int>("IMXRT_TICKLESS_CHANNEL")
                .Prompt("Tickless timer channel")
                .Default(1)
                .Range(static () => RuleValue.From("1"), static () => RuleValue.From("3"))
                .Help("If the Tickless OS feature is enabled, the one clock must be\nassigned to provided the free-running timer needed by the OS\nand one channel on that clock is needed to handle intervals.");
        }
    }
}

internal sealed class ImxrtUsbOtg1HostControllerDriverHcdOptionsMenu : Menu
{
    public Config<int> ImxrtEhciUsb1Nqhs { get; private set; } = null!;
    public Config<int> ImxrtEhciUsb1Nqtds { get; private set; } = null!;
    public Config<int> ImxrtEhciUsb1Bufsize { get; private set; } = null!;
    public Config<bool> ImxrtEhciUsb1Preallocate { get; private set; } = null!;

    internal ImxrtUsbOtg1HostControllerDriverHcdOptionsMenu() : base("USB OTG1 Host Controller Driver (HCD) options")
    {
        ImxrtEhciUsb1Nqhs = this.Config<int>("IMXRT_EHCI_USB1_NQHS")
            .Prompt("Number of Queue Head (QH) structures")
            .Default(4)
            .Help("Configurable number of Queue Head (QH) structures.  The default is\none per Root hub port plus one for EP0 (4).");

        ImxrtEhciUsb1Nqtds = this.Config<int>("IMXRT_EHCI_USB1_NQTDS")
            .Prompt("Number of Queue Element Transfer Descriptor (qTDs)")
            .Default(6)
            .Help("Configurable number of Queue Element Transfer Descriptor (qTDs).\nThe default is one per root hub plus three from EP0 (6).");

        ImxrtEhciUsb1Bufsize = this.Config<int>("IMXRT_EHCI_USB1_BUFSIZE")
            .Prompt("Size of one request/descriptor buffer")
            .Default(128)
            .Help("The size of one request/descriptor buffer in bytes.  The TD buffe\nsize must be an even number of 32-bit words and must be large enough\nto hangle the largest transfer via a SETUP request.");

        ImxrtEhciUsb1Preallocate = this.Config<bool>("IMXRT_EHCI_USB1_PREALLOCATE")
            .Prompt("Preallocate descriptor pool")
            .Default(true)
            .Help("Select this option to pre-allocate EHCI queue and descriptor\nstructure pools in .bss.  Otherwise, these pools will be\ndynamically allocated using kmm_memalign().");
    }
}

internal sealed class ImxrtUsbOtg2HostControllerDriverHcdOptionsNotSupportedYetMenu : Menu
{
    public Config<int> ImxrtEhciUsb2Nqhs { get; private set; } = null!;
    public Config<int> ImxrtEhciUsb2Nqtds { get; private set; } = null!;
    public Config<int> ImxrtEhciUsb2Bufsize { get; private set; } = null!;
    public Config<bool> ImxrtEhciUsb2Preallocate { get; private set; } = null!;

    internal ImxrtUsbOtg2HostControllerDriverHcdOptionsNotSupportedYetMenu() : base("USB OTG2 Host Controller Driver (HCD) options: NOT SUPPORTED YET")
    {
        ImxrtEhciUsb2Nqhs = this.Config<int>("IMXRT_EHCI_USB2_NQHS")
            .Prompt("Number of Queue Head (QH) structures")
            .Default(4)
            .Help("Configurable number of Queue Head (QH) structures.  The default is\none per Root hub port plus one for EP0 (4).");

        ImxrtEhciUsb2Nqtds = this.Config<int>("IMXRT_EHCI_USB2_NQTDS")
            .Prompt("Number of Queue Element Transfer Descriptor (qTDs)")
            .Default(6)
            .Help("Configurable number of Queue Element Transfer Descriptor (qTDs).\nThe default is one per root hub plus three from EP0 (6).");

        ImxrtEhciUsb2Bufsize = this.Config<int>("IMXRT_EHCI_USB2_BUFSIZE")
            .Prompt("Size of one request/descriptor buffer")
            .Default(128)
            .Help("The size of one request/descriptor buffer in bytes.  The TD buffe\nsize must be an even number of 32-bit words and must be large enough\nto hangle the largest transfer via a SETUP request.");

        ImxrtEhciUsb2Preallocate = this.Config<bool>("IMXRT_EHCI_USB2_PREALLOCATE")
            .Prompt("Preallocate descriptor pool")
            .Default(true)
            .Help("Select this option to pre-allocate EHCI queue and descriptor\nstructure pools in .bss.  Otherwise, these pools will be\ndynamically allocated using kmm_memalign().");
    }
}

internal sealed class ImxrtUsbDeviceControllerDriverDcdOptionsMenu : Menu
{
    public Config<bool> ImxrtUsbdevNovbus { get; private set; } = null!;
    public Config<bool> ImxrtUsbdevFrameInterrupt { get; private set; } = null!;
    public Config<bool> ImxrtUsbdevRegdebug { get; private set; } = null!;

    internal ImxrtUsbDeviceControllerDriverDcdOptionsMenu() : base("USB device controller driver (DCD) options")
    {
        ImxrtUsbdevNovbus = this.Config<bool>("IMXRT_USBDEV_NOVBUS")
            .Prompt("No USB VBUS sensing")
            .Default(false);

        ImxrtUsbdevFrameInterrupt = this.Config<bool>("IMXRT_USBDEV_FRAME_INTERRUPT")
            .Prompt("USB frame interrupt")
            .Default(false)
            .Help("Handle USB Start-Of-Frame events.  Enable reading SOF from interrupt\nhandler vs. simply reading on demand. Probably a bad idea... Unless\nthere is some issue with sampling the SOF from hardware asynchronously.");

        if (Symbols.DebugUsbInfo.Value)
        {
            ImxrtUsbdevRegdebug = this.Config<bool>("IMXRT_USBDEV_REGDEBUG")
                .Prompt("Register level debug")
                .Default(false)
                .Help("Output detailed register-level USB device debug information.  Requires\nalso CONFIG_DEBUG_USB_INFO.");
        }
    }
}

internal sealed class ImxrtProgmemMtdConfigurationMenu : Menu
{
    public Config<int> ImxrtProgmemFlexspiInstance { get; private set; } = null!;
    public Config<bool> ImxrtProgmemOtaPartition { get; private set; } = null!;
    public Config<Hex> ImxrtMcubootHeaderSize { get; private set; } = null!;
    public Config<string> ImxrtOtaPrimarySlotDevpath { get; private set; } = null!;
    public Config<string> ImxrtOtaSecondarySlotDevpath { get; private set; } = null!;
    public Config<string> ImxrtOtaScratchDevpath { get; private set; } = null!;
    public Config<Hex> ImxrtOtaPrimarySlotOffset { get; private set; } = null!;
    public Config<Hex> ImxrtOtaSecondarySlotOffset { get; private set; } = null!;
    public Config<Hex> ImxrtOtaScratchOffset { get; private set; } = null!;
    public Config<Hex> ImxrtOtaSlotSize { get; private set; } = null!;
    public Config<Hex> ImxrtOtaScratchSize { get; private set; } = null!;

    internal ImxrtProgmemMtdConfigurationMenu() : base("Progmem MTD configuration")
    {
        if (Symbols.ImxrtProgmem.Value)
        {
            this.Comment("Progmem instance support");

            ImxrtProgmemFlexspiInstance = this.Config<int>("IMXRT_PROGMEM_FLEXSPI_INSTANCE")
                .Prompt("FlexSPI instance number (0 or 1)")
                .Default(1)
                .Help("FlexSPI instance number. Base address 0x60000000 is used for instance 0\nand 0x70000000 for instance 1. Other values are not supported.");
        }

        if (Symbols.ImxrtHaveOtaPartition.Value)
        {
            this.Comment("Application Image OTA Update support");

            ImxrtProgmemOtaPartition = this.Config<bool>("IMXRT_PROGMEM_OTA_PARTITION")
                .Prompt("MTD driver")
                .Default(false)
                .Help("Initialize an MTD driver for the Flash, which will\nadd an entry at /dev for application access from userspace.");
            if (Symbols.ImxrtProgmemOtaPartition.Value)
            {
                Symbols.Bch.Value = true;
                Symbols.Mtd.Value = true;
                Symbols.MtdByteWrite.Value = true;
                Symbols.MtdPartition.Value = true;
                Symbols.MtdProgmem.Value = true;
                Symbols.ImxrtProgmem.Value = true;
            }

            if (ImxrtProgmemOtaPartition.Value)
            {
                if (Symbols.ImxrtAppFormatMcuboot.Value)
                {
                    ImxrtMcubootHeaderSize = this.Config<Hex>("IMXRT_MCUBOOT_HEADER_SIZE")
                        .Default(static () => RuleValue.From("0x200"));
                }

                ImxrtOtaPrimarySlotDevpath = this.Config<string>("IMXRT_OTA_PRIMARY_SLOT_DEVPATH")
                    .Prompt("Application image primary slot device path")
                    .Default("/dev/ota0");

                ImxrtOtaSecondarySlotDevpath = this.Config<string>("IMXRT_OTA_SECONDARY_SLOT_DEVPATH")
                    .Prompt("Application image secondary slot device path")
                    .Default("/dev/ota1");

                ImxrtOtaScratchDevpath = this.Config<string>("IMXRT_OTA_SCRATCH_DEVPATH")
                    .Prompt("Scratch partition device path")
                    .Default("/dev/otascratch");

                ImxrtOtaPrimarySlotOffset = this.Config<Hex>("IMXRT_OTA_PRIMARY_SLOT_OFFSET")
                    .Prompt("MCUboot application image primary slot offset")
                    .Default(static () => RuleValue.From("0x40000"));

                ImxrtOtaSecondarySlotOffset = this.Config<Hex>("IMXRT_OTA_SECONDARY_SLOT_OFFSET")
                    .Prompt("MCUboot application image secondary slot offset")
                    .Default(static () => RuleValue.From("0x200000"));

                ImxrtOtaScratchOffset = this.Config<Hex>("IMXRT_OTA_SCRATCH_OFFSET")
                    .Prompt("MCUboot scratch partition offset")
                    .Default(static () => RuleValue.From("0x3c0000"));

                ImxrtOtaSlotSize = this.Config<Hex>("IMXRT_OTA_SLOT_SIZE")
                    .Prompt("MCUboot application image slot size (in bytes)")
                    .Default(static () => RuleValue.From("0x1c0000"));

                ImxrtOtaScratchSize = this.Config<Hex>("IMXRT_OTA_SCRATCH_SIZE")
                    .Prompt("MCUboot scratch partition size (in bytes)")
                    .Default(static () => RuleValue.From("0x40000"));
            }
        }
    }
}

internal sealed class ImxrtFlexIOPeripheralsMenu : Menu
{
    public enum Flexio1ClockSource { Pll4, Pll3Pfd2, Pll5, Pll3Sw }
    public enum Flexio2ClockSource { Pll4, Pll3Pfd2, Pll5, Pll3Sw }
    public Config<bool> ImxrtFlexio1 { get; private set; } = null!;
    public Choice<Flexio1ClockSource> SelectedFlexio1ClockSource { get; private set; } = null!;
    public Config<int> Flexio1Clk { get; private set; } = null!;
    public Config<int> Flexio1PredDivider { get; private set; } = null!;
    public Config<int> Flexio1PodfDivider { get; private set; } = null!;
    public Config<bool> ImxrtFlexio2 { get; private set; } = null!;
    public Choice<Flexio2ClockSource> SelectedFlexio2ClockSource { get; private set; } = null!;
    public Config<int> Flexio2Clk { get; private set; } = null!;
    public Config<int> Flexio2PredDivider { get; private set; } = null!;
    public Config<int> Flexio2PodfDivider { get; private set; } = null!;
    public Config<bool> ImxrtFlexio3 { get; private set; } = null!;

    internal ImxrtFlexIOPeripheralsMenu() : base("FlexIO Peripherals")
    {
        ImxrtFlexio1 = this.Config<bool>("IMXRT_FLEXIO1")
            .Prompt("FLEXIO1")
            .Default(false);
        if (Symbols.ImxrtFlexio1.Value)
        {
            Symbols.ImxrtFlexio.Value = true;
        }

        if (ImxrtFlexio1.Value && !Symbols.ImxrtClockconfigVer2.Value)
        {
            SelectedFlexio1ClockSource = this.Choice<Flexio1ClockSource>(choice =>
            {
                choice.Prompt("FLEXIO1 Clock Source");
                choice.Default(Flexio1ClockSource.Pll3Sw);
                choice.Help("The clock source that drives the FLEXIO.\nUsed to set FLEXIO1_CLK_SEL.");

                choice.Option(Flexio1ClockSource.Pll4, "FLEXIO1_CLK_PLL4", "PLL4");

                choice.Option(Flexio1ClockSource.Pll3Pfd2, "FLEXIO1_CLK_PLL3_PFD2", "PLL3_PFD2");

                if (Symbols.ArchFamilyImxrt105x.Value || Symbols.ArchFamilyImxrt106x.Value || Symbols.ArchFamilyImxrt117x.Value)
                {
                    choice.Option(Flexio1ClockSource.Pll5, "FLEXIO1_CLK_PLL5", "PLL5");
                }

                choice.Option(Flexio1ClockSource.Pll3Sw, "FLEXIO1_CLK_PLL3_SW", "PLL3_SW_CLK");
            });

            Flexio1Clk = this.Config<int>("FLEXIO1_CLK")
                .Default(0, when: () => SelectedFlexio1ClockSource.Is(Flexio1ClockSource.Pll4))
                .Default(1, when: () => SelectedFlexio1ClockSource.Is(Flexio1ClockSource.Pll3Pfd2))
                .Default(2, when: () => SelectedFlexio1ClockSource.Is(Flexio1ClockSource.Pll5))
                .Default(3, when: () => SelectedFlexio1ClockSource.Is(Flexio1ClockSource.Pll3Sw));

            Flexio1PredDivider = this.Config<int>("FLEXIO1_PRED_DIVIDER")
                .Prompt("FLEXIO1 Predivider")
                .Range(static () => RuleValue.From("1"), static () => RuleValue.From("8"))
                .Default(2)
                .Help("The clock source predivider value (FLEXIO1_PRED). [1-8]");

            Flexio1PodfDivider = this.Config<int>("FLEXIO1_PODF_DIVIDER")
                .Prompt("FLEXIO1 Divider")
                .Range(static () => RuleValue.From("1"), static () => RuleValue.From("8"))
                .Default(8)
                .Help("The clock source divider value (FLEXIO1_PODF). [1-8]");
        }

        if (Symbols.ArchFamilyImxrt105x.Value || Symbols.ArchFamilyImxrt106x.Value || Symbols.ArchFamilyImxrt117x.Value)
        {
            ImxrtFlexio2 = this.Config<bool>("IMXRT_FLEXIO2")
                .Prompt("FLEXIO2")
                .Default(false);
            if (Symbols.ImxrtFlexio2.Value)
            {
                Symbols.ImxrtFlexio.Value = true;
            }

            if ((ImxrtFlexio2.Value || Symbols.ImxrtFlexio3.Value) && !Symbols.ImxrtClockconfigVer2.Value)
            {
                SelectedFlexio2ClockSource = this.Choice<Flexio2ClockSource>(choice =>
                {
                    choice.Prompt("FLEXIO2 Clock Source");
                    choice.Default(Flexio2ClockSource.Pll3Sw);
                    choice.Help("The clock source that drives the FLEXIO.\nUsed to set FLEXIO2_CLK_SEL.");

                    choice.Option(Flexio2ClockSource.Pll4, "FLEXIO2_CLK_PLL4", "PLL4");

                    choice.Option(Flexio2ClockSource.Pll3Pfd2, "FLEXIO2_CLK_PLL3_PFD2", "PLL3_PFD2");

                    choice.Option(Flexio2ClockSource.Pll5, "FLEXIO2_CLK_PLL5", "PLL5");

                    choice.Option(Flexio2ClockSource.Pll3Sw, "FLEXIO2_CLK_PLL3_SW", "PLL3_SW_CLK");
                });

                Flexio2Clk = this.Config<int>("FLEXIO2_CLK")
                    .Default(0, when: () => SelectedFlexio2ClockSource.Is(Flexio2ClockSource.Pll4))
                    .Default(1, when: () => SelectedFlexio2ClockSource.Is(Flexio2ClockSource.Pll3Pfd2))
                    .Default(2, when: () => SelectedFlexio2ClockSource.Is(Flexio2ClockSource.Pll5))
                    .Default(3, when: () => SelectedFlexio2ClockSource.Is(Flexio2ClockSource.Pll3Sw));

                Flexio2PredDivider = this.Config<int>("FLEXIO2_PRED_DIVIDER")
                    .Prompt("FLEXIO2 Predivider")
                    .Range(static () => RuleValue.From("1"), static () => RuleValue.From("8"))
                    .Default(2)
                    .Help("The clock source predivider value (FLEXIO2_PRED). [1-8]");

                Flexio2PodfDivider = this.Config<int>("FLEXIO2_PODF_DIVIDER")
                    .Prompt("FLEXIO2 Divider")
                    .Range(static () => RuleValue.From("1"), static () => RuleValue.From("8"))
                    .Default(8)
                    .Help("The clock source divider value (FLEXIO2_PODF). [1-8]");
            }

            if (Symbols.ArchFamilyImxrt106x.Value || Symbols.ArchFamilyImxrt117x.Value)
            {
                if (Symbols.ImxrtHaveFlexio3.Value)
                {
                    ImxrtFlexio3 = this.Config<bool>("IMXRT_FLEXIO3")
                        .Prompt("FLEXIO3")
                        .Default(false)
                        .Help("FLEXIO3 uses the FLEXIO2 clock settings.");
                    if (Symbols.ImxrtFlexio3.Value)
                    {
                        Symbols.ImxrtFlexio.Value = true;
                    }
                }
            }
        }
    }
}

internal sealed class ImxrtLpuartPeripheralsMenu : Menu
{
    public Config<bool> ImxrtLpuart1 { get; private set; } = null!;
    public Config<bool> ImxrtLpuart2 { get; private set; } = null!;
    public Config<bool> ImxrtLpuart3 { get; private set; } = null!;
    public Config<bool> ImxrtLpuart4 { get; private set; } = null!;
    public Config<bool> ImxrtLpuart5 { get; private set; } = null!;
    public Config<bool> ImxrtLpuart6 { get; private set; } = null!;
    public Config<bool> ImxrtLpuart7 { get; private set; } = null!;
    public Config<bool> ImxrtLpuart8 { get; private set; } = null!;
    public Config<bool> ImxrtLpuart9 { get; private set; } = null!;
    public Config<bool> ImxrtLpuart10 { get; private set; } = null!;
    public Config<bool> ImxrtLpuart11 { get; private set; } = null!;
    public Config<bool> ImxrtLpuart12 { get; private set; } = null!;

    internal ImxrtLpuartPeripheralsMenu() : base("LPUART Peripherals")
    {
        ImxrtLpuart1 = this.Config<bool>("IMXRT_LPUART1")
            .Prompt("LPUART1")
            .Default(false);
        if (Symbols.ImxrtLpuart1.Value)
        {
            Symbols.Lpuart1Serialdriver.Value = true;
            Symbols.ArchHaveSerialTermios.Value = true;
            Symbols.ImxrtHaveLpuart.Value = true;
        }

        ImxrtLpuart2 = this.Config<bool>("IMXRT_LPUART2")
            .Prompt("LPUART2")
            .Default(false);
        if (Symbols.ImxrtLpuart2.Value)
        {
            Symbols.Lpuart2Serialdriver.Value = true;
            Symbols.ArchHaveSerialTermios.Value = true;
            Symbols.ImxrtHaveLpuart.Value = true;
        }

        ImxrtLpuart3 = this.Config<bool>("IMXRT_LPUART3")
            .Prompt("LPUART3")
            .Default(false);
        if (Symbols.ImxrtLpuart3.Value)
        {
            Symbols.Lpuart3Serialdriver.Value = true;
            Symbols.ArchHaveSerialTermios.Value = true;
            Symbols.ImxrtHaveLpuart.Value = true;
        }

        ImxrtLpuart4 = this.Config<bool>("IMXRT_LPUART4")
            .Prompt("LPUART4")
            .Default(false);
        if (Symbols.ImxrtLpuart4.Value)
        {
            Symbols.Lpuart4Serialdriver.Value = true;
            Symbols.ArchHaveSerialTermios.Value = true;
            Symbols.ImxrtHaveLpuart.Value = true;
        }

        ImxrtLpuart5 = this.Config<bool>("IMXRT_LPUART5")
            .Prompt("LPUART5")
            .Default(false);
        if (Symbols.ImxrtLpuart5.Value)
        {
            Symbols.Lpuart5Serialdriver.Value = true;
            Symbols.ArchHaveSerialTermios.Value = true;
            Symbols.ImxrtHaveLpuart.Value = true;
        }

        ImxrtLpuart6 = this.Config<bool>("IMXRT_LPUART6")
            .Prompt("LPUART6")
            .Default(false);
        if (Symbols.ImxrtLpuart6.Value)
        {
            Symbols.Lpuart6Serialdriver.Value = true;
            Symbols.ArchHaveSerialTermios.Value = true;
            Symbols.ImxrtHaveLpuart.Value = true;
        }

        ImxrtLpuart7 = this.Config<bool>("IMXRT_LPUART7")
            .Prompt("LPUART7")
            .Default(false);
        if (Symbols.ImxrtLpuart7.Value)
        {
            Symbols.Lpuart7Serialdriver.Value = true;
            Symbols.ArchHaveSerialTermios.Value = true;
            Symbols.ImxrtHaveLpuart.Value = true;
        }

        ImxrtLpuart8 = this.Config<bool>("IMXRT_LPUART8")
            .Prompt("LPUART8")
            .Default(false);
        if (Symbols.ImxrtLpuart8.Value)
        {
            Symbols.Lpuart8Serialdriver.Value = true;
            Symbols.ArchHaveSerialTermios.Value = true;
            Symbols.ImxrtHaveLpuart.Value = true;
        }

        if (Symbols.ImxrtHaveLpuart9.Value)
        {
            ImxrtLpuart9 = this.Config<bool>("IMXRT_LPUART9")
                .Prompt("LPUART9")
                .Default(false);
            if (Symbols.ImxrtLpuart9.Value)
            {
                Symbols.Lpuart9Serialdriver.Value = true;
                Symbols.ArchHaveSerialTermios.Value = true;
                Symbols.ImxrtHaveLpuart.Value = true;
            }
        }

        if (Symbols.ImxrtHaveLpuart10.Value)
        {
            ImxrtLpuart10 = this.Config<bool>("IMXRT_LPUART10")
                .Prompt("LPUART10")
                .Default(false);
            if (Symbols.ImxrtLpuart10.Value)
            {
                Symbols.Lpuart10Serialdriver.Value = true;
                Symbols.ArchHaveSerialTermios.Value = true;
                Symbols.ImxrtHaveLpuart.Value = true;
            }
        }

        if (Symbols.ImxrtHaveLpuart11.Value)
        {
            ImxrtLpuart11 = this.Config<bool>("IMXRT_LPUART11")
                .Prompt("LPUART11")
                .Default(false);
            if (Symbols.ImxrtLpuart11.Value)
            {
                Symbols.Lpuart11Serialdriver.Value = true;
                Symbols.ArchHaveSerialTermios.Value = true;
                Symbols.ImxrtHaveLpuart.Value = true;
            }
        }

        if (Symbols.ImxrtHaveLpuart12.Value)
        {
            ImxrtLpuart12 = this.Config<bool>("IMXRT_LPUART12")
                .Prompt("LPUART12")
                .Default(false);
            if (Symbols.ImxrtLpuart12.Value)
            {
                Symbols.Lpuart12Serialdriver.Value = true;
                Symbols.ArchHaveSerialTermios.Value = true;
                Symbols.ImxrtHaveLpuart.Value = true;
            }
        }
    }
}

internal sealed class ImxrtLpuartConfigurationMenu : Menu
{
    public Config<bool> ImxrtLpuartInvert { get; private set; } = null!;
    public Config<bool> ImxrtLpuartSinglewire { get; private set; } = null!;

    internal ImxrtLpuartConfigurationMenu() : base("LPUART Configuration")
    {
        if (Symbols.ImxrtHaveLpuart.Value)
        {
            ImxrtLpuartInvert = this.Config<bool>("IMXRT_LPUART_INVERT")
                .Prompt("Signal Invert Support")
                .Default(false)
                .Help("Enable signal inversion UART support. The option enables support for the\nTIOCSINVERT ioctl in the IMXRT serial driver.");
        }

        if (Symbols.ImxrtHaveLpuart.Value)
        {
            ImxrtLpuartSinglewire = this.Config<bool>("IMXRT_LPUART_SINGLEWIRE")
                .Prompt("Single Wire Support")
                .Default(false)
                .Help("Enable single wire UART support.  The option enables support for the\nTIOCSSINGLEWIRE ioctl in the IMXRT serial driver.");
        }
    }
}

internal sealed class ImxrtFlexcanPeripheralsMenu : Menu
{
    public Config<bool> ImxrtFlexcan1 { get; private set; } = null!;
    public Config<bool> ImxrtFlexcan2 { get; private set; } = null!;
    public Config<bool> ImxrtFlexcan3 { get; private set; } = null!;
    public Config<int> ImxrtFlexcanTxmb { get; private set; } = null!;
    public Config<int> ImxrtFlexcanRxmb { get; private set; } = null!;

    internal ImxrtFlexcanPeripheralsMenu() : base("FLEXCAN Peripherals")
    {
        ImxrtFlexcan1 = this.Config<bool>("IMXRT_FLEXCAN1")
            .Prompt("FLEXCAN1")
            .Default(false);
        if (Symbols.ImxrtFlexcan1.Value)
        {
            Symbols.ImxrtFlexcan.Value = true;
            Symbols.NetCanHaveTxDeadline.Value = true;
        }

        ImxrtFlexcan2 = this.Config<bool>("IMXRT_FLEXCAN2")
            .Prompt("FLEXCAN2")
            .Default(false);
        if (Symbols.ImxrtFlexcan2.Value)
        {
            Symbols.ImxrtFlexcan.Value = true;
            Symbols.NetCanHaveTxDeadline.Value = true;
        }

        ImxrtFlexcan3 = this.Config<bool>("IMXRT_FLEXCAN3")
            .Prompt("FLEXCAN3")
            .Default(false);
        if (Symbols.ImxrtFlexcan3.Value)
        {
            Symbols.ImxrtFlexcan.Value = true;
            Symbols.NetCanHaveTxDeadline.Value = true;
            Symbols.NetCanHaveCanfd.Value = true;
        }

        if (ImxrtFlexcan1.Value || ImxrtFlexcan2.Value || ImxrtFlexcan3.Value)
        {
            ImxrtFlexcanTxmb = this.Config<int>("IMXRT_FLEXCAN_TXMB")
                .Prompt("Number of TX message buffers")
                .Default(3)
                .Help("This defines number of TX messages buffers. Please note that\nmaximum number of all message buffers is 13 (one MB has to\nbe reserved for chip errata ERR005829).");

            ImxrtFlexcanRxmb = this.Config<int>("IMXRT_FLEXCAN_RXMB")
                .Prompt("Number of RX message buffers")
                .Default(10)
                .Help("This defines number of RX messages buffers. Please note that\nmaximum number of all message buffers is 13 (one MB has to\nbe reserved for chip errata ERR005829).");
        }
    }
}

internal sealed class ImxrtFlexcan1ConfigurationMenu : Menu
{
    public Config<int> Flexcan1Bitrate { get; private set; } = null!;
    public Config<int> Flexcan1Samplep { get; private set; } = null!;
    public Config<int> Flexcan1ArbiBitrate { get; private set; } = null!;
    public Config<int> Flexcan1ArbiSamplep { get; private set; } = null!;
    public Config<int> Flexcan1DataBitrate { get; private set; } = null!;
    public Config<int> Flexcan1DataSamplep { get; private set; } = null!;

    internal ImxrtFlexcan1ConfigurationMenu() : base("FLEXCAN1 Configuration")
    {
        if (!(Symbols.NetCanCanfd.Value && Symbols.ImxrtFlexcan1Fd.Value))
        {
            Flexcan1Bitrate = this.Config<int>("FLEXCAN1_BITRATE")
                .Prompt("CAN bitrate")
                .Default(1000000);
        }

        if (!(Symbols.NetCanCanfd.Value && Symbols.ImxrtFlexcan1Fd.Value))
        {
            Flexcan1Samplep = this.Config<int>("FLEXCAN1_SAMPLEP")
                .Prompt("CAN sample point")
                .Default(80);
        }

        if (Symbols.NetCanCanfd.Value && Symbols.ImxrtFlexcan1Fd.Value)
        {
            Flexcan1ArbiBitrate = this.Config<int>("FLEXCAN1_ARBI_BITRATE")
                .Prompt("CAN FD Arbitration phase bitrate")
                .Default(1000000);
        }

        if (Symbols.NetCanCanfd.Value && Symbols.ImxrtFlexcan1Fd.Value)
        {
            Flexcan1ArbiSamplep = this.Config<int>("FLEXCAN1_ARBI_SAMPLEP")
                .Prompt("CAN FD Arbitration phase sample point")
                .Default(80);
        }

        if (Symbols.NetCanCanfd.Value && Symbols.ImxrtFlexcan1Fd.Value)
        {
            Flexcan1DataBitrate = this.Config<int>("FLEXCAN1_DATA_BITRATE")
                .Prompt("CAN FD Data phase bitrate")
                .Default(4000000);
        }

        if (Symbols.NetCanCanfd.Value && Symbols.ImxrtFlexcan1Fd.Value)
        {
            Flexcan1DataSamplep = this.Config<int>("FLEXCAN1_DATA_SAMPLEP")
                .Prompt("CAN FD Data phase sample point")
                .Default(90);
        }
    }
}

internal sealed class ImxrtFlexcan2ConfigurationMenu : Menu
{
    public Config<int> Flexcan2Bitrate { get; private set; } = null!;
    public Config<int> Flexcan2Samplep { get; private set; } = null!;
    public Config<int> Flexcan2ArbiBitrate { get; private set; } = null!;
    public Config<int> Flexcan2ArbiSamplep { get; private set; } = null!;
    public Config<int> Flexcan2DataBitrate { get; private set; } = null!;
    public Config<int> Flexcan2DataSamplep { get; private set; } = null!;

    internal ImxrtFlexcan2ConfigurationMenu() : base("FLEXCAN2 Configuration")
    {
        if (!(Symbols.NetCanCanfd.Value && Symbols.ImxrtFlexcan2Fd.Value))
        {
            Flexcan2Bitrate = this.Config<int>("FLEXCAN2_BITRATE")
                .Prompt("CAN bitrate")
                .Default(1000000);
        }

        if (!(Symbols.NetCanCanfd.Value && Symbols.ImxrtFlexcan2Fd.Value))
        {
            Flexcan2Samplep = this.Config<int>("FLEXCAN2_SAMPLEP")
                .Prompt("CAN sample point")
                .Default(80);
        }

        if (Symbols.NetCanCanfd.Value && Symbols.ImxrtFlexcan2Fd.Value)
        {
            Flexcan2ArbiBitrate = this.Config<int>("FLEXCAN2_ARBI_BITRATE")
                .Prompt("CAN FD Arbitration phase bitrate")
                .Default(1000000);
        }

        if (Symbols.NetCanCanfd.Value && Symbols.ImxrtFlexcan2Fd.Value)
        {
            Flexcan2ArbiSamplep = this.Config<int>("FLEXCAN2_ARBI_SAMPLEP")
                .Prompt("CAN FD Arbitration phase sample point")
                .Default(80);
        }

        if (Symbols.NetCanCanfd.Value && Symbols.ImxrtFlexcan2Fd.Value)
        {
            Flexcan2DataBitrate = this.Config<int>("FLEXCAN2_DATA_BITRATE")
                .Prompt("CAN FD Data phase bitrate")
                .Default(4000000);
        }

        if (Symbols.NetCanCanfd.Value && Symbols.ImxrtFlexcan2Fd.Value)
        {
            Flexcan2DataSamplep = this.Config<int>("FLEXCAN2_DATA_SAMPLEP")
                .Prompt("CAN FD Data phase sample point")
                .Default(90);
        }
    }
}

internal sealed class ImxrtFlexcan3ConfigurationMenu : Menu
{
    public Config<int> Flexcan3Bitrate { get; private set; } = null!;
    public Config<int> Flexcan3Samplep { get; private set; } = null!;
    public Config<int> Flexcan3ArbiBitrate { get; private set; } = null!;
    public Config<int> Flexcan3ArbiSamplep { get; private set; } = null!;
    public Config<int> Flexcan3DataBitrate { get; private set; } = null!;
    public Config<int> Flexcan3DataSamplep { get; private set; } = null!;

    internal ImxrtFlexcan3ConfigurationMenu() : base("FLEXCAN3 Configuration")
    {
        if (!Symbols.NetCanCanfd.Value)
        {
            Flexcan3Bitrate = this.Config<int>("FLEXCAN3_BITRATE")
                .Prompt("CAN bitrate")
                .Default(1000000);
        }

        if (!Symbols.NetCanCanfd.Value)
        {
            Flexcan3Samplep = this.Config<int>("FLEXCAN3_SAMPLEP")
                .Prompt("CAN sample point")
                .Default(80);
        }

        if (Symbols.NetCanCanfd.Value)
        {
            Flexcan3ArbiBitrate = this.Config<int>("FLEXCAN3_ARBI_BITRATE")
                .Prompt("CAN FD Arbitration phase bitrate")
                .Default(1000000);
        }

        if (Symbols.NetCanCanfd.Value)
        {
            Flexcan3ArbiSamplep = this.Config<int>("FLEXCAN3_ARBI_SAMPLEP")
                .Prompt("CAN FD Arbitration phase sample point")
                .Default(80);
        }

        if (Symbols.NetCanCanfd.Value)
        {
            Flexcan3DataBitrate = this.Config<int>("FLEXCAN3_DATA_BITRATE")
                .Prompt("CAN FD Data phase bitrate")
                .Default(4000000);
        }

        if (Symbols.NetCanCanfd.Value)
        {
            Flexcan3DataSamplep = this.Config<int>("FLEXCAN3_DATA_SAMPLEP")
                .Prompt("CAN FD Data phase sample point")
                .Default(90);
        }
    }
}

internal sealed class ImxrtFlexpwmPeripheralsMenu : Menu
{
    public Config<bool> ImxrtFlexpwm1 { get; private set; } = null!;
    public Config<bool> ImxrtFlexpwm2 { get; private set; } = null!;
    public Config<bool> ImxrtFlexpwm3 { get; private set; } = null!;
    public Config<bool> ImxrtFlexpwm4 { get; private set; } = null!;

    internal ImxrtFlexpwmPeripheralsMenu() : base("FLEXPWM Peripherals")
    {
        ImxrtFlexpwm1 = this.Config<bool>("IMXRT_FLEXPWM1")
            .Prompt("FLEXPWM1")
            .Default(false);
        if (Symbols.ImxrtFlexpwm1.Value)
        {
            Symbols.ImxrtFlexpwm.Value = true;
        }

        ImxrtFlexpwm2 = this.Config<bool>("IMXRT_FLEXPWM2")
            .Prompt("FLEXPWM2")
            .Default(false);
        if (Symbols.ImxrtFlexpwm2.Value)
        {
            Symbols.ImxrtFlexpwm.Value = true;
        }

        if (Symbols.ArchFamilyImxrt105x.Value || Symbols.ArchFamilyImxrt106x.Value || Symbols.ArchFamilyImxrt117x.Value)
        {
            ImxrtFlexpwm3 = this.Config<bool>("IMXRT_FLEXPWM3")
                .Prompt("FLEXPWM3")
                .Default(false);
            if (Symbols.ImxrtFlexpwm3.Value)
            {
                Symbols.ImxrtFlexpwm.Value = true;
            }

            ImxrtFlexpwm4 = this.Config<bool>("IMXRT_FLEXPWM4")
                .Prompt("FLEXPWM4")
                .Default(false);
            if (Symbols.ImxrtFlexpwm4.Value)
            {
                Symbols.ImxrtFlexpwm.Value = true;
            }
        }
    }
}

internal sealed class ImxrtFlexpwm1ConfigurationMenu : Menu
{
    public enum TriggerValueSource { Per, Duty }
    public enum TriggerValueSource2 { Per, Duty }
    public enum TriggerValueSource3 { Per, Duty }
    public enum TriggerValueSource4 { Per, Duty }
    public Config<bool> ImxrtFlexpwm1Mod1 { get; private set; } = null!;
    public Config<bool> ImxrtFlexpwm1Mod1UseOutB { get; private set; } = null!;
    public Config<bool> ImxrtFlexpwm1Mod1Comp { get; private set; } = null!;
    public Config<bool> ImxrtFlexpwm1Mod1Trig { get; private set; } = null!;
    public Choice<TriggerValueSource> SelectedTriggerValueSource { get; private set; } = null!;
    public Config<int> ImxrtFlexpwm1Mod1SyncSrc { get; private set; } = null!;
    public Config<bool> ImxrtFlexpwm1Mod2 { get; private set; } = null!;
    public Config<bool> ImxrtFlexpwm1Mod2UseOutB { get; private set; } = null!;
    public Config<bool> ImxrtFlexpwm1Mod2Comp { get; private set; } = null!;
    public Config<bool> ImxrtFlexpwm1Mod2Trig { get; private set; } = null!;
    public Choice<TriggerValueSource2> SelectedTriggerValueSource2 { get; private set; } = null!;
    public Config<int> ImxrtFlexpwm1Mod2SyncSrc { get; private set; } = null!;
    public Config<bool> ImxrtFlexpwm1Mod3 { get; private set; } = null!;
    public Config<bool> ImxrtFlexpwm1Mod3UseOutB { get; private set; } = null!;
    public Config<bool> ImxrtFlexpwm1Mod3Comp { get; private set; } = null!;
    public Config<bool> ImxrtFlexpwm1Mod3Trig { get; private set; } = null!;
    public Choice<TriggerValueSource3> SelectedTriggerValueSource3 { get; private set; } = null!;
    public Config<int> ImxrtFlexpwm1Mod3SyncSrc { get; private set; } = null!;
    public Config<bool> ImxrtFlexpwm1Mod4 { get; private set; } = null!;
    public Config<bool> ImxrtFlexpwm1Mod4UseOutB { get; private set; } = null!;
    public Config<bool> ImxrtFlexpwm1Mod4Comp { get; private set; } = null!;
    public Config<bool> ImxrtFlexpwm1Mod4Trig { get; private set; } = null!;
    public Choice<TriggerValueSource4> SelectedTriggerValueSource4 { get; private set; } = null!;
    public Config<int> ImxrtFlexpwm1Mod4SyncSrc { get; private set; } = null!;

    internal ImxrtFlexpwm1ConfigurationMenu() : base("FLEXPWM1 Configuration")
    {
        ImxrtFlexpwm1Mod1 = this.Config<bool>("IMXRT_FLEXPWM1_MOD1")
            .Prompt("FLEXPWM1 Module 1")
            .Default(false);

        if (ImxrtFlexpwm1Mod1.Value)
        {
            ImxrtFlexpwm1Mod1UseOutB = this.Config<bool>("IMXRT_FLEXPWM1_MOD1_USE_OUT_B")
                .Prompt("Use output B")
                .Default(false);

            if (ImxrtFlexpwm1Mod1UseOutB.Value)
            {
                ImxrtFlexpwm1Mod1Comp = this.Config<bool>("IMXRT_FLEXPWM1_MOD1_COMP")
                    .Prompt("Use complementary output")
                    .Default(false);
            }

            ImxrtFlexpwm1Mod1Trig = this.Config<bool>("IMXRT_FLEXPWM1_MOD1_TRIG")
                .Prompt("Enable trigger generation")
                .Default(false)
                .Help("Use PWM submodule to trigger FLEXPWM1_PWM1_OUT_TRIG01 output\nfrom submodule 1. This can be used to generate an\ninterrupt that can trigger ADC conversion or synchronize\nother PWMs for example.");

            if (ImxrtFlexpwm1Mod1Trig.Value)
            {
                SelectedTriggerValueSource = this.Choice<TriggerValueSource>(choice =>
                {
                    choice.Prompt("Trigger value source");
                    choice.Default(TriggerValueSource.Per);
                    choice.Help("PWM can use either duty cycle value or period value register\nto generate the trigger. The trigger is generated when the timer\nreaches the corresponding value.");

                    choice.Option(TriggerValueSource.Per, "IMXRT_FLEXPWM1_MOD1_TRIG_PER", "Period value");

                    choice.Option(TriggerValueSource.Duty, "IMXRT_FLEXPWM1_MOD1_TRIG_DUTY", "Duty cycle value");
                });
            }

            ImxrtFlexpwm1Mod1SyncSrc = this.Config<int>("IMXRT_FLEXPWM1_MOD1_SYNC_SRC")
                .Prompt("Synchronization source signal")
                .Default(-1)
                .Range(static () => RuleValue.From("-1"), static () => RuleValue.From("130"))
                .Help("PWM module can be synchronized by an external signal. This\nconfig option selects the signal's source. The number in\nIMXRT_FLEXPWM1_MOD1_SYNC_SRC corresponds with the XBAR\nnumber (please refer to the documentation for XBAR numbers).\n\n-1 (default value) means the module is not to be synchronized.");
        }

        ImxrtFlexpwm1Mod2 = this.Config<bool>("IMXRT_FLEXPWM1_MOD2")
            .Prompt("FLEXPWM1 Module 2")
            .Default(false);

        if (ImxrtFlexpwm1Mod2.Value)
        {
            ImxrtFlexpwm1Mod2UseOutB = this.Config<bool>("IMXRT_FLEXPWM1_MOD2_USE_OUT_B")
                .Prompt("Use output B")
                .Default(false);

            if (ImxrtFlexpwm1Mod2UseOutB.Value)
            {
                ImxrtFlexpwm1Mod2Comp = this.Config<bool>("IMXRT_FLEXPWM1_MOD2_COMP")
                    .Prompt("Use complementary output")
                    .Default(false);
            }

            ImxrtFlexpwm1Mod2Trig = this.Config<bool>("IMXRT_FLEXPWM1_MOD2_TRIG")
                .Prompt("Enable trigger generation")
                .Default(false)
                .Help("Use PWM submodule to trigger FLEXPWM1_PWM2_OUT_TRIG01 output\nfrom submodule 1. This can be used to generate an\ninterrupt that can trigger ADC conversion or synchronize\nother PWMs for example.");

            if (ImxrtFlexpwm1Mod1Trig.Value)
            {
                SelectedTriggerValueSource2 = this.Choice<TriggerValueSource2>(choice =>
                {
                    choice.Prompt("Trigger value source");
                    choice.Default(TriggerValueSource2.Per);
                    choice.Help("PWM can use either duty cycle value or period value register\nto generate the trigger. The trigger is generated when the timer\nreaches the corresponding value.");

                    choice.Option(TriggerValueSource2.Per, "IMXRT_FLEXPWM1_MOD2_TRIG_PER", "Period value");

                    choice.Option(TriggerValueSource2.Duty, "IMXRT_FLEXPWM1_MOD2_TRIG_DUTY", "Duty cycle value");
                });
            }

            ImxrtFlexpwm1Mod2SyncSrc = this.Config<int>("IMXRT_FLEXPWM1_MOD2_SYNC_SRC")
                .Prompt("Synchronization source signal")
                .Default(-1)
                .Range(static () => RuleValue.From("-1"), static () => RuleValue.From("130"))
                .Help("PWM module can be synchronized by an external signal. This\nconfig option selects the signal's source. The number in\nIMXRT_FLEXPWM1_MOD2_SYNC_SRC corresponds with the XBAR\nnumber (please refer to the documentation for XBAR numbers).\n\n-1 (default value) means the module is not to be synchronized.");
        }

        ImxrtFlexpwm1Mod3 = this.Config<bool>("IMXRT_FLEXPWM1_MOD3")
            .Prompt("FLEXPWM1 Module 3")
            .Default(false);

        if (ImxrtFlexpwm1Mod3.Value)
        {
            ImxrtFlexpwm1Mod3UseOutB = this.Config<bool>("IMXRT_FLEXPWM1_MOD3_USE_OUT_B")
                .Prompt("Use output B")
                .Default(false);

            if (ImxrtFlexpwm1Mod3UseOutB.Value)
            {
                ImxrtFlexpwm1Mod3Comp = this.Config<bool>("IMXRT_FLEXPWM1_MOD3_COMP")
                    .Prompt("Use complementary output")
                    .Default(false);
            }

            ImxrtFlexpwm1Mod3Trig = this.Config<bool>("IMXRT_FLEXPWM1_MOD3_TRIG")
                .Prompt("Enable trigger generation")
                .Default(false)
                .Help("Use PWM submodule to trigger FLEXPWM1_PWM3_OUT_TRIG01 output\nfrom submodule 1. This can be used to generate an\ninterrupt that can trigger ADC conversion or synchronize\nother PWMs for example.");

            if (ImxrtFlexpwm1Mod3Trig.Value)
            {
                SelectedTriggerValueSource3 = this.Choice<TriggerValueSource3>(choice =>
                {
                    choice.Prompt("Trigger value source");
                    choice.Default(TriggerValueSource3.Per);
                    choice.Help("PWM can use either duty cycle value or period value register\nto generate the trigger. The trigger is generated when the timer\nreaches the corresponding value.");

                    choice.Option(TriggerValueSource3.Per, "IMXRT_FLEXPWM1_MOD3_TRIG_PER", "Period value");

                    choice.Option(TriggerValueSource3.Duty, "IMXRT_FLEXPWM1_MOD3_TRIG_DUTY", "Duty cycle value");
                });
            }

            ImxrtFlexpwm1Mod3SyncSrc = this.Config<int>("IMXRT_FLEXPWM1_MOD3_SYNC_SRC")
                .Prompt("Synchronization source signal")
                .Default(-1)
                .Range(static () => RuleValue.From("-1"), static () => RuleValue.From("130"))
                .Help("PWM module can be synchronized by an external signal. This\nconfig option selects the signal's source. The number in\nIMXRT_FLEXPWM1_MOD3_SYNC_SRC corresponds with the XBAR\nnumber (please refer to the documentation for XBAR numbers).\n\n-1 (default value) means the module is not to be synchronized.");
        }

        ImxrtFlexpwm1Mod4 = this.Config<bool>("IMXRT_FLEXPWM1_MOD4")
            .Prompt("FLEXPWM1 Module 4")
            .Default(false);

        if (ImxrtFlexpwm1Mod4.Value)
        {
            ImxrtFlexpwm1Mod4UseOutB = this.Config<bool>("IMXRT_FLEXPWM1_MOD4_USE_OUT_B")
                .Prompt("Use output B")
                .Default(false);

            if (ImxrtFlexpwm1Mod4UseOutB.Value)
            {
                ImxrtFlexpwm1Mod4Comp = this.Config<bool>("IMXRT_FLEXPWM1_MOD4_COMP")
                    .Prompt("Use complementary output")
                    .Default(false);
            }

            ImxrtFlexpwm1Mod4Trig = this.Config<bool>("IMXRT_FLEXPWM1_MOD4_TRIG")
                .Prompt("Enable trigger generation")
                .Default(false)
                .Help("Use PWM submodule to trigger FLEXPWM1_PWM4_OUT_TRIG01 output\nfrom submodule 1. This can be used to generate an\ninterrupt that can trigger ADC conversion or synchronize\nother PWMs for example.");

            if (ImxrtFlexpwm1Mod4Trig.Value)
            {
                SelectedTriggerValueSource4 = this.Choice<TriggerValueSource4>(choice =>
                {
                    choice.Prompt("Trigger value source");
                    choice.Default(TriggerValueSource4.Per);
                    choice.Help("PWM can use either duty cycle value or period value register\nto generate the trigger. The trigger is generated when the timer\nreaches the corresponding value.");

                    choice.Option(TriggerValueSource4.Per, "IMXRT_FLEXPWM1_MOD4_TRIG_PER", "Period value");

                    choice.Option(TriggerValueSource4.Duty, "IMXRT_FLEXPWM1_MOD4_TRIG_DUTY", "Duty cycle value");
                });
            }

            ImxrtFlexpwm1Mod4SyncSrc = this.Config<int>("IMXRT_FLEXPWM1_MOD4_SYNC_SRC")
                .Prompt("Synchronization source signal")
                .Default(-1)
                .Range(static () => RuleValue.From("-1"), static () => RuleValue.From("130"))
                .Help("PWM module can be synchronized by an external signal. This\nconfig option selects the signal's source. The number in\nIMXRT_FLEXPWM1_MOD4_SYNC_SRC corresponds with the XBAR\nnumber (please refer to the documentation for XBAR numbers).\n\n-1 (default value) means the module is not to be synchronized.");
        }
    }
}

internal sealed class ImxrtFlexpwm2ConfigurationMenu : Menu
{
    public enum TriggerValueSource { Per, Duty }
    public enum TriggerValueSource2 { Per, Duty }
    public enum TriggerValueSource3 { Per, Duty }
    public enum TriggerValueSource4 { Per, Duty }
    public Config<bool> ImxrtFlexpwm2Mod1 { get; private set; } = null!;
    public Config<bool> ImxrtFlexpwm2Mod1UseOutB { get; private set; } = null!;
    public Config<bool> ImxrtFlexpwm2Mod1Comp { get; private set; } = null!;
    public Config<bool> ImxrtFlexpwm2Mod1Trig { get; private set; } = null!;
    public Choice<TriggerValueSource> SelectedTriggerValueSource { get; private set; } = null!;
    public Config<int> ImxrtFlexpwm2Mod1SyncSrc { get; private set; } = null!;
    public Config<bool> ImxrtFlexpwm2Mod2 { get; private set; } = null!;
    public Config<bool> ImxrtFlexpwm2Mod2UseOutB { get; private set; } = null!;
    public Config<bool> ImxrtFlexpwm2Mod2Comp { get; private set; } = null!;
    public Config<bool> ImxrtFlexpwm2Mod2Trig { get; private set; } = null!;
    public Choice<TriggerValueSource2> SelectedTriggerValueSource2 { get; private set; } = null!;
    public Config<int> ImxrtFlexpwm2Mod2SyncSrc { get; private set; } = null!;
    public Config<bool> ImxrtFlexpwm2Mod3 { get; private set; } = null!;
    public Config<bool> ImxrtFlexpwm2Mod3UseOutB { get; private set; } = null!;
    public Config<bool> ImxrtFlexpwm2Mod3Comp { get; private set; } = null!;
    public Config<bool> ImxrtFlexpwm2Mod3Trig { get; private set; } = null!;
    public Choice<TriggerValueSource3> SelectedTriggerValueSource3 { get; private set; } = null!;
    public Config<int> ImxrtFlexpwm2Mod3SyncSrc { get; private set; } = null!;
    public Config<bool> ImxrtFlexpwm2Mod4 { get; private set; } = null!;
    public Config<bool> ImxrtFlexpwm2Mod4UseOutB { get; private set; } = null!;
    public Config<bool> ImxrtFlexpwm2Mod4Comp { get; private set; } = null!;
    public Config<bool> ImxrtFlexpwm2Mod4Trig { get; private set; } = null!;
    public Choice<TriggerValueSource4> SelectedTriggerValueSource4 { get; private set; } = null!;
    public Config<int> ImxrtFlexpwm2Mod4SyncSrc { get; private set; } = null!;

    internal ImxrtFlexpwm2ConfigurationMenu() : base("FLEXPWM2 Configuration")
    {
        ImxrtFlexpwm2Mod1 = this.Config<bool>("IMXRT_FLEXPWM2_MOD1")
            .Prompt("FLEXPWM2 Module 1")
            .Default(false);

        if (ImxrtFlexpwm2Mod1.Value)
        {
            ImxrtFlexpwm2Mod1UseOutB = this.Config<bool>("IMXRT_FLEXPWM2_MOD1_USE_OUT_B")
                .Prompt("Use output B")
                .Default(false);

            if (ImxrtFlexpwm2Mod1UseOutB.Value)
            {
                ImxrtFlexpwm2Mod1Comp = this.Config<bool>("IMXRT_FLEXPWM2_MOD1_COMP")
                    .Prompt("Use complementary output")
                    .Default(false);
            }

            ImxrtFlexpwm2Mod1Trig = this.Config<bool>("IMXRT_FLEXPWM2_MOD1_TRIG")
                .Prompt("Enable trigger generation")
                .Default(false)
                .Help("Use PWM submodule to trigger FLEXPWM2_PWM1_OUT_TRIG01 output\nfrom submodule 1. This can be used to generate an\ninterrupt that can trigger ADC conversion or synchronize\nother PWMs for example.");

            if (ImxrtFlexpwm2Mod1Trig.Value)
            {
                SelectedTriggerValueSource = this.Choice<TriggerValueSource>(choice =>
                {
                    choice.Prompt("Trigger value source");
                    choice.Default(TriggerValueSource.Per);
                    choice.Help("PWM can use either duty cycle value or period value register\nto generate the trigger. The trigger is generated when the timer\nreaches the corresponding value.");

                    choice.Option(TriggerValueSource.Per, "IMXRT_FLEXPWM2_MOD1_TRIG_PER", "Period value");

                    choice.Option(TriggerValueSource.Duty, "IMXRT_FLEXPWM2_MOD1_TRIG_DUTY", "Duty cycle value");
                });
            }

            ImxrtFlexpwm2Mod1SyncSrc = this.Config<int>("IMXRT_FLEXPWM2_MOD1_SYNC_SRC")
                .Prompt("Synchronization source signal")
                .Default(-1)
                .Range(static () => RuleValue.From("-1"), static () => RuleValue.From("130"))
                .Help("PWM module can be synchronized by an external signal. This\nconfig option selects the signal's source. The number in\nIMXRT_FLEXPWM2_MOD1_SYNC_SRC corresponds with the XBAR\nnumber (please refer to the documentation for XBAR numbers).\n\n-1 (default value) means the module is not to be synchronized.");
        }

        ImxrtFlexpwm2Mod2 = this.Config<bool>("IMXRT_FLEXPWM2_MOD2")
            .Prompt("FLEXPWM2 Module 2")
            .Default(false);

        if (ImxrtFlexpwm2Mod2.Value)
        {
            ImxrtFlexpwm2Mod2UseOutB = this.Config<bool>("IMXRT_FLEXPWM2_MOD2_USE_OUT_B")
                .Prompt("Use output B")
                .Default(false);

            if (ImxrtFlexpwm2Mod2UseOutB.Value)
            {
                ImxrtFlexpwm2Mod2Comp = this.Config<bool>("IMXRT_FLEXPWM2_MOD2_COMP")
                    .Prompt("Use complementary output")
                    .Default(false);
            }

            ImxrtFlexpwm2Mod2Trig = this.Config<bool>("IMXRT_FLEXPWM2_MOD2_TRIG")
                .Prompt("Enable trigger generation")
                .Default(false)
                .Help("Use PWM submodule to trigger FLEXPWM2_PWM2_OUT_TRIG01 output\nfrom submodule 1. This can be used to generate an\ninterrupt that can trigger ADC conversion or synchronize\nother PWMs for example.");

            if (ImxrtFlexpwm2Mod2Trig.Value)
            {
                SelectedTriggerValueSource2 = this.Choice<TriggerValueSource2>(choice =>
                {
                    choice.Prompt("Trigger value source");
                    choice.Default(TriggerValueSource2.Per);
                    choice.Help("PWM can use either duty cycle value or period value register\nto generate the trigger. The trigger is generated when the timer\nreaches the corresponding value.");

                    choice.Option(TriggerValueSource2.Per, "IMXRT_FLEXPWM2_MOD2_TRIG_PER", "Period value");

                    choice.Option(TriggerValueSource2.Duty, "IMXRT_FLEXPWM2_MOD2_TRIG_DUTY", "Duty cycle value");
                });
            }

            ImxrtFlexpwm2Mod2SyncSrc = this.Config<int>("IMXRT_FLEXPWM2_MOD2_SYNC_SRC")
                .Prompt("Synchronization source signal")
                .Default(-1)
                .Range(static () => RuleValue.From("-1"), static () => RuleValue.From("130"))
                .Help("PWM module can be synchronized by an external signal. This\nconfig option selects the signal's source. The number in\nIMXRT_FLEXPWM2_MOD2_SYNC_SRC corresponds with the XBAR\nnumber (please refer to the documentation for XBAR numbers).\n\n-1 (default value) means the module is not to be synchronized.");
        }

        ImxrtFlexpwm2Mod3 = this.Config<bool>("IMXRT_FLEXPWM2_MOD3")
            .Prompt("FLEXPWM2 Module 3")
            .Default(false);

        if (ImxrtFlexpwm2Mod3.Value)
        {
            ImxrtFlexpwm2Mod3UseOutB = this.Config<bool>("IMXRT_FLEXPWM2_MOD3_USE_OUT_B")
                .Prompt("Use output B")
                .Default(false);

            if (ImxrtFlexpwm2Mod3UseOutB.Value)
            {
                ImxrtFlexpwm2Mod3Comp = this.Config<bool>("IMXRT_FLEXPWM2_MOD3_COMP")
                    .Prompt("Use complementary output")
                    .Default(false);
            }

            ImxrtFlexpwm2Mod3Trig = this.Config<bool>("IMXRT_FLEXPWM2_MOD3_TRIG")
                .Prompt("Enable trigger generation")
                .Default(false)
                .Help("Use PWM submodule to trigger FLEXPWM2_PWM3_OUT_TRIG01 output\nfrom submodule 1. This can be used to generate an\ninterrupt that can trigger ADC conversion or synchronize\nother PWMs for example.");

            if (ImxrtFlexpwm2Mod3Trig.Value)
            {
                SelectedTriggerValueSource3 = this.Choice<TriggerValueSource3>(choice =>
                {
                    choice.Prompt("Trigger value source");
                    choice.Default(TriggerValueSource3.Per);
                    choice.Help("PWM can use either duty cycle value or period value register\nto generate the trigger. The trigger is generated when the timer\nreaches the corresponding value.");

                    choice.Option(TriggerValueSource3.Per, "IMXRT_FLEXPWM2_MOD3_TRIG_PER", "Period value");

                    choice.Option(TriggerValueSource3.Duty, "IMXRT_FLEXPWM2_MOD3_TRIG_DUTY", "Duty cycle value");
                });
            }

            ImxrtFlexpwm2Mod3SyncSrc = this.Config<int>("IMXRT_FLEXPWM2_MOD3_SYNC_SRC")
                .Prompt("Synchronization source signal")
                .Default(-1)
                .Range(static () => RuleValue.From("-1"), static () => RuleValue.From("130"))
                .Help("PWM module can be synchronized by an external signal. This\nconfig option selects the signal's source. The number in\nIMXRT_FLEXPWM2_MOD3_SYNC_SRC corresponds with the XBAR\nnumber (please refer to the documentation for XBAR numbers).\n\n-1 (default value) means the module is not to be synchronized.");
        }

        ImxrtFlexpwm2Mod4 = this.Config<bool>("IMXRT_FLEXPWM2_MOD4")
            .Prompt("FLEXPWM2 Module 4")
            .Default(false);

        if (ImxrtFlexpwm2Mod4.Value)
        {
            ImxrtFlexpwm2Mod4UseOutB = this.Config<bool>("IMXRT_FLEXPWM2_MOD4_USE_OUT_B")
                .Prompt("Use output B")
                .Default(false);

            if (ImxrtFlexpwm2Mod4UseOutB.Value)
            {
                ImxrtFlexpwm2Mod4Comp = this.Config<bool>("IMXRT_FLEXPWM2_MOD4_COMP")
                    .Prompt("Use complementary output")
                    .Default(false);
            }

            ImxrtFlexpwm2Mod4Trig = this.Config<bool>("IMXRT_FLEXPWM2_MOD4_TRIG")
                .Prompt("Enable trigger generation")
                .Default(false)
                .Help("Use PWM submodule to trigger FLEXPWM2_PWM4_OUT_TRIG01 output\nfrom submodule 1. This can be used to generate an\ninterrupt that can trigger ADC conversion or synchronize\nother PWMs for example.");

            if (ImxrtFlexpwm2Mod1Trig.Value)
            {
                SelectedTriggerValueSource4 = this.Choice<TriggerValueSource4>(choice =>
                {
                    choice.Prompt("Trigger value source");
                    choice.Default(TriggerValueSource4.Per);
                    choice.Help("PWM can use either duty cycle value or period value register\nto generate the trigger. The trigger is generated when the timer\nreaches the corresponding value.");

                    choice.Option(TriggerValueSource4.Per, "IMXRT_FLEXPWM2_MOD4_TRIG_PER", "Period value");

                    choice.Option(TriggerValueSource4.Duty, "IMXRT_FLEXPWM2_MOD4_TRIG_DUTY", "Duty cycle value");
                });
            }

            ImxrtFlexpwm2Mod4SyncSrc = this.Config<int>("IMXRT_FLEXPWM2_MOD4_SYNC_SRC")
                .Prompt("Synchronization source signal")
                .Default(-1)
                .Range(static () => RuleValue.From("-1"), static () => RuleValue.From("130"))
                .Help("PWM module can be synchronized by an external signal. This\nconfig option selects the signal's source. The number in\nIMXRT_FLEXPWM2_MOD4_SYNC_SRC corresponds with the XBAR\nnumber (please refer to the documentation for XBAR numbers).\n\n-1 (default value) means the module is not to be synchronized.");
        }
    }
}

internal sealed class ImxrtFlexpwm3ConfigurationMenu : Menu
{
    public enum TriggerValueSource { Per, Duty }
    public enum TriggerValueSource2 { Per, Duty }
    public enum TriggerValueSource3 { Per, Duty }
    public enum TriggerValueSource4 { Per, Duty }
    public Config<bool> ImxrtFlexpwm3Mod1 { get; private set; } = null!;
    public Config<bool> ImxrtFlexpwm3Mod1UseOutB { get; private set; } = null!;
    public Config<bool> ImxrtFlexpwm3Mod1Comp { get; private set; } = null!;
    public Config<bool> ImxrtFlexpwm3Mod1Trig { get; private set; } = null!;
    public Choice<TriggerValueSource> SelectedTriggerValueSource { get; private set; } = null!;
    public Config<int> ImxrtFlexpwm3Mod1SyncSrc { get; private set; } = null!;
    public Config<bool> ImxrtFlexpwm3Mod2 { get; private set; } = null!;
    public Config<bool> ImxrtFlexpwm3Mod2UseOutB { get; private set; } = null!;
    public Config<bool> ImxrtFlexpwm3Mod2Comp { get; private set; } = null!;
    public Config<bool> ImxrtFlexpwm3Mod2Trig { get; private set; } = null!;
    public Choice<TriggerValueSource2> SelectedTriggerValueSource2 { get; private set; } = null!;
    public Config<int> ImxrtFlexpwm3Mod2SyncSrc { get; private set; } = null!;
    public Config<bool> ImxrtFlexpwm3Mod3 { get; private set; } = null!;
    public Config<bool> ImxrtFlexpwm3Mod3UseOutB { get; private set; } = null!;
    public Config<bool> ImxrtFlexpwm3Mod3Comp { get; private set; } = null!;
    public Config<bool> ImxrtFlexpwm3Mod3Trig { get; private set; } = null!;
    public Choice<TriggerValueSource3> SelectedTriggerValueSource3 { get; private set; } = null!;
    public Config<int> ImxrtFlexpwm3Mod3SyncSrc { get; private set; } = null!;
    public Config<bool> ImxrtFlexpwm3Mod4 { get; private set; } = null!;
    public Config<bool> ImxrtFlexpwm3Mod4UseOutB { get; private set; } = null!;
    public Config<bool> ImxrtFlexpwm3Mod4Comp { get; private set; } = null!;
    public Config<bool> ImxrtFlexpwm3Mod4Trig { get; private set; } = null!;
    public Choice<TriggerValueSource4> SelectedTriggerValueSource4 { get; private set; } = null!;
    public Config<int> ImxrtFlexpwm3Mod4SyncSrc { get; private set; } = null!;

    internal ImxrtFlexpwm3ConfigurationMenu() : base("FLEXPWM3 Configuration")
    {
        ImxrtFlexpwm3Mod1 = this.Config<bool>("IMXRT_FLEXPWM3_MOD1")
            .Prompt("FLEXPWM3 Module 1")
            .Default(false);

        if (ImxrtFlexpwm3Mod1.Value)
        {
            ImxrtFlexpwm3Mod1UseOutB = this.Config<bool>("IMXRT_FLEXPWM3_MOD1_USE_OUT_B")
                .Prompt("Use output B")
                .Default(false);

            if (ImxrtFlexpwm3Mod1UseOutB.Value)
            {
                ImxrtFlexpwm3Mod1Comp = this.Config<bool>("IMXRT_FLEXPWM3_MOD1_COMP")
                    .Prompt("Use complementary output")
                    .Default(false);
            }

            ImxrtFlexpwm3Mod1Trig = this.Config<bool>("IMXRT_FLEXPWM3_MOD1_TRIG")
                .Prompt("Enable trigger generation")
                .Default(false)
                .Help("Use PWM submodule to trigger FLEXPWM3_PWM1_OUT_TRIG01 output\nfrom submodule 1. This can be used to generate an\ninterrupt that can trigger ADC conversion or synchronize\nother PWMs for example.");

            if (ImxrtFlexpwm3Mod1Trig.Value)
            {
                SelectedTriggerValueSource = this.Choice<TriggerValueSource>(choice =>
                {
                    choice.Prompt("Trigger value source");
                    choice.Default(TriggerValueSource.Per);
                    choice.Help("PWM can use either duty cycle value or period value register\nto generate the trigger. The trigger is generated when the timer\nreaches the corresponding value.");

                    choice.Option(TriggerValueSource.Per, "IMXRT_FLEXPWM3_MOD1_TRIG_PER", "Period value");

                    choice.Option(TriggerValueSource.Duty, "IMXRT_FLEXPWM3_MOD1_TRIG_DUTY", "Duty cycle value");
                });
            }

            ImxrtFlexpwm3Mod1SyncSrc = this.Config<int>("IMXRT_FLEXPWM3_MOD1_SYNC_SRC")
                .Prompt("Synchronization source signal")
                .Default(-1)
                .Range(static () => RuleValue.From("-1"), static () => RuleValue.From("130"))
                .Help("PWM module can be synchronized by an external signal. This\nconfig option selects the signal's source. The number in\nIMXRT_FLEXPWM3_MOD1_SYNC_SRC corresponds with the XBAR\nnumber (please refer to the documentation for XBAR numbers).\n\n-1 (default value) means the module is not to be synchronized.");
        }

        ImxrtFlexpwm3Mod2 = this.Config<bool>("IMXRT_FLEXPWM3_MOD2")
            .Prompt("FLEXPWM3 Module 2")
            .Default(false);

        if (ImxrtFlexpwm3Mod2.Value)
        {
            ImxrtFlexpwm3Mod2UseOutB = this.Config<bool>("IMXRT_FLEXPWM3_MOD2_USE_OUT_B")
                .Prompt("Use output B")
                .Default(false);

            if (ImxrtFlexpwm3Mod2UseOutB.Value)
            {
                ImxrtFlexpwm3Mod2Comp = this.Config<bool>("IMXRT_FLEXPWM3_MOD2_COMP")
                    .Prompt("Use complementary output")
                    .Default(false);
            }

            ImxrtFlexpwm3Mod2Trig = this.Config<bool>("IMXRT_FLEXPWM3_MOD2_TRIG")
                .Prompt("Enable trigger generation")
                .Default(false)
                .Help("Use PWM submodule to trigger FLEXPWM3_PWM2_OUT_TRIG01 output\nfrom submodule 1. This can be used to generate an\ninterrupt that can trigger ADC conversion or synchronize\nother PWMs for example.");

            if (ImxrtFlexpwm3Mod2Trig.Value)
            {
                SelectedTriggerValueSource2 = this.Choice<TriggerValueSource2>(choice =>
                {
                    choice.Prompt("Trigger value source");
                    choice.Default(TriggerValueSource2.Per);
                    choice.Help("PWM can use either duty cycle value or period value register\nto generate the trigger. The trigger is generated when the timer\nreaches the corresponding value.");

                    choice.Option(TriggerValueSource2.Per, "IMXRT_FLEXPWM3_MOD2_TRIG_PER", "Period value");

                    choice.Option(TriggerValueSource2.Duty, "IMXRT_FLEXPWM3_MOD2_TRIG_DUTY", "Duty cycle value");
                });
            }

            ImxrtFlexpwm3Mod2SyncSrc = this.Config<int>("IMXRT_FLEXPWM3_MOD2_SYNC_SRC")
                .Prompt("Synchronization source signal")
                .Default(-1)
                .Range(static () => RuleValue.From("-1"), static () => RuleValue.From("130"))
                .Help("PWM module can be synchronized by an external signal. This\nconfig option selects the signal's source. The number in\nIMXRT_FLEXPWM3_MOD2_SYNC_SRC corresponds with the XBAR\nnumber (please refer to the documentation for XBAR numbers).\n\n-1 (default value) means the module is not to be synchronized.");
        }

        ImxrtFlexpwm3Mod3 = this.Config<bool>("IMXRT_FLEXPWM3_MOD3")
            .Prompt("FLEXPWM3 Module 3")
            .Default(false);

        if (ImxrtFlexpwm3Mod3.Value)
        {
            ImxrtFlexpwm3Mod3UseOutB = this.Config<bool>("IMXRT_FLEXPWM3_MOD3_USE_OUT_B")
                .Prompt("Use output B")
                .Default(false);

            if (ImxrtFlexpwm3Mod3UseOutB.Value)
            {
                ImxrtFlexpwm3Mod3Comp = this.Config<bool>("IMXRT_FLEXPWM3_MOD3_COMP")
                    .Prompt("Use complementary output")
                    .Default(false);
            }

            ImxrtFlexpwm3Mod3Trig = this.Config<bool>("IMXRT_FLEXPWM3_MOD3_TRIG")
                .Prompt("Enable trigger generation")
                .Default(false)
                .Help("Use PWM submodule to trigger FLEXPWM3_PWM3_OUT_TRIG01 output\nfrom submodule 1. This can be used to generate an\ninterrupt that can trigger ADC conversion or synchronize\nother PWMs for example.");

            if (ImxrtFlexpwm3Mod3Trig.Value)
            {
                SelectedTriggerValueSource3 = this.Choice<TriggerValueSource3>(choice =>
                {
                    choice.Prompt("Trigger value source");
                    choice.Default(TriggerValueSource3.Per);
                    choice.Help("PWM can use either duty cycle value or period value register\nto generate the trigger. The trigger is generated when the timer\nreaches the corresponding value.");

                    choice.Option(TriggerValueSource3.Per, "IMXRT_FLEXPWM3_MOD3_TRIG_PER", "Period value");

                    choice.Option(TriggerValueSource3.Duty, "IMXRT_FLEXPWM3_MOD3_TRIG_DUTY", "Duty cycle value");
                });
            }

            ImxrtFlexpwm3Mod3SyncSrc = this.Config<int>("IMXRT_FLEXPWM3_MOD3_SYNC_SRC")
                .Prompt("Synchronization source signal")
                .Default(-1)
                .Range(static () => RuleValue.From("-1"), static () => RuleValue.From("130"))
                .Help("PWM module can be synchronized by an external signal. This\nconfig option selects the signal's source. The number in\nIMXRT_FLEXPWM3_MOD3_SYNC_SRC corresponds with the XBAR\nnumber (please refer to the documentation for XBAR numbers).\n\n-1 (default value) means the module is not to be synchronized.");
        }

        ImxrtFlexpwm3Mod4 = this.Config<bool>("IMXRT_FLEXPWM3_MOD4")
            .Prompt("FLEXPWM3 Module 4")
            .Default(false);

        if (ImxrtFlexpwm3Mod4.Value)
        {
            ImxrtFlexpwm3Mod4UseOutB = this.Config<bool>("IMXRT_FLEXPWM3_MOD4_USE_OUT_B")
                .Prompt("Use output B")
                .Default(false);

            if (ImxrtFlexpwm3Mod4UseOutB.Value)
            {
                ImxrtFlexpwm3Mod4Comp = this.Config<bool>("IMXRT_FLEXPWM3_MOD4_COMP")
                    .Prompt("Use complementary output")
                    .Default(false);
            }

            ImxrtFlexpwm3Mod4Trig = this.Config<bool>("IMXRT_FLEXPWM3_MOD4_TRIG")
                .Prompt("Enable trigger generation")
                .Default(false)
                .Help("Use PWM submodule to trigger FLEXPWM3_PWM4_OUT_TRIG01 output\nfrom submodule 1. This can be used to generate an\ninterrupt that can trigger ADC conversion or synchronize\nother PWMs for example.");

            if (ImxrtFlexpwm3Mod4Trig.Value)
            {
                SelectedTriggerValueSource4 = this.Choice<TriggerValueSource4>(choice =>
                {
                    choice.Prompt("Trigger value source");
                    choice.Default(TriggerValueSource4.Per);
                    choice.Help("PWM can use either duty cycle value or period value register\nto generate the trigger. The trigger is generated when the timer\nreaches the corresponding value.");

                    choice.Option(TriggerValueSource4.Per, "IMXRT_FLEXPWM3_MOD4_TRIG_PER", "Period value");

                    choice.Option(TriggerValueSource4.Duty, "IMXRT_FLEXPWM3_MOD4_TRIG_DUTY", "Duty cycle value");
                });
            }

            ImxrtFlexpwm3Mod4SyncSrc = this.Config<int>("IMXRT_FLEXPWM3_MOD4_SYNC_SRC")
                .Prompt("Synchronization source signal")
                .Default(-1)
                .Range(static () => RuleValue.From("-1"), static () => RuleValue.From("130"))
                .Help("PWM module can be synchronized by an external signal. This\nconfig option selects the signal's source. The number in\nIMXRT_FLEXPWM3_MOD4_SYNC_SRC corresponds with the XBAR\nnumber (please refer to the documentation for XBAR numbers).\n\n-1 (default value) means the module is not to be synchronized.");
        }
    }
}

internal sealed class ImxrtFlexpwm4ConfigurationMenu : Menu
{
    public enum TriggerValueSource { Per, Duty }
    public enum TriggerValueSource2 { Per, Duty }
    public enum TriggerValueSource3 { Per, Duty }
    public enum TriggerValueSource4 { Per, Duty }
    public Config<bool> ImxrtFlexpwm4Mod1 { get; private set; } = null!;
    public Config<bool> ImxrtFlexpwm4Mod1UseOutB { get; private set; } = null!;
    public Config<bool> ImxrtFlexpwm4Mod1Comp { get; private set; } = null!;
    public Config<bool> ImxrtFlexpwm4Mod1Trig { get; private set; } = null!;
    public Choice<TriggerValueSource> SelectedTriggerValueSource { get; private set; } = null!;
    public Config<int> ImxrtFlexpwm4Mod1SyncSrc { get; private set; } = null!;
    public Config<bool> ImxrtFlexpwm4Mod2 { get; private set; } = null!;
    public Config<bool> ImxrtFlexpwm4Mod2UseOutB { get; private set; } = null!;
    public Config<bool> ImxrtFlexpwm4Mod2Comp { get; private set; } = null!;
    public Config<bool> ImxrtFlexpwm4Mod2Trig { get; private set; } = null!;
    public Choice<TriggerValueSource2> SelectedTriggerValueSource2 { get; private set; } = null!;
    public Config<int> ImxrtFlexpwm4Mod2SyncSrc { get; private set; } = null!;
    public Config<bool> ImxrtFlexpwm4Mod3 { get; private set; } = null!;
    public Config<bool> ImxrtFlexpwm4Mod3UseOutB { get; private set; } = null!;
    public Config<bool> ImxrtFlexpwm4Mod3Comp { get; private set; } = null!;
    public Config<bool> ImxrtFlexpwm4Mod3Trig { get; private set; } = null!;
    public Choice<TriggerValueSource3> SelectedTriggerValueSource3 { get; private set; } = null!;
    public Config<int> ImxrtFlexpwm4Mod3SyncSrc { get; private set; } = null!;
    public Config<bool> ImxrtFlexpwm4Mod4 { get; private set; } = null!;
    public Config<bool> ImxrtFlexpwm4Mod4UseOutB { get; private set; } = null!;
    public Config<bool> ImxrtFlexpwm4Mod4Comp { get; private set; } = null!;
    public Config<bool> ImxrtFlexpwm4Mod4Trig { get; private set; } = null!;
    public Choice<TriggerValueSource4> SelectedTriggerValueSource4 { get; private set; } = null!;
    public Config<int> ImxrtFlexpwm4Mod4SyncSrc { get; private set; } = null!;

    internal ImxrtFlexpwm4ConfigurationMenu() : base("FLEXPWM4 Configuration")
    {
        ImxrtFlexpwm4Mod1 = this.Config<bool>("IMXRT_FLEXPWM4_MOD1")
            .Prompt("FLEXPWM4 Module 1")
            .Default(false);

        if (ImxrtFlexpwm4Mod1.Value)
        {
            ImxrtFlexpwm4Mod1UseOutB = this.Config<bool>("IMXRT_FLEXPWM4_MOD1_USE_OUT_B")
                .Prompt("Use output B")
                .Default(false);

            if (ImxrtFlexpwm4Mod1UseOutB.Value)
            {
                ImxrtFlexpwm4Mod1Comp = this.Config<bool>("IMXRT_FLEXPWM4_MOD1_COMP")
                    .Prompt("Use complementary output")
                    .Default(false);
            }

            ImxrtFlexpwm4Mod1Trig = this.Config<bool>("IMXRT_FLEXPWM4_MOD1_TRIG")
                .Prompt("Enable trigger generation")
                .Default(false)
                .Help("Use PWM submodule to trigger FLEXPWM4_PWM1_OUT_TRIG01 output\nfrom submodule 1. This can be used to generate an\ninterrupt that can trigger ADC conversion or synchronize\nother PWMs for example.");

            if (ImxrtFlexpwm4Mod1Trig.Value)
            {
                SelectedTriggerValueSource = this.Choice<TriggerValueSource>(choice =>
                {
                    choice.Prompt("Trigger value source");
                    choice.Default(TriggerValueSource.Per);
                    choice.Help("PWM can use either duty cycle value or period value register\nto generate the trigger. The trigger is generated when the timer\nreaches the corresponding value.");

                    choice.Option(TriggerValueSource.Per, "IMXRT_FLEXPWM4_MOD1_TRIG_PER", "Period value");

                    choice.Option(TriggerValueSource.Duty, "IMXRT_FLEXPWM4_MOD1_TRIG_DUTY", "Duty cycle value");
                });
            }

            ImxrtFlexpwm4Mod1SyncSrc = this.Config<int>("IMXRT_FLEXPWM4_MOD1_SYNC_SRC")
                .Prompt("Synchronization source signal")
                .Default(-1)
                .Range(static () => RuleValue.From("-1"), static () => RuleValue.From("130"))
                .Help("PWM module can be synchronized by an external signal. This\nconfig option selects the signal's source. The number in\nIMXRT_FLEXPWM4_MOD1_SYNC_SRC corresponds with the XBAR\nnumber (please refer to the documentation for XBAR numbers).\n\n-1 (default value) means the module is not to be synchronized.");
        }

        ImxrtFlexpwm4Mod2 = this.Config<bool>("IMXRT_FLEXPWM4_MOD2")
            .Prompt("FLEXPWM4 Module 2")
            .Default(false);

        if (ImxrtFlexpwm4Mod2.Value)
        {
            ImxrtFlexpwm4Mod2UseOutB = this.Config<bool>("IMXRT_FLEXPWM4_MOD2_USE_OUT_B")
                .Prompt("Use output B")
                .Default(false);

            if (ImxrtFlexpwm4Mod2UseOutB.Value)
            {
                ImxrtFlexpwm4Mod2Comp = this.Config<bool>("IMXRT_FLEXPWM4_MOD2_COMP")
                    .Prompt("Use complementary output")
                    .Default(false);
            }

            ImxrtFlexpwm4Mod2Trig = this.Config<bool>("IMXRT_FLEXPWM4_MOD2_TRIG")
                .Prompt("Enable trigger generation")
                .Default(false)
                .Help("Use PWM submodule to trigger FLEXPWM4_PWM2_OUT_TRIG01 output\nfrom submodule 1. This can be used to generate an\ninterrupt that can trigger ADC conversion or synchronize\nother PWMs for example.");

            if (ImxrtFlexpwm4Mod2Trig.Value)
            {
                SelectedTriggerValueSource2 = this.Choice<TriggerValueSource2>(choice =>
                {
                    choice.Prompt("Trigger value source");
                    choice.Default(TriggerValueSource2.Per);
                    choice.Help("PWM can use either duty cycle value or period value register\nto generate the trigger. The trigger is generated when the timer\nreaches the corresponding value.");

                    choice.Option(TriggerValueSource2.Per, "IMXRT_FLEXPWM4_MOD2_TRIG_PER", "Period value");

                    choice.Option(TriggerValueSource2.Duty, "IMXRT_FLEXPWM4_MOD2_TRIG_DUTY", "Duty cycle value");
                });
            }

            ImxrtFlexpwm4Mod2SyncSrc = this.Config<int>("IMXRT_FLEXPWM4_MOD2_SYNC_SRC")
                .Prompt("Synchronization source signal")
                .Default(-1)
                .Range(static () => RuleValue.From("-1"), static () => RuleValue.From("130"))
                .Help("PWM module can be synchronized by an external signal. This\nconfig option selects the signal's source. The number in\nIMXRT_FLEXPWM4_MOD2_SYNC_SRC corresponds with the XBAR\nnumber (please refer to the documentation for XBAR numbers).\n\n-1 (default value) means the module is not to be synchronized.");
        }

        ImxrtFlexpwm4Mod3 = this.Config<bool>("IMXRT_FLEXPWM4_MOD3")
            .Prompt("FLEXPWM4 Module 3")
            .Default(false);

        if (ImxrtFlexpwm4Mod3.Value)
        {
            ImxrtFlexpwm4Mod3UseOutB = this.Config<bool>("IMXRT_FLEXPWM4_MOD3_USE_OUT_B")
                .Prompt("Use output B")
                .Default(false);

            if (ImxrtFlexpwm4Mod3UseOutB.Value)
            {
                ImxrtFlexpwm4Mod3Comp = this.Config<bool>("IMXRT_FLEXPWM4_MOD3_COMP")
                    .Prompt("Use complementary output")
                    .Default(false);
            }

            ImxrtFlexpwm4Mod3Trig = this.Config<bool>("IMXRT_FLEXPWM4_MOD3_TRIG")
                .Prompt("Enable trigger generation")
                .Default(false)
                .Help("Use PWM submodule to trigger FLEXPWM4_PWM3_OUT_TRIG01 output\nfrom submodule 1. This can be used to generate an\ninterrupt that can trigger ADC conversion or synchronize\nother PWMs for example.");

            if (ImxrtFlexpwm4Mod3Trig.Value)
            {
                SelectedTriggerValueSource3 = this.Choice<TriggerValueSource3>(choice =>
                {
                    choice.Prompt("Trigger value source");
                    choice.Default(TriggerValueSource3.Per);
                    choice.Help("PWM can use either duty cycle value or period value register\nto generate the trigger. The trigger is generated when the timer\nreaches the corresponding value.");

                    choice.Option(TriggerValueSource3.Per, "IMXRT_FLEXPWM4_MOD3_TRIG_PER", "Period value");

                    choice.Option(TriggerValueSource3.Duty, "IMXRT_FLEXPWM4_MOD3_TRIG_DUTY", "Duty cycle value");
                });
            }

            ImxrtFlexpwm4Mod3SyncSrc = this.Config<int>("IMXRT_FLEXPWM4_MOD3_SYNC_SRC")
                .Prompt("Synchronization source signal")
                .Default(-1)
                .Range(static () => RuleValue.From("-1"), static () => RuleValue.From("130"))
                .Help("PWM module can be synchronized by an external signal. This\nconfig option selects the signal's source. The number in\nIMXRT_FLEXPWM4_MOD3_SYNC_SRC corresponds with the XBAR\nnumber (please refer to the documentation for XBAR numbers).\n\n-1 (default value) means the module is not to be synchronized.");
        }

        ImxrtFlexpwm4Mod4 = this.Config<bool>("IMXRT_FLEXPWM4_MOD4")
            .Prompt("FLEXPWM4 Module 4")
            .Default(false);

        if (ImxrtFlexpwm4Mod4.Value)
        {
            ImxrtFlexpwm4Mod4UseOutB = this.Config<bool>("IMXRT_FLEXPWM4_MOD4_USE_OUT_B")
                .Prompt("Use output B")
                .Default(false);

            if (ImxrtFlexpwm4Mod4UseOutB.Value)
            {
                ImxrtFlexpwm4Mod4Comp = this.Config<bool>("IMXRT_FLEXPWM4_MOD4_COMP")
                    .Prompt("Use complementary output")
                    .Default(false);
            }

            ImxrtFlexpwm4Mod4Trig = this.Config<bool>("IMXRT_FLEXPWM4_MOD4_TRIG")
                .Prompt("Enable trigger generation")
                .Default(false)
                .Help("Use PWM submodule to trigger FLEXPWM4_PWM4_OUT_TRIG01 output\nfrom submodule 1. This can be used to generate an\ninterrupt that can trigger ADC conversion or synchronize\nother PWMs for example.");

            if (ImxrtFlexpwm4Mod4Trig.Value)
            {
                SelectedTriggerValueSource4 = this.Choice<TriggerValueSource4>(choice =>
                {
                    choice.Prompt("Trigger value source");
                    choice.Default(TriggerValueSource4.Per);
                    choice.Help("PWM can use either duty cycle value or period value register\nto generate the trigger. The trigger is generated when the timer\nreaches the corresponding value.");

                    choice.Option(TriggerValueSource4.Per, "IMXRT_FLEXPWM4_MOD4_TRIG_PER", "Period value");

                    choice.Option(TriggerValueSource4.Duty, "IMXRT_FLEXPWM4_MOD4_TRIG_DUTY", "Duty cycle value");
                });
            }

            ImxrtFlexpwm4Mod4SyncSrc = this.Config<int>("IMXRT_FLEXPWM4_MOD4_SYNC_SRC")
                .Prompt("Synchronization source signal")
                .Default(-1)
                .Range(static () => RuleValue.From("-1"), static () => RuleValue.From("130"))
                .Help("PWM module can be synchronized by an external signal. This\nconfig option selects the signal's source. The number in\nIMXRT_FLEXPWM4_MOD4_SYNC_SRC corresponds with the XBAR\nnumber (please refer to the documentation for XBAR numbers).\n\n-1 (default value) means the module is not to be synchronized.");
        }
    }
}

internal sealed class ImxrtLpi2cPeripheralsMenu : Menu
{
    public Config<bool> ImxrtLpi2c1 { get; private set; } = null!;
    public Config<int> Lpi2c1Busyidle { get; private set; } = null!;
    public Config<bool> Lpi2c1Dma { get; private set; } = null!;
    public Config<int> Lpi2c1Filtscl { get; private set; } = null!;
    public Config<int> Lpi2c1Filtsda { get; private set; } = null!;
    public Config<bool> ImxrtLpi2c2 { get; private set; } = null!;
    public Config<int> Lpi2c2Busyidle { get; private set; } = null!;
    public Config<bool> Lpi2c2Dma { get; private set; } = null!;
    public Config<int> Lpi2c2Filtscl { get; private set; } = null!;
    public Config<int> Lpi2c2Filtsda { get; private set; } = null!;
    public Config<bool> ImxrtLpi2c3 { get; private set; } = null!;
    public Config<int> Lpi2c3Busyidle { get; private set; } = null!;
    public Config<bool> Lpi2c3Dma { get; private set; } = null!;
    public Config<int> Lpi2c3Filtscl { get; private set; } = null!;
    public Config<int> Lpi2c3Filtsda { get; private set; } = null!;
    public Config<bool> ImxrtLpi2c4 { get; private set; } = null!;
    public Config<int> Lpi2c4Busyidle { get; private set; } = null!;
    public Config<bool> Lpi2c4Dma { get; private set; } = null!;
    public Config<int> Lpi2c4Filtscl { get; private set; } = null!;
    public Config<int> Lpi2c4Filtsda { get; private set; } = null!;
    public Config<bool> ImxrtLpi2c5 { get; private set; } = null!;
    public Config<int> Lpi2c5Busyidle { get; private set; } = null!;
    public Config<int> Lpi2c5Filtscl { get; private set; } = null!;
    public Config<int> Lpi2c5Filtsda { get; private set; } = null!;
    public Config<bool> ImxrtLpi2c6 { get; private set; } = null!;
    public Config<int> Lpi2c6Busyidle { get; private set; } = null!;
    public Config<int> Lpi2c6Filtscl { get; private set; } = null!;
    public Config<int> Lpi2c6Filtsda { get; private set; } = null!;

    internal ImxrtLpi2cPeripheralsMenu() : base("LPI2C Peripherals")
    {
        ImxrtLpi2c1 = this.Config<bool>("IMXRT_LPI2C1", isMenu: true)
            .Prompt("LPI2C1")
            .Default(false);
        if (Symbols.ImxrtLpi2c1.Value)
        {
            Symbols.ImxrtLpi2c.Value = true;
        }

        if (ImxrtLpi2c1.Value)
        {
            Lpi2c1Busyidle = this.Config<int>("LPI2C1_BUSYIDLE")
                .Prompt("Bus idle timeout period in clock cycles")
                .Default(0);

            if (Symbols.ImxrtLpi2cDma.Value)
            {
                Lpi2c1Dma = this.Config<bool>("LPI2C1_DMA")
                    .Prompt("Enable DMA for I2C1")
                    .Default(false);
            }

            Lpi2c1Filtscl = this.Config<int>("LPI2C1_FILTSCL")
                .Prompt("I2C master digital glitch filters for SCL input in clock cycles")
                .Default(0);

            Lpi2c1Filtsda = this.Config<int>("LPI2C1_FILTSDA")
                .Prompt("I2C master digital glitch filters for SDA input in clock cycles")
                .Default(0);
        }

        ImxrtLpi2c2 = this.Config<bool>("IMXRT_LPI2C2", isMenu: true)
            .Prompt("LPI2C2")
            .Default(false);
        if (Symbols.ImxrtLpi2c2.Value)
        {
            Symbols.ImxrtLpi2c.Value = true;
        }

        if (ImxrtLpi2c2.Value)
        {
            Lpi2c2Busyidle = this.Config<int>("LPI2C2_BUSYIDLE")
                .Prompt("Bus idle timeout period in clock cycles")
                .Default(0);

            if (Symbols.ImxrtLpi2cDma.Value)
            {
                Lpi2c2Dma = this.Config<bool>("LPI2C2_DMA")
                    .Prompt("Enable DMA for I2C2")
                    .Default(false);
            }

            Lpi2c2Filtscl = this.Config<int>("LPI2C2_FILTSCL")
                .Prompt("I2C master digital glitch filters for SCL input in clock cycles")
                .Default(0);

            Lpi2c2Filtsda = this.Config<int>("LPI2C2_FILTSDA")
                .Prompt("I2C master digital glitch filters for SDA input in clock cycles")
                .Default(0);
        }

        ImxrtLpi2c3 = this.Config<bool>("IMXRT_LPI2C3", isMenu: true)
            .Prompt("LPI2C3")
            .Default(false);
        if (Symbols.ImxrtLpi2c3.Value)
        {
            Symbols.ImxrtLpi2c.Value = true;
        }

        if (ImxrtLpi2c3.Value)
        {
            Lpi2c3Busyidle = this.Config<int>("LPI2C3_BUSYIDLE")
                .Prompt("Bus idle timeout period in clock cycles")
                .Default(0);

            if (Symbols.ImxrtLpi2cDma.Value)
            {
                Lpi2c3Dma = this.Config<bool>("LPI2C3_DMA")
                    .Prompt("Enable DMA for I2C3")
                    .Default(false);
            }

            Lpi2c3Filtscl = this.Config<int>("LPI2C3_FILTSCL")
                .Prompt("I2C master digital glitch filters for SCL input in clock cycles")
                .Default(0);

            Lpi2c3Filtsda = this.Config<int>("LPI2C3_FILTSDA")
                .Prompt("I2C master digital glitch filters for SDA input in clock cycles")
                .Default(0);
        }

        ImxrtLpi2c4 = this.Config<bool>("IMXRT_LPI2C4", isMenu: true)
            .Prompt("LPI2C4")
            .Default(false);
        if (Symbols.ImxrtLpi2c4.Value)
        {
            Symbols.ImxrtLpi2c.Value = true;
        }

        if (ImxrtLpi2c4.Value)
        {
            Lpi2c4Busyidle = this.Config<int>("LPI2C4_BUSYIDLE")
                .Prompt("Bus idle timeout period in clock cycles")
                .Default(0);

            if (Symbols.ImxrtLpi2cDma.Value)
            {
                Lpi2c4Dma = this.Config<bool>("LPI2C4_DMA")
                    .Prompt("Enable DMA for I2C4")
                    .Default(false);
            }

            Lpi2c4Filtscl = this.Config<int>("LPI2C4_FILTSCL")
                .Prompt("I2C master digital glitch filters for SCL input in clock cycles")
                .Default(0);

            Lpi2c4Filtsda = this.Config<int>("LPI2C4_FILTSDA")
                .Prompt("I2C master digital glitch filters for SDA input in clock cycles")
                .Default(0);
        }

        if (Symbols.ArchFamilyImxrt117x.Value)
        {
            ImxrtLpi2c5 = this.Config<bool>("IMXRT_LPI2C5", isMenu: true)
                .Prompt("LPI2C5")
                .Default(false);
            if (Symbols.ImxrtLpi2c5.Value)
            {
                Symbols.ImxrtLpi2c.Value = true;
            }
        }

        if (ImxrtLpi2c5.Value)
        {
            Lpi2c5Busyidle = this.Config<int>("LPI2C5_BUSYIDLE")
                .Prompt("Bus idle timeout period in clock cycles")
                .Default(0);

            Lpi2c5Filtscl = this.Config<int>("LPI2C5_FILTSCL")
                .Prompt("I2C master digital glitch filters for SCL input in clock cycles")
                .Default(0);

            Lpi2c5Filtsda = this.Config<int>("LPI2C5_FILTSDA")
                .Prompt("I2C master digital glitch filters for SDA input in clock cycles")
                .Default(0);
        }

        if (Symbols.ArchFamilyImxrt117x.Value)
        {
            ImxrtLpi2c6 = this.Config<bool>("IMXRT_LPI2C6", isMenu: true)
                .Prompt("LPI2C6")
                .Default(false);
            if (Symbols.ImxrtLpi2c6.Value)
            {
                Symbols.ImxrtLpi2c.Value = true;
            }
        }

        if (ImxrtLpi2c6.Value)
        {
            Lpi2c6Busyidle = this.Config<int>("LPI2C6_BUSYIDLE")
                .Prompt("Bus idle timeout period in clock cycles")
                .Default(0);

            Lpi2c6Filtscl = this.Config<int>("LPI2C6_FILTSCL")
                .Prompt("I2C master digital glitch filters for SCL input in clock cycles")
                .Default(0);

            Lpi2c6Filtsda = this.Config<int>("LPI2C6_FILTSDA")
                .Prompt("I2C master digital glitch filters for SDA input in clock cycles")
                .Default(0);
        }
    }
}

internal sealed class ImxrtLpspiPeripheralsMenu : Menu
{
    public Config<bool> ImxrtLpspi1 { get; private set; } = null!;
    public Config<bool> ImxrtLpspi2 { get; private set; } = null!;
    public Config<bool> ImxrtLpspi3 { get; private set; } = null!;
    public Config<bool> ImxrtLpspi4 { get; private set; } = null!;
    public Config<bool> ImxrtLpspi5 { get; private set; } = null!;
    public Config<bool> ImxrtLpspi6 { get; private set; } = null!;

    internal ImxrtLpspiPeripheralsMenu() : base("LPSPI Peripherals")
    {
        ImxrtLpspi1 = this.Config<bool>("IMXRT_LPSPI1", isMenu: true)
            .Prompt("LPSPI1")
            .Default(false);
        if (Symbols.ImxrtLpspi1.Value)
        {
            Symbols.ImxrtLpspi.Value = true;
        }

        ImxrtLpspi2 = this.Config<bool>("IMXRT_LPSPI2", isMenu: true)
            .Prompt("LPSPI2")
            .Default(false);
        if (Symbols.ImxrtLpspi2.Value)
        {
            Symbols.ImxrtLpspi.Value = true;
        }

        ImxrtLpspi3 = this.Config<bool>("IMXRT_LPSPI3", isMenu: true)
            .Prompt("LPSPI3")
            .Default(false);
        if (Symbols.ImxrtLpspi3.Value)
        {
            Symbols.ImxrtLpspi.Value = true;
        }

        ImxrtLpspi4 = this.Config<bool>("IMXRT_LPSPI4", isMenu: true)
            .Prompt("LPSPI4")
            .Default(false);
        if (Symbols.ImxrtLpspi4.Value)
        {
            Symbols.ImxrtLpspi.Value = true;
        }

        if (Symbols.ArchFamilyImxrt117x.Value)
        {
            ImxrtLpspi5 = this.Config<bool>("IMXRT_LPSPI5", isMenu: true)
                .Prompt("LPSPI5")
                .Default(false);
            if (Symbols.ImxrtLpspi5.Value)
            {
                Symbols.ImxrtLpspi.Value = true;
            }

            ImxrtLpspi6 = this.Config<bool>("IMXRT_LPSPI6", isMenu: true)
                .Prompt("LPSPI6")
                .Default(false);
            if (Symbols.ImxrtLpspi6.Value)
            {
                Symbols.ImxrtLpspi.Value = true;
            }
        }
    }
}

internal sealed class ImxrtFlexspiPeripheralsMenu : Menu
{
    public Config<bool> ImxrtFlexspi1 { get; private set; } = null!;
    public Config<bool> ImxrtFlexspi1Xip { get; private set; } = null!;
    public Config<bool> ImxrtFlexspi2 { get; private set; } = null!;
    public Config<bool> ImxrtFlexspi2Xip { get; private set; } = null!;

    internal ImxrtFlexspiPeripheralsMenu() : base("FLEXSPI Peripherals")
    {
        ImxrtFlexspi1 = this.Config<bool>("IMXRT_FLEXSPI1", isMenu: true)
            .Prompt("FLEXSPI1")
            .Default(false);
        if (Symbols.ImxrtFlexspi1.Value)
        {
            Symbols.ImxrtFlexspi.Value = true;
        }

        if (ImxrtFlexspi1.Value)
        {
            ImxrtFlexspi1Xip = this.Config<bool>("IMXRT_FLEXSPI1_XIP", isMenu: true)
                .Prompt("FLEXSPI1 is used for XIP")
                .Default(false)
                .Help("FlexSPI1 is used as XIP thus already\ninitialized by the bootloader");
        }

        if (Symbols.ImxrtHaveFlexspi2.Value)
        {
            ImxrtFlexspi2 = this.Config<bool>("IMXRT_FLEXSPI2", isMenu: true)
                .Prompt("FLEXSPI2")
                .Default(false);
            if (Symbols.ImxrtFlexspi2.Value)
            {
                Symbols.ImxrtFlexspi.Value = true;
            }
        }

        if (ImxrtFlexspi2.Value)
        {
            ImxrtFlexspi2Xip = this.Config<bool>("IMXRT_FLEXSPI2_XIP", isMenu: true)
                .Prompt("FLEXSPI2 is used for XIP")
                .Default(false)
                .Help("FlexSPI2 is used as XIP thus already\ninitialized by the bootloader");
        }
    }
}

internal sealed class ImxrtAdcPeripheralsMenu : Menu
{
    public Config<bool> ImxrtAdc1 { get; private set; } = null!;
    public Config<int> ImxrtAdc1Etc { get; private set; } = null!;
    public Config<bool> ImxrtAdc2 { get; private set; } = null!;
    public Config<int> ImxrtAdc2Etc { get; private set; } = null!;

    internal ImxrtAdcPeripheralsMenu() : base("ADC Peripherals")
    {
        ImxrtAdc1 = this.Config<bool>("IMXRT_ADC1", isMenu: true)
            .Prompt("ADC1")
            .Default(false);
        if (Symbols.ImxrtAdc1.Value)
        {
            Symbols.ImxrtAdc.Value = true;
        }

        if (ImxrtAdc1.Value)
        {
            ImxrtAdc1Etc = this.Config<int>("IMXRT_ADC1_ETC")
                .Prompt("ADC1 External Trigger")
                .Range(static () => RuleValue.From("-1"), static () => RuleValue.From("130"))
                .Default(-1)
                .Help("ADC module can be triggered by an external source (timer, PWM, etc).\nThis config option selects the signal's source. The number in\nIMXRT_ADC1_ETC corresponds with the XBAR number of the source (please\nrefer to the documentation for XBAR numbers).\n\n-1 (default value) means the conversion is not to be triggered by an\nexternal source.");
        }

        ImxrtAdc2 = this.Config<bool>("IMXRT_ADC2", isMenu: true)
            .Prompt("ADC2")
            .Default(false);
        if (Symbols.ImxrtAdc2.Value)
        {
            Symbols.ImxrtAdc.Value = true;
        }

        if (ImxrtAdc2.Value)
        {
            ImxrtAdc2Etc = this.Config<int>("IMXRT_ADC2_ETC")
                .Prompt("ADC2 External Trigger")
                .Range(static () => RuleValue.From("-1"), static () => RuleValue.From("130"))
                .Default(-1)
                .Help("ADC module can be triggered by an external source (timer, PWM, etc).\nThis config option selects the signal's source. The number in\nIMXRT_ADC2_ETC corresponds with the XBAR number of the source (please\nrefer to the documentation for XBAR numbers).\n\n-1 (default value) means the conversion is not to be triggered by an\nexternal source.");
        }
    }
}

internal sealed class ImxrtEncPeripheralsMenu : Menu
{
    public Config<bool> ImxrtEnc1 { get; private set; } = null!;
    public Config<int> Enc1Initval { get; private set; } = null!;
    public Config<bool> Enc1Dir { get; private set; } = null!;
    public Config<int> Enc1Filtper { get; private set; } = null!;
    public Config<int> Enc1Filtcnt { get; private set; } = null!;
    public Config<bool> Enc1Mod { get; private set; } = null!;
    public Config<Hex> Enc1Modulus { get; private set; } = null!;
    public Config<bool> Enc1Hip { get; private set; } = null!;
    public Config<bool> Enc1Hne { get; private set; } = null!;
    public Config<bool> Enc1Xie { get; private set; } = null!;
    public Config<bool> Enc1Xip { get; private set; } = null!;
    public Config<bool> Enc1Xne { get; private set; } = null!;
    public Config<bool> Enc1TstDir { get; private set; } = null!;
    public Config<int> Enc1TstPer { get; private set; } = null!;
    public Config<bool> ImxrtEnc2 { get; private set; } = null!;
    public Config<int> Enc2Initval { get; private set; } = null!;
    public Config<bool> Enc2Dir { get; private set; } = null!;
    public Config<int> Enc2Filtper { get; private set; } = null!;
    public Config<int> Enc2Filtcnt { get; private set; } = null!;
    public Config<bool> Enc2Mod { get; private set; } = null!;
    public Config<Hex> Enc2Modulus { get; private set; } = null!;
    public Config<bool> Enc2Hip { get; private set; } = null!;
    public Config<bool> Enc2Hne { get; private set; } = null!;
    public Config<bool> Enc2Xie { get; private set; } = null!;
    public Config<bool> Enc2Xip { get; private set; } = null!;
    public Config<bool> Enc2Xne { get; private set; } = null!;
    public Config<bool> Enc2TstDir { get; private set; } = null!;
    public Config<int> Enc2TstPer { get; private set; } = null!;
    public Config<bool> ImxrtEnc3 { get; private set; } = null!;
    public Config<int> Enc3Initval { get; private set; } = null!;
    public Config<bool> Enc3Dir { get; private set; } = null!;
    public Config<int> Enc3Filtper { get; private set; } = null!;
    public Config<int> Enc3Filtcnt { get; private set; } = null!;
    public Config<bool> Enc3Mod { get; private set; } = null!;
    public Config<Hex> Enc3Modulus { get; private set; } = null!;
    public Config<bool> Enc3Hip { get; private set; } = null!;
    public Config<bool> Enc3Hne { get; private set; } = null!;
    public Config<bool> Enc3Xie { get; private set; } = null!;
    public Config<bool> Enc3Xip { get; private set; } = null!;
    public Config<bool> Enc3Xne { get; private set; } = null!;
    public Config<bool> Enc3TstDir { get; private set; } = null!;
    public Config<int> Enc3TstPer { get; private set; } = null!;
    public Config<bool> ImxrtEnc4 { get; private set; } = null!;
    public Config<int> Enc4Initval { get; private set; } = null!;
    public Config<bool> Enc4Dir { get; private set; } = null!;
    public Config<int> Enc4Filtper { get; private set; } = null!;
    public Config<int> Enc4Filtcnt { get; private set; } = null!;
    public Config<bool> Enc4Mod { get; private set; } = null!;
    public Config<Hex> Enc4Modulus { get; private set; } = null!;
    public Config<bool> Enc4Hip { get; private set; } = null!;
    public Config<bool> Enc4Hne { get; private set; } = null!;
    public Config<bool> Enc4Xie { get; private set; } = null!;
    public Config<bool> Enc4Xip { get; private set; } = null!;
    public Config<bool> Enc4Xne { get; private set; } = null!;
    public Config<bool> Enc4TstDir { get; private set; } = null!;
    public Config<int> Enc4TstPer { get; private set; } = null!;

    internal ImxrtEncPeripheralsMenu() : base("ENC Peripherals")
    {
        ImxrtEnc1 = this.Config<bool>("IMXRT_ENC1", isMenu: true)
            .Prompt("ENC1")
            .Default(false);
        if (Symbols.ImxrtEnc1.Value)
        {
            Symbols.ImxrtEnc.Value = true;
        }

        if (ImxrtEnc1.Value)
        {
            Enc1Initval = this.Config<int>("ENC1_INITVAL")
                .Prompt("Initial position counter value")
                .Default(0);

            Enc1Dir = this.Config<bool>("ENC1_DIR")
                .Prompt("Reverse positive rotation direction")
                .Default(false)
                .Help("Select if PHASEB leading PHASEA pulses is positive rotation");

            Enc1Filtper = this.Config<int>("ENC1_FILTPER")
                .Prompt("Input filter sample period in clock cycles")
                .Default(0);

            Enc1Filtcnt = this.Config<int>("ENC1_FILTCNT")
                .Prompt("Number of input samples that filter will compare")
                .Default(0);

            Enc1Mod = this.Config<bool>("ENC1_MOD")
                .Prompt("Enable modulo counting")
                .Default(false);

            if (Enc1Mod.Value)
            {
                Enc1Modulus = this.Config<Hex>("ENC1_MODULUS")
                    .Prompt("Modulus to wrap around")
                    .Default(static () => RuleValue.From("0xffffffff"));
            }

            Enc1Hip = this.Config<bool>("ENC1_HIP")
                .Prompt("HOME signal initializes position counter")
                .Default(false);

            if (Enc1Hip.Value)
            {
                Enc1Hne = this.Config<bool>("ENC1_HNE")
                    .Prompt("Initialize on negedge of HOME")
                    .Default(false);
            }

            Enc1Xie = this.Config<bool>("ENC1_XIE")
                .Prompt("INDEX signal position capture")
                .Default(false);

            Enc1Xip = this.Config<bool>("ENC1_XIP")
                .Prompt("INDEX signal initializes position counter")
                .Default(false);

            if (Enc1Xip.Value)
            {
                Enc1Xne = this.Config<bool>("ENC1_XNE")
                    .Prompt("Initialize on negedge of INDEX")
                    .Default(false);
            }

            if (Symbols.DebugSensors.Value)
            {
                Enc1TstDir = this.Config<bool>("ENC1_TST_DIR")
                    .Prompt("Generate negative test counter advances")
                    .Default(false);

                Enc1TstPer = this.Config<int>("ENC1_TST_PER")
                    .Prompt("Period of test pulses in clock cycles")
                    .Default(31);
            }
        }

        ImxrtEnc2 = this.Config<bool>("IMXRT_ENC2", isMenu: true)
            .Prompt("ENC2")
            .Default(false);
        if (Symbols.ImxrtEnc2.Value)
        {
            Symbols.ImxrtEnc.Value = true;
        }

        if (ImxrtEnc2.Value)
        {
            Enc2Initval = this.Config<int>("ENC2_INITVAL")
                .Prompt("Initial position counter value")
                .Default(0);

            Enc2Dir = this.Config<bool>("ENC2_DIR")
                .Prompt("Reverse positive rotation direction")
                .Default(false)
                .Help("Select if PHASEB leading PHASEA pulses is positive rotation");

            Enc2Filtper = this.Config<int>("ENC2_FILTPER")
                .Prompt("Input filter sample period in clock cycles")
                .Default(0);

            Enc2Filtcnt = this.Config<int>("ENC2_FILTCNT")
                .Prompt("Number of input samples that filter will compare")
                .Default(0);

            Enc2Mod = this.Config<bool>("ENC2_MOD")
                .Prompt("Enable modulo counting")
                .Default(false);

            if (Enc2Mod.Value)
            {
                Enc2Modulus = this.Config<Hex>("ENC2_MODULUS")
                    .Prompt("Modulus to wrap around")
                    .Default(static () => RuleValue.From("0xffffffff"));
            }

            Enc2Hip = this.Config<bool>("ENC2_HIP")
                .Prompt("HOME signal initializes position counter")
                .Default(false);

            if (Enc2Hip.Value)
            {
                Enc2Hne = this.Config<bool>("ENC2_HNE")
                    .Prompt("Initialize on negedge of HOME")
                    .Default(false);
            }

            Enc2Xie = this.Config<bool>("ENC2_XIE")
                .Prompt("INDEX signal position capture")
                .Default(false);

            Enc2Xip = this.Config<bool>("ENC2_XIP")
                .Prompt("INDEX signal initializes position counter")
                .Default(false);

            if (Enc2Xip.Value)
            {
                Enc2Xne = this.Config<bool>("ENC2_XNE")
                    .Prompt("Initialize on negedge of INDEX")
                    .Default(false);
            }

            if (Symbols.DebugSensors.Value)
            {
                Enc2TstDir = this.Config<bool>("ENC2_TST_DIR")
                    .Prompt("Generate negative test counter advances")
                    .Default(false);

                Enc2TstPer = this.Config<int>("ENC2_TST_PER")
                    .Prompt("Period of test pulses in clock cycles")
                    .Default(31);
            }
        }

        if (Symbols.ArchFamilyImxrt105x.Value || Symbols.ArchFamilyImxrt106x.Value || Symbols.ArchFamilyImxrt117x.Value)
        {
            ImxrtEnc3 = this.Config<bool>("IMXRT_ENC3", isMenu: true)
                .Prompt("ENC3")
                .Default(false);
            if (Symbols.ImxrtEnc3.Value)
            {
                Symbols.ImxrtEnc.Value = true;
            }

            if (ImxrtEnc3.Value)
            {
                Enc3Initval = this.Config<int>("ENC3_INITVAL")
                    .Prompt("Initial position counter value")
                    .Default(0);

                Enc3Dir = this.Config<bool>("ENC3_DIR")
                    .Prompt("Reverse positive rotation direction")
                    .Default(false)
                    .Help("Select if PHASEB leading PHASEA pulses is positive rotation");

                Enc3Filtper = this.Config<int>("ENC3_FILTPER")
                    .Prompt("Input filter sample period in clock cycles")
                    .Default(0);

                Enc3Filtcnt = this.Config<int>("ENC3_FILTCNT")
                    .Prompt("Number of input samples that filter will compare")
                    .Default(0);

                Enc3Mod = this.Config<bool>("ENC3_MOD")
                    .Prompt("Enable modulo counting")
                    .Default(false);

                if (Enc3Mod.Value)
                {
                    Enc3Modulus = this.Config<Hex>("ENC3_MODULUS")
                        .Prompt("Modulus to wrap around")
                        .Default(static () => RuleValue.From("0xffffffff"));
                }

                Enc3Hip = this.Config<bool>("ENC3_HIP")
                    .Prompt("HOME signal initializes position counter")
                    .Default(false);

                if (Enc3Hip.Value)
                {
                    Enc3Hne = this.Config<bool>("ENC3_HNE")
                        .Prompt("Initialize on negedge of HOME")
                        .Default(false);
                }

                Enc3Xie = this.Config<bool>("ENC3_XIE")
                    .Prompt("INDEX signal position capture")
                    .Default(false);

                Enc3Xip = this.Config<bool>("ENC3_XIP")
                    .Prompt("INDEX signal initializes position counter")
                    .Default(false);

                if (Enc3Xip.Value)
                {
                    Enc3Xne = this.Config<bool>("ENC3_XNE")
                        .Prompt("Initialize on negedge of INDEX")
                        .Default(false);
                }

                if (Symbols.DebugSensors.Value)
                {
                    Enc3TstDir = this.Config<bool>("ENC3_TST_DIR")
                        .Prompt("Generate negative test counter advances")
                        .Default(false);

                    Enc3TstPer = this.Config<int>("ENC3_TST_PER")
                        .Prompt("Period of test pulses in clock cycles")
                        .Default(31);
                }
            }

            ImxrtEnc4 = this.Config<bool>("IMXRT_ENC4", isMenu: true)
                .Prompt("ENC4")
                .Default(false);
            if (Symbols.ImxrtEnc4.Value)
            {
                Symbols.ImxrtEnc.Value = true;
            }

            if (ImxrtEnc4.Value)
            {
                Enc4Initval = this.Config<int>("ENC4_INITVAL")
                    .Prompt("Initial position counter value")
                    .Default(0);

                Enc4Dir = this.Config<bool>("ENC4_DIR")
                    .Prompt("Reverse positive rotation direction")
                    .Default(false)
                    .Help("Select if PHASEB leading PHASEA pulses is positive rotation");

                Enc4Filtper = this.Config<int>("ENC4_FILTPER")
                    .Prompt("Input filter sample period in clock cycles")
                    .Default(0);

                Enc4Filtcnt = this.Config<int>("ENC4_FILTCNT")
                    .Prompt("Number of input samples that filter will compare")
                    .Default(0);

                Enc4Mod = this.Config<bool>("ENC4_MOD")
                    .Prompt("Enable modulo counting")
                    .Default(false);

                if (Enc4Mod.Value)
                {
                    Enc4Modulus = this.Config<Hex>("ENC4_MODULUS")
                        .Prompt("Modulus to wrap around")
                        .Default(static () => RuleValue.From("0xffffffff"));
                }

                Enc4Hip = this.Config<bool>("ENC4_HIP")
                    .Prompt("HOME signal initializes position counter")
                    .Default(false);

                if (Enc4Hip.Value)
                {
                    Enc4Hne = this.Config<bool>("ENC4_HNE")
                        .Prompt("Initialize on negedge of HOME")
                        .Default(false);
                }

                Enc4Xie = this.Config<bool>("ENC4_XIE")
                    .Prompt("INDEX signal position capture")
                    .Default(false);

                Enc4Xip = this.Config<bool>("ENC4_XIP")
                    .Prompt("INDEX signal initializes position counter")
                    .Default(false);

                if (Enc4Xip.Value)
                {
                    Enc4Xne = this.Config<bool>("ENC4_XNE")
                        .Prompt("Initialize on negedge of INDEX")
                        .Default(false);
                }

                if (Symbols.DebugSensors.Value)
                {
                    Enc4TstDir = this.Config<bool>("ENC4_TST_DIR")
                        .Prompt("Generate negative test counter advances")
                        .Default(false);

                    Enc4TstPer = this.Config<int>("ENC4_TST_PER")
                        .Prompt("Period of test pulses in clock cycles")
                        .Default(31);
                }
            }
        }
    }
}

internal sealed class ImxrtIMxRtHeapConfigurationMenu : Menu
{
    public Config<bool> ImxrtOcramHeap { get; private set; } = null!;
    public Config<bool> ImxrtDtcmHeap { get; private set; } = null!;
    public Config<int> ImxrtDtcmHeapSize { get; private set; } = null!;
    public Config<bool> ImxrtBootloaderHeap { get; private set; } = null!;
    public Config<bool> ImxrtSdramHeap { get; private set; } = null!;
    public Config<Hex> ImxrtSdramHeapoffset { get; private set; } = null!;
    public Config<bool> ImxrtSramHeap { get; private set; } = null!;
    public Config<Hex> ImxrtSramHeapoffset { get; private set; } = null!;

    internal ImxrtIMxRtHeapConfigurationMenu() : base("i.MX RT Heap Configuration")
    {
        if (!Symbols.ImxrtOcramPrimary.Value)
        {
            ImxrtOcramHeap = this.Config<bool>("IMXRT_OCRAM_HEAP")
                .Prompt("Add OCRAM to heap")
                .Help("Select to add the entire OCRAM to the heap");
        }

        if (Symbols.ImxrtDtcm.Raw > RuleValue.From("0"))
        {
            ImxrtDtcmHeap = this.Config<bool>("IMXRT_DTCM_HEAP")
                .Prompt("Add DTCM to heap")
                .Help("Select to add the DTCM to the heap");
        }

        if (ImxrtDtcmHeap.Value)
        {
            ImxrtDtcmHeapSize = this.Config<int>("IMXRT_DTCM_HEAP_SIZE")
                .Prompt("DTCM heap Size in K")
                .Default(static () => Symbols.ImxrtDtcm.Raw)
                .Help("By default, the full configured DTCM region is assigned to the heap for\ndynamic allocation. In scenarios requiring deterministic memory regions\nfor static buffers or control structures, you can reduce the heap\nallocation to reserve part of DTCM for manual/static use.");
        }

        if (Symbols.BootRunfromisram.Value)
        {
            ImxrtBootloaderHeap = this.Config<bool>("IMXRT_BOOTLOADER_HEAP")
                .Prompt("Add ROM bootloader 40Kib RAM to heap")
                .Default(static () => Symbols.False.Raw)
                .Help("Select to add the memory used by the ROM bootloader to heap");
        }

        if (Symbols.ImxrtSemcSdram.Value && !Symbols.ImxrtSdramPrimary.Value)
        {
            ImxrtSdramHeap = this.Config<bool>("IMXRT_SDRAM_HEAP")
                .Prompt("Add SDRAM to heap")
                .Help("Add a region of SDRAM to the heap.  A region of SDRAM will be added\nto the heap that starts at (CONFIG_IMXRT_SDRAM_START +\nCONFIG_IMXRT_SDRAM_HEAPOFFSET) and extends up to\n(CONFIG_IMXRT_SDRAM_START + CONFIG_IMXRT_SDRAM_SIZE).  Note that the\nSTART is the actual start of SDRAM but SIZE is not necessarily the\nactual SIZE.");
        }

        if (ImxrtSdramHeap.Value)
        {
            ImxrtSdramHeapoffset = this.Config<Hex>("IMXRT_SDRAM_HEAPOFFSET")
                .Prompt("SDRAM heap offset")
                .Default(static () => RuleValue.From("0x0"))
                .Help("Used to reserve memory at the beginning of SDRAM for, as an example,\na framebuffer.");
        }

        if (Symbols.ImxrtSemcSram.Value && !Symbols.ImxrtSramPrimary.Value)
        {
            ImxrtSramHeap = this.Config<bool>("IMXRT_SRAM_HEAP")
                .Prompt("Add SRAM to heap")
                .Help("Add a region of SRAM to the heap.  A region of SDRAM will be added\nto the heap that starts at (CONFIG_IMXRT_SRAM_START +\nCONFIG_IMXRT_SRAM_HEAPOFFSET) and extends up to\n(CONFIG_IMXRT_SRAM_START + CONFIG_IMXRT_SRAM_SIZE).  Note that the\nSTART is the actual start of SRAM but SIZE is not necessarily the\nactual SIZE.");
        }

        if (ImxrtSramHeap.Value)
        {
            ImxrtSramHeapoffset = this.Config<Hex>("IMXRT_SRAM_HEAPOFFSET")
                .Prompt("SRAM heap offset")
                .Default(static () => RuleValue.From("0x0"))
                .Help("Used to reserve memory at the beginning of SRAM for, as an example,\na framebuffer.");
        }
    }
}
