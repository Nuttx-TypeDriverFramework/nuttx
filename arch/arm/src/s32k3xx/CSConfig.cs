using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Arch.Arm.Src.S32k3xx;

internal sealed class S32k3xxMenu : Menu
{
    public enum S32k3xxChipSelection { S32k314, S32k324, S32k344 }
    public Choice<S32k3xxChipSelection> SelectedS32k3xxChipSelection { get; private set; } = null!;
    public Config<bool> ArchFamilyS32k3x2 { get; private set; } = null!;
    public Config<bool> ArchFamilyS32k3x4 { get; private set; } = null!;
    public Config<bool> ArchFamilyS32k3x8 { get; private set; } = null!;
    public Config<bool> ArchFamilyS32k3xxBase { get; private set; } = null!;
    public Config<bool> S32k3xxHaveEmios2 { get; private set; } = null!;
    public Config<bool> S32k3xxHaveEnet { get; private set; } = null!;
    public Config<bool> S32k3xxNeedsMpu { get; private set; } = null!;
    public Config<bool> S32k3xxHaveFlexcan3 { get; private set; } = null!;
    public Config<bool> S32k3xxHaveFlexcan4 { get; private set; } = null!;
    public Config<bool> S32k3xxHaveFlexcan5 { get; private set; } = null!;
    public Config<bool> S32k3xxHaveFlexcan6 { get; private set; } = null!;
    public Config<bool> S32k3xxHaveFlexcan7 { get; private set; } = null!;
    public Config<bool> S32k3xxHaveI3c0 { get; private set; } = null!;
    public Config<bool> S32k3xxHaveLpspi4 { get; private set; } = null!;
    public Config<bool> S32k3xxHaveLpspi5 { get; private set; } = null!;
    public Config<bool> S32k3xxHaveLpuart4 { get; private set; } = null!;
    public Config<bool> S32k3xxHaveLpuart5 { get; private set; } = null!;
    public Config<bool> S32k3xxHaveLpuart6 { get; private set; } = null!;
    public Config<bool> S32k3xxHaveLpuart7 { get; private set; } = null!;
    public Config<bool> S32k3xxHaveLpuart8 { get; private set; } = null!;
    public Config<bool> S32k3xxHaveLpuart9 { get; private set; } = null!;
    public Config<bool> S32k3xxHaveLpuart10 { get; private set; } = null!;
    public Config<bool> S32k3xxHaveLpuart11 { get; private set; } = null!;
    public Config<bool> S32k3xxHaveLpuart12 { get; private set; } = null!;
    public Config<bool> S32k3xxHaveLpuart13 { get; private set; } = null!;
    public Config<bool> S32k3xxHaveLpuart14 { get; private set; } = null!;
    public Config<bool> S32k3xxHaveLpuart15 { get; private set; } = null!;
    public Config<bool> S32k3xxHaveQspi { get; private set; } = null!;
    public Config<bool> S32k3xxHaveSai0 { get; private set; } = null!;
    public Config<bool> S32k3xxHaveSai1 { get; private set; } = null!;
    public Config<bool> S32k3xxHaveSdhc { get; private set; } = null!;
    public S32k3xxHeapConfigurationMenu HeapConfiguration { get; private set; } = null!;
    public Config<bool> S32k3xxEmios { get; private set; } = null!;
    public Config<bool> S32k3xxFlexcan { get; private set; } = null!;
    public Config<bool> S32k3xxLpi2c { get; private set; } = null!;
    public Config<bool> S32k3xxLpspi { get; private set; } = null!;
    public Config<bool> S32k3xxLpuart { get; private set; } = null!;
    public S32k3xxPeripheralSelectionMenu PeripheralSelection { get; private set; } = null!;
    public S32k3xxEMIOSPwmConfigurationMenu EMIOSPwmConfiguration { get; private set; } = null!;
    public Config<bool> S32k3xxSwtDisable { get; private set; } = null!;
    public S32k3xxGpioInterruptConfigurationMenu GpioInterruptConfiguration { get; private set; } = null!;
    public S32k3xxEDMAConfigurationMenu EDMAConfiguration { get; private set; } = null!;
    public S32k3xxLpspiConfigurationMenu LpspiConfiguration { get; private set; } = null!;
    public S32k3xxLpi2cConfigurationMenu Lpi2cConfiguration { get; private set; } = null!;
    public S32k3xxLpuartConfigurationMenu LpuartConfiguration { get; private set; } = null!;
    public S32k3xxEthernetConfigurationMenu EthernetConfiguration { get; private set; } = null!;
    public S32k3xxFlexCAN0ConfigurationMenu FlexCAN0Configuration { get; private set; } = null!;
    public S32k3xxFlexCAN1ConfigurationMenu FlexCAN1Configuration { get; private set; } = null!;
    public S32k3xxFlexCAN2ConfigurationMenu FlexCAN2Configuration { get; private set; } = null!;
    public S32k3xxFlexCAN3ConfigurationMenu FlexCAN3Configuration { get; private set; } = null!;
    public S32k3xxFlexCAN4ConfigurationMenu FlexCAN4Configuration { get; private set; } = null!;
    public S32k3xxFlexCAN5ConfigurationMenu FlexCAN5Configuration { get; private set; } = null!;
    public S32k3xxFlexCAN6ConfigurationMenu FlexCAN6Configuration { get; private set; } = null!;
    public S32k3xxFlexCAN7ConfigurationMenu FlexCAN7Configuration { get; private set; } = null!;
    public S32k3xxQspiConfigurationMenu QspiConfiguration { get; private set; } = null!;
    public S32k3xxFs26ConfigurationMenu Fs26Configuration { get; private set; } = null!;
    public S32k3xxProgmemDataFlashConfigurationMenu ProgmemDataFlashConfiguration { get; private set; } = null!;

    internal S32k3xxMenu()
    {
        if (Symbols.ArchChipS32k3xx.Value)
        {
            SelectedS32k3xxChipSelection = this.Choice<S32k3xxChipSelection>(choice =>
            {
                choice.Prompt("S32K3XX Chip Selection");
                choice.Default(S32k3xxChipSelection.S32k344);

                choice.Option(S32k3xxChipSelection.S32k314, "ARCH_CHIP_S32K314", "S32K314")
                    .Help("Single Cortex-M7 @ 160 MHz, 4 MB Flash, 512 KB SRAM");
                if (choice.Is(S32k3xxChipSelection.S32k314))
                {
                    Symbols.ArchFamilyS32k3x4.Value = true;
                }

                choice.Option(S32k3xxChipSelection.S32k324, "ARCH_CHIP_S32K324", "S32K324")
                    .Help("Dual Cortex-M7 @ 160 MHz, 4 MB Flash, 512 KB SRAM");
                if (choice.Is(S32k3xxChipSelection.S32k324))
                {
                    Symbols.ArchFamilyS32k3x4.Value = true;
                }

                choice.Option(S32k3xxChipSelection.S32k344, "ARCH_CHIP_S32K344", "S32K344")
                    .Help("Lock-Step Cortex-M7 @ 160 MHz, 4 MB Flash, 512 KB SRAM");
                if (choice.Is(S32k3xxChipSelection.S32k344))
                {
                    Symbols.ArchFamilyS32k3x4.Value = true;
                }
            });

            ArchFamilyS32k3x2 = this.Config<bool>("ARCH_FAMILY_S32K3X2");
            if (Symbols.ArchFamilyS32k3x2.Value)
            {
                Symbols.ArchFamilyS32k3xxBase.Value = true;
                Symbols.S32k3xxHaveFlexcan3.Value = true;
                Symbols.S32k3xxHaveI3c0.Value = true;
            }

            ArchFamilyS32k3x4 = this.Config<bool>("ARCH_FAMILY_S32K3X4");
            if (Symbols.ArchFamilyS32k3x4.Value)
            {
                Symbols.ArchFamilyS32k3xxBase.Value = true;
                Symbols.S32k3xxHaveEmios2.Value = true;
                Symbols.S32k3xxHaveEnet.Value = true;
                Symbols.S32k3xxHaveFlexcan3.Value = true;
                Symbols.S32k3xxHaveFlexcan4.Value = true;
                Symbols.S32k3xxHaveFlexcan5.Value = true;
                Symbols.S32k3xxHaveLpspi4.Value = true;
                Symbols.S32k3xxHaveLpspi5.Value = true;
                Symbols.S32k3xxHaveLpuart4.Value = true;
                Symbols.S32k3xxHaveLpuart5.Value = true;
                Symbols.S32k3xxHaveLpuart6.Value = true;
                Symbols.S32k3xxHaveLpuart7.Value = true;
                Symbols.S32k3xxHaveLpuart8.Value = true;
                Symbols.S32k3xxHaveLpuart9.Value = true;
                Symbols.S32k3xxHaveLpuart10.Value = true;
                Symbols.S32k3xxHaveLpuart11.Value = true;
                Symbols.S32k3xxHaveLpuart12.Value = true;
                Symbols.S32k3xxHaveLpuart13.Value = true;
                Symbols.S32k3xxHaveLpuart14.Value = true;
                Symbols.S32k3xxHaveLpuart15.Value = true;
                Symbols.S32k3xxHaveQspi.Value = true;
                Symbols.S32k3xxHaveSai0.Value = true;
                Symbols.S32k3xxHaveSai1.Value = true;
            }

            ArchFamilyS32k3x8 = this.Config<bool>("ARCH_FAMILY_S32K3X8");
            if (Symbols.ArchFamilyS32k3x8.Value)
            {
                Symbols.ArchFamilyS32k3xxBase.Value = true;
                Symbols.S32k3xxHaveEmios2.Value = true;
                Symbols.S32k3xxHaveEnet.Value = true;
                Symbols.S32k3xxHaveFlexcan3.Value = true;
                Symbols.S32k3xxHaveFlexcan4.Value = true;
                Symbols.S32k3xxHaveFlexcan5.Value = true;
                Symbols.S32k3xxHaveFlexcan6.Value = true;
                Symbols.S32k3xxHaveFlexcan7.Value = true;
                Symbols.S32k3xxHaveI3c0.Value = true;
                Symbols.S32k3xxHaveLpspi4.Value = true;
                Symbols.S32k3xxHaveLpspi5.Value = true;
                Symbols.S32k3xxHaveLpuart4.Value = true;
                Symbols.S32k3xxHaveLpuart5.Value = true;
                Symbols.S32k3xxHaveLpuart6.Value = true;
                Symbols.S32k3xxHaveLpuart7.Value = true;
                Symbols.S32k3xxHaveLpuart8.Value = true;
                Symbols.S32k3xxHaveLpuart9.Value = true;
                Symbols.S32k3xxHaveLpuart10.Value = true;
                Symbols.S32k3xxHaveLpuart11.Value = true;
                Symbols.S32k3xxHaveLpuart12.Value = true;
                Symbols.S32k3xxHaveLpuart13.Value = true;
                Symbols.S32k3xxHaveLpuart14.Value = true;
                Symbols.S32k3xxHaveLpuart15.Value = true;
                Symbols.S32k3xxHaveQspi.Value = true;
                Symbols.S32k3xxHaveSai0.Value = true;
                Symbols.S32k3xxHaveSai1.Value = true;
                Symbols.S32k3XX_HAVE_SDHC.Raw = "y";
            }

            ArchFamilyS32k3xxBase = this.Config<bool>("ARCH_FAMILY_S32K3XX_BASE");
            if (Symbols.ArchFamilyS32k3xxBase.Value)
            {
                Symbols.ArchCortexm7.Value = true;
                Symbols.ArchHaveFpu.Value = true;
                Symbols.ArchHaveFetchadd.Value = true;
                Symbols.Armv7mHaveIcache.Value = true;
                Symbols.Armv7mHaveDcache.Value = true;
                Symbols.Armv7mHaveItcm.Value = true;
                Symbols.Armv7mHaveDtcm.Value = true;
            }

            S32k3xxHaveEmios2 = this.Config<bool>("S32K3XX_HAVE_EMIOS2")
                .Default(false);

            S32k3xxHaveEnet = this.Config<bool>("S32K3XX_HAVE_ENET")
                .Default(false);
            if (Symbols.S32k3xxHaveEnet.Value)
            {
                Symbols.ArchHavePhy.Value = true;
                Symbols.ArchPhyPolled.Value = true;
                Symbols.ArchHaveNetdevStatistics.Value = true;
            }

            if (Symbols.Armv7mDcache.Value)
            {
                S32k3xxNeedsMpu = this.Config<bool>("S32K3XX_NEEDS_MPU")
                    .Default(true);
                if (Symbols.S32k3xxNeedsMpu.Value)
                {
                    Symbols.ArmMpu.Value = true;
                }
            }

            S32k3xxHaveFlexcan3 = this.Config<bool>("S32K3XX_HAVE_FLEXCAN3")
                .Default(false);

            S32k3xxHaveFlexcan4 = this.Config<bool>("S32K3XX_HAVE_FLEXCAN4")
                .Default(false);

            S32k3xxHaveFlexcan5 = this.Config<bool>("S32K3XX_HAVE_FLEXCAN5")
                .Default(false);

            S32k3xxHaveFlexcan6 = this.Config<bool>("S32K3XX_HAVE_FLEXCAN6")
                .Default(false);

            S32k3xxHaveFlexcan7 = this.Config<bool>("S32K3XX_HAVE_FLEXCAN7")
                .Default(false);

            S32k3xxHaveI3c0 = this.Config<bool>("S32K3XX_HAVE_I3C0")
                .Default(false);

            S32k3xxHaveLpspi4 = this.Config<bool>("S32K3XX_HAVE_LPSPI4")
                .Default(false);

            S32k3xxHaveLpspi5 = this.Config<bool>("S32K3XX_HAVE_LPSPI5")
                .Default(false);

            S32k3xxHaveLpuart4 = this.Config<bool>("S32K3XX_HAVE_LPUART4")
                .Default(false);

            S32k3xxHaveLpuart5 = this.Config<bool>("S32K3XX_HAVE_LPUART5")
                .Default(false);

            S32k3xxHaveLpuart6 = this.Config<bool>("S32K3XX_HAVE_LPUART6")
                .Default(false);

            S32k3xxHaveLpuart7 = this.Config<bool>("S32K3XX_HAVE_LPUART7")
                .Default(false);

            S32k3xxHaveLpuart8 = this.Config<bool>("S32K3XX_HAVE_LPUART8")
                .Default(false);

            S32k3xxHaveLpuart9 = this.Config<bool>("S32K3XX_HAVE_LPUART9")
                .Default(false);

            S32k3xxHaveLpuart10 = this.Config<bool>("S32K3XX_HAVE_LPUART10")
                .Default(false);

            S32k3xxHaveLpuart11 = this.Config<bool>("S32K3XX_HAVE_LPUART11")
                .Default(false);

            S32k3xxHaveLpuart12 = this.Config<bool>("S32K3XX_HAVE_LPUART12")
                .Default(false);

            S32k3xxHaveLpuart13 = this.Config<bool>("S32K3XX_HAVE_LPUART13")
                .Default(false);

            S32k3xxHaveLpuart14 = this.Config<bool>("S32K3XX_HAVE_LPUART14")
                .Default(false);

            S32k3xxHaveLpuart15 = this.Config<bool>("S32K3XX_HAVE_LPUART15")
                .Default(false);

            S32k3xxHaveQspi = this.Config<bool>("S32K3XX_HAVE_QSPI")
                .Default(false);

            S32k3xxHaveSai0 = this.Config<bool>("S32K3XX_HAVE_SAI0")
                .Default(false);

            S32k3xxHaveSai1 = this.Config<bool>("S32K3XX_HAVE_SAI1")
                .Default(false);

            S32k3xxHaveSdhc = this.Config<bool>("S32K3XX_HAVE_SDHC")
                .Default(false);
            if (Symbols.S32K3XX_HAVE_SDHC.Value)
            {
                Symbols.ArchHaveSdio.Value = true;
            }

            HeapConfiguration = this.Add(new S32k3xxHeapConfigurationMenu());

            S32k3xxEmios = this.Config<bool>("S32K3XX_EMIOS")
                .Default(false);

            S32k3xxFlexcan = this.Config<bool>("S32K3XX_FLEXCAN")
                .Default(false);
            if (Symbols.S32k3xxFlexcan.Value)
            {
                Symbols.NetCanHaveCanfd.Value = true;
                Symbols.NetCanHaveTxDeadline.Value = true;
            }

            S32k3xxLpi2c = this.Config<bool>("S32K3XX_LPI2C")
                .Default(false);

            S32k3xxLpspi = this.Config<bool>("S32K3XX_LPSPI")
                .Default(false);
            if (Symbols.S32k3xxLpspi.Value)
            {
                Symbols.Spi.Value = true;
            }

            S32k3xxLpuart = this.Config<bool>("S32K3XX_LPUART")
                .Default(false);
            if (Symbols.S32k3xxLpuart.Value)
            {
                Symbols.ArchHaveSerialTermios.Value = true;
            }

            PeripheralSelection = this.Add(new S32k3xxPeripheralSelectionMenu());

            if (Symbols.S32k3xxFtm.Raw)
            {
                EMIOSPwmConfiguration = this.Add(new S32k3xxEMIOSPwmConfigurationMenu());
            }

            S32k3xxSwtDisable = this.Config<bool>("S32K3XX_SWT_DISABLE")
                .Prompt("Disable software watchdog timer on reset")
                .Default(true);

            GpioInterruptConfiguration = this.Add(new S32k3xxGpioInterruptConfigurationMenu());

            if (Symbols.S32k3xxEdma.Value)
            {
                EDMAConfiguration = this.Add(new S32k3xxEDMAConfigurationMenu());
            }

            if (S32k3xxLpspi.Value)
            {
                LpspiConfiguration = this.Add(new S32k3xxLpspiConfigurationMenu());
            }

            if (S32k3xxLpi2c.Value)
            {
                Lpi2cConfiguration = this.Add(new S32k3xxLpi2cConfigurationMenu());
            }

            if (S32k3xxLpuart.Value)
            {
                LpuartConfiguration = this.Add(new S32k3xxLpuartConfigurationMenu());
            }

            if (Symbols.S32k3xxEnet.Value)
            {
                EthernetConfiguration = this.Add(new S32k3xxEthernetConfigurationMenu());
            }

            if (Symbols.S32k3xxFlexcan0.Value)
            {
                FlexCAN0Configuration = this.Add(new S32k3xxFlexCAN0ConfigurationMenu());
            }

            if (Symbols.S32k3xxFlexcan1.Value)
            {
                FlexCAN1Configuration = this.Add(new S32k3xxFlexCAN1ConfigurationMenu());
            }

            if (Symbols.S32k3xxFlexcan2.Value)
            {
                FlexCAN2Configuration = this.Add(new S32k3xxFlexCAN2ConfigurationMenu());
            }

            if (Symbols.S32k3xxFlexcan3.Value)
            {
                FlexCAN3Configuration = this.Add(new S32k3xxFlexCAN3ConfigurationMenu());
            }

            if (Symbols.S32k3xxFlexcan4.Value)
            {
                FlexCAN4Configuration = this.Add(new S32k3xxFlexCAN4ConfigurationMenu());
            }

            if (Symbols.S32k3xxFlexcan5.Value)
            {
                FlexCAN5Configuration = this.Add(new S32k3xxFlexCAN5ConfigurationMenu());
            }

            if (Symbols.S32k3xxFlexcan6.Value)
            {
                FlexCAN6Configuration = this.Add(new S32k3xxFlexCAN6ConfigurationMenu());
            }

            if (Symbols.S32k3xxFlexcan7.Value)
            {
                FlexCAN7Configuration = this.Add(new S32k3xxFlexCAN7ConfigurationMenu());
            }

            if (Symbols.S32k3xxQspi.Value)
            {
                QspiConfiguration = this.Add(new S32k3xxQspiConfigurationMenu());
            }

            if (Symbols.S32k3xxFs26.Value)
            {
                Fs26Configuration = this.Add(new S32k3xxFs26ConfigurationMenu());
            }

            if (Symbols.S32k3xxProgmem.Value)
            {
                ProgmemDataFlashConfiguration = this.Add(new S32k3xxProgmemDataFlashConfigurationMenu());
            }
        }
    }
}

internal sealed class S32k3xxHeapConfigurationMenu : Menu
{
    public Config<bool> S32k3xxDtcmHeap { get; private set; } = null!;

    internal S32k3xxHeapConfigurationMenu() : base("S32K3XX Heap Configuration")
    {
        S32k3xxDtcmHeap = this.Config<bool>("S32K3XX_DTCM_HEAP")
            .Prompt("Add DTCM to heap")
            .Help("Select to add the entire DTCM to the heap");
    }
}

internal sealed class S32k3xxPeripheralSelectionMenu : Menu
{
    public Config<bool> S32k3xxEdma { get; private set; } = null!;
    public S32k3xxEMIOSMenu EMIOS { get; private set; } = null!;
    public Config<bool> S32k3xxEnet { get; private set; } = null!;
    public Config<bool> S32k3xxQspi { get; private set; } = null!;
    public S32k3xxFlexCANMenu FlexCAN { get; private set; } = null!;
    public S32k3xxLpi2cMenu Lpi2c { get; private set; } = null!;
    public S32k3xxLpspiMenu Lpspi { get; private set; } = null!;
    public S32k3xxLpuartMenu Lpuart { get; private set; } = null!;
    public Config<bool> S32k3xxRtc { get; private set; } = null!;
    public Config<bool> S32k3xxFs26 { get; private set; } = null!;
    public Config<bool> S32k3xxProgmem { get; private set; } = null!;

    internal S32k3xxPeripheralSelectionMenu() : base("S32K3XX Peripheral Selection")
    {
        S32k3xxEdma = this.Config<bool>("S32K3XX_EDMA")
            .Prompt("eDMA")
            .Default(false)
            .Help("Support DMA");
        if (Symbols.S32k3xxEdma.Value)
        {
            Symbols.ArchDma.Value = true;
        }

        EMIOS = this.Add(new S32k3xxEMIOSMenu());

        if (Symbols.S32k3xxHaveEnet.Value)
        {
            S32k3xxEnet = this.Config<bool>("S32K3XX_ENET")
                .Prompt("Ethernet")
                .Default(false);
        }

        if (Symbols.S32k3xxHaveQspi.Value)
        {
            S32k3xxQspi = this.Config<bool>("S32K3XX_QSPI")
                .Prompt("QSPI Flash")
                .Default(false);
            if (Symbols.S32k3xxQspi.Value)
            {
                Symbols.ArchUseMpu.Value = true;
            }
        }

        FlexCAN = this.Add(new S32k3xxFlexCANMenu());

        Lpi2c = this.Add(new S32k3xxLpi2cMenu());

        Lpspi = this.Add(new S32k3xxLpspiMenu());

        Lpuart = this.Add(new S32k3xxLpuartMenu());

        S32k3xxRtc = this.Config<bool>("S32K3XX_RTC")
            .Prompt("RTC")
            .Default(false);

        S32k3xxFs26 = this.Config<bool>("S32K3XX_FS26")
            .Prompt("FS26 SBC Disable watchdog")
            .Default(false)
            .Help("Disables the FS26 watchdog so that the S32K3XX MCU does not get reset.\nEngineering development purpose only, not for use in production.\nPlease refer to the FS26 Datasheet.");

        S32k3xxProgmem = this.Config<bool>("S32K3XX_PROGMEM")
            .Prompt("PROGMEM")
            .Default(false)
            .Help("Use the Data Flash data memory as a\nMemory-Technology-Device (MTD).");
        if (Symbols.S32k3xxProgmem.Value)
        {
            Symbols.ArchHaveProgmem.Value = true;
        }
    }
}

internal sealed class S32k3xxEMIOSPwmConfigurationMenu : Menu
{
    public Config<bool> S32k3xxEmios0Ch0Pwm { get; private set; } = null!;
    public Config<bool> S32k3xxEmios0Ch1Pwm { get; private set; } = null!;
    public Config<bool> S32k3xxEmios0Ch2Pwm { get; private set; } = null!;
    public Config<bool> S32k3xxEmios0Ch3Pwm { get; private set; } = null!;
    public Config<bool> S32k3xxEmios0Ch4Pwm { get; private set; } = null!;
    public Config<bool> S32k3xxEmios0Ch5Pwm { get; private set; } = null!;
    public Config<bool> S32k3xxEmios0Ch6Pwm { get; private set; } = null!;
    public Config<bool> S32k3xxEmios0Ch7Pwm { get; private set; } = null!;
    public Config<bool> S32k3xxEmios0Ch8Pwm { get; private set; } = null!;
    public Config<bool> S32k3xxEmios0Ch9Pwm { get; private set; } = null!;
    public Config<bool> S32k3xxEmios0Ch10Pwm { get; private set; } = null!;
    public Config<bool> S32k3xxEmios0Ch11Pwm { get; private set; } = null!;
    public Config<bool> S32k3xxEmios0Ch12Pwm { get; private set; } = null!;
    public Config<bool> S32k3xxEmios0Ch13Pwm { get; private set; } = null!;
    public Config<bool> S32k3xxEmios0Ch14Pwm { get; private set; } = null!;
    public Config<bool> S32k3xxEmios0Ch15Pwm { get; private set; } = null!;
    public Config<bool> S32k3xxEmios0Ch16Pwm { get; private set; } = null!;
    public Config<bool> S32k3xxEmios0Ch17Pwm { get; private set; } = null!;
    public Config<bool> S32k3xxEmios0Ch18Pwm { get; private set; } = null!;
    public Config<bool> S32k3xxEmios0Ch19Pwm { get; private set; } = null!;
    public Config<bool> S32k3xxEmios0Ch20Pwm { get; private set; } = null!;
    public Config<bool> S32k3xxEmios0Ch21Pwm { get; private set; } = null!;
    public Config<bool> S32k3xxEmios0Ch22Pwm { get; private set; } = null!;
    public Config<bool> S32k3xxEmios0Ch23Pwm { get; private set; } = null!;
    public Config<bool> S32k3xxEmios1Ch0Pwm { get; private set; } = null!;
    public Config<bool> S32k3xxEmios1Ch1Pwm { get; private set; } = null!;
    public Config<bool> S32k3xxEmios1Ch2Pwm { get; private set; } = null!;
    public Config<bool> S32k3xxEmios1Ch3Pwm { get; private set; } = null!;
    public Config<bool> S32k3xxEmios1Ch4Pwm { get; private set; } = null!;
    public Config<bool> S32k3xxEmios1Ch5Pwm { get; private set; } = null!;
    public Config<bool> S32k3xxEmios1Ch6Pwm { get; private set; } = null!;
    public Config<bool> S32k3xxEmios1Ch7Pwm { get; private set; } = null!;
    public Config<bool> S32k3xxEmios1Ch8Pwm { get; private set; } = null!;
    public Config<bool> S32k3xxEmios1Ch9Pwm { get; private set; } = null!;
    public Config<bool> S32k3xxEmios1Ch10Pwm { get; private set; } = null!;
    public Config<bool> S32k3xxEmios1Ch11Pwm { get; private set; } = null!;
    public Config<bool> S32k3xxEmios1Ch12Pwm { get; private set; } = null!;
    public Config<bool> S32k3xxEmios1Ch13Pwm { get; private set; } = null!;
    public Config<bool> S32k3xxEmios1Ch14Pwm { get; private set; } = null!;
    public Config<bool> S32k3xxEmios1Ch15Pwm { get; private set; } = null!;
    public Config<bool> S32k3xxEmios1Ch16Pwm { get; private set; } = null!;
    public Config<bool> S32k3xxEmios1Ch17Pwm { get; private set; } = null!;
    public Config<bool> S32k3xxEmios1Ch18Pwm { get; private set; } = null!;
    public Config<bool> S32k3xxEmios1Ch19Pwm { get; private set; } = null!;
    public Config<bool> S32k3xxEmios1Ch20Pwm { get; private set; } = null!;
    public Config<bool> S32k3xxEmios1Ch21Pwm { get; private set; } = null!;
    public Config<bool> S32k3xxEmios1Ch22Pwm { get; private set; } = null!;
    public Config<bool> S32k3xxEmios1Ch23Pwm { get; private set; } = null!;
    public Config<bool> S32k3xxEmios2Ch0Pwm { get; private set; } = null!;
    public Config<bool> S32k3xxEmios2Ch1Pwm { get; private set; } = null!;
    public Config<bool> S32k3xxEmios2Ch2Pwm { get; private set; } = null!;
    public Config<bool> S32k3xxEmios2Ch3Pwm { get; private set; } = null!;
    public Config<bool> S32k3xxEmios2Ch4Pwm { get; private set; } = null!;
    public Config<bool> S32k3xxEmios2Ch5Pwm { get; private set; } = null!;
    public Config<bool> S32k3xxEmios2Ch6Pwm { get; private set; } = null!;
    public Config<bool> S32k3xxEmios2Ch7Pwm { get; private set; } = null!;
    public Config<bool> S32k3xxEmios2Ch8Pwm { get; private set; } = null!;
    public Config<bool> S32k3xxEmios2Ch9Pwm { get; private set; } = null!;
    public Config<bool> S32k3xxEmios2Ch10Pwm { get; private set; } = null!;
    public Config<bool> S32k3xxEmios2Ch11Pwm { get; private set; } = null!;
    public Config<bool> S32k3xxEmios2Ch12Pwm { get; private set; } = null!;
    public Config<bool> S32k3xxEmios2Ch13Pwm { get; private set; } = null!;
    public Config<bool> S32k3xxEmios2Ch14Pwm { get; private set; } = null!;
    public Config<bool> S32k3xxEmios2Ch15Pwm { get; private set; } = null!;
    public Config<bool> S32k3xxEmios2Ch16Pwm { get; private set; } = null!;
    public Config<bool> S32k3xxEmios2Ch17Pwm { get; private set; } = null!;
    public Config<bool> S32k3xxEmios2Ch18Pwm { get; private set; } = null!;
    public Config<bool> S32k3xxEmios2Ch19Pwm { get; private set; } = null!;
    public Config<bool> S32k3xxEmios2Ch20Pwm { get; private set; } = null!;
    public Config<bool> S32k3xxEmios2Ch21Pwm { get; private set; } = null!;
    public Config<bool> S32k3xxEmios2Ch22Pwm { get; private set; } = null!;
    public Config<bool> S32k3xxEmios2Ch23Pwm { get; private set; } = null!;

    internal S32k3xxEMIOSPwmConfigurationMenu() : base("S32K3XX eMIOS PWM Configuration")
    {
        if (Symbols.S32k3xxEmios0.Value)
        {
            S32k3xxEmios0Ch0Pwm = this.Config<bool>("S32K3XX_EMIOS0_CH0_PWM")
                .Prompt("eMIOS0 Channel 0 PWM")
                .Default(false);
        }

        if (Symbols.S32k3xxEmios0.Value)
        {
            S32k3xxEmios0Ch1Pwm = this.Config<bool>("S32K3XX_EMIOS0_CH1_PWM")
                .Prompt("eMIOS0 Channel 1 PWM")
                .Default(false);
        }

        if (Symbols.S32k3xxEmios0.Value)
        {
            S32k3xxEmios0Ch2Pwm = this.Config<bool>("S32K3XX_EMIOS0_CH2_PWM")
                .Prompt("eMIOS0 Channel 2 PWM")
                .Default(false);
        }

        if (Symbols.S32k3xxEmios0.Value)
        {
            S32k3xxEmios0Ch3Pwm = this.Config<bool>("S32K3XX_EMIOS0_CH3_PWM")
                .Prompt("eMIOS0 Channel 3 PWM")
                .Default(false);
        }

        if (Symbols.S32k3xxEmios0.Value)
        {
            S32k3xxEmios0Ch4Pwm = this.Config<bool>("S32K3XX_EMIOS0_CH4_PWM")
                .Prompt("eMIOS0 Channel 4 PWM")
                .Default(false);
        }

        if (Symbols.S32k3xxEmios0.Value)
        {
            S32k3xxEmios0Ch5Pwm = this.Config<bool>("S32K3XX_EMIOS0_CH5_PWM")
                .Prompt("eMIOS0 Channel 5 PWM")
                .Default(false);
        }

        if (Symbols.S32k3xxEmios0.Value)
        {
            S32k3xxEmios0Ch6Pwm = this.Config<bool>("S32K3XX_EMIOS0_CH6_PWM")
                .Prompt("eMIOS0 Channel 6 PWM")
                .Default(false);
        }

        if (Symbols.S32k3xxEmios0.Value)
        {
            S32k3xxEmios0Ch7Pwm = this.Config<bool>("S32K3XX_EMIOS0_CH7_PWM")
                .Prompt("eMIOS0 Channel 7 PWM")
                .Default(false);
        }

        if (Symbols.S32k3xxEmios0.Value)
        {
            S32k3xxEmios0Ch8Pwm = this.Config<bool>("S32K3XX_EMIOS0_CH8_PWM")
                .Prompt("eMIOS0 Channel 8 PWM")
                .Default(false);
        }

        if (Symbols.S32k3xxEmios0.Value)
        {
            S32k3xxEmios0Ch9Pwm = this.Config<bool>("S32K3XX_EMIOS0_CH9_PWM")
                .Prompt("eMIOS0 Channel 9 PWM")
                .Default(false);
        }

        if (Symbols.S32k3xxEmios0.Value)
        {
            S32k3xxEmios0Ch10Pwm = this.Config<bool>("S32K3XX_EMIOS0_CH10_PWM")
                .Prompt("eMIOS0 Channel 10 PWM")
                .Default(false);
        }

        if (Symbols.S32k3xxEmios0.Value)
        {
            S32k3xxEmios0Ch11Pwm = this.Config<bool>("S32K3XX_EMIOS0_CH11_PWM")
                .Prompt("eMIOS0 Channel 11 PWM")
                .Default(false);
        }

        if (Symbols.S32k3xxEmios0.Value)
        {
            S32k3xxEmios0Ch12Pwm = this.Config<bool>("S32K3XX_EMIOS0_CH12_PWM")
                .Prompt("eMIOS0 Channel 12 PWM")
                .Default(false);
        }

        if (Symbols.S32k3xxEmios0.Value)
        {
            S32k3xxEmios0Ch13Pwm = this.Config<bool>("S32K3XX_EMIOS0_CH13_PWM")
                .Prompt("eMIOS0 Channel 13 PWM")
                .Default(false);
        }

        if (Symbols.S32k3xxEmios0.Value)
        {
            S32k3xxEmios0Ch14Pwm = this.Config<bool>("S32K3XX_EMIOS0_CH14_PWM")
                .Prompt("eMIOS0 Channel 14 PWM")
                .Default(false);
        }

        if (Symbols.S32k3xxEmios0.Value)
        {
            S32k3xxEmios0Ch15Pwm = this.Config<bool>("S32K3XX_EMIOS0_CH15_PWM")
                .Prompt("eMIOS0 Channel 15 PWM")
                .Default(false);
        }

        if (Symbols.S32k3xxEmios0.Value)
        {
            S32k3xxEmios0Ch16Pwm = this.Config<bool>("S32K3XX_EMIOS0_CH16_PWM")
                .Prompt("eMIOS0 Channel 16 PWM")
                .Default(false);
        }

        if (Symbols.S32k3xxEmios0.Value)
        {
            S32k3xxEmios0Ch17Pwm = this.Config<bool>("S32K3XX_EMIOS0_CH17_PWM")
                .Prompt("eMIOS0 Channel 17 PWM")
                .Default(false);
        }

        if (Symbols.S32k3xxEmios0.Value)
        {
            S32k3xxEmios0Ch18Pwm = this.Config<bool>("S32K3XX_EMIOS0_CH18_PWM")
                .Prompt("eMIOS0 Channel 18 PWM")
                .Default(false);
        }

        if (Symbols.S32k3xxEmios0.Value)
        {
            S32k3xxEmios0Ch19Pwm = this.Config<bool>("S32K3XX_EMIOS0_CH19_PWM")
                .Prompt("eMIOS0 Channel 19 PWM")
                .Default(false);
        }

        if (Symbols.S32k3xxEmios0.Value)
        {
            S32k3xxEmios0Ch20Pwm = this.Config<bool>("S32K3XX_EMIOS0_CH20_PWM")
                .Prompt("eMIOS0 Channel 20 PWM")
                .Default(false);
        }

        if (Symbols.S32k3xxEmios0.Value)
        {
            S32k3xxEmios0Ch21Pwm = this.Config<bool>("S32K3XX_EMIOS0_CH21_PWM")
                .Prompt("eMIOS0 Channel 21 PWM")
                .Default(false);
        }

        if (Symbols.S32k3xxEmios0.Value)
        {
            S32k3xxEmios0Ch22Pwm = this.Config<bool>("S32K3XX_EMIOS0_CH22_PWM")
                .Prompt("eMIOS0 Channel 22 PWM")
                .Default(false);
        }

        if (Symbols.S32k3xxEmios0.Value)
        {
            S32k3xxEmios0Ch23Pwm = this.Config<bool>("S32K3XX_EMIOS0_CH23_PWM")
                .Prompt("eMIOS0 Channel 23 PWM")
                .Default(false);
        }

        if (Symbols.S32k3xxEmios1.Value)
        {
            S32k3xxEmios1Ch0Pwm = this.Config<bool>("S32K3XX_EMIOS1_CH0_PWM")
                .Prompt("eMIOS1 Channel 0 PWM")
                .Default(false);
        }

        if (Symbols.S32k3xxEmios1.Value)
        {
            S32k3xxEmios1Ch1Pwm = this.Config<bool>("S32K3XX_EMIOS1_CH1_PWM")
                .Prompt("eMIOS1 Channel 1 PWM")
                .Default(false);
        }

        if (Symbols.S32k3xxEmios1.Value)
        {
            S32k3xxEmios1Ch2Pwm = this.Config<bool>("S32K3XX_EMIOS1_CH2_PWM")
                .Prompt("eMIOS1 Channel 2 PWM")
                .Default(false);
        }

        if (Symbols.S32k3xxEmios1.Value)
        {
            S32k3xxEmios1Ch3Pwm = this.Config<bool>("S32K3XX_EMIOS1_CH3_PWM")
                .Prompt("eMIOS1 Channel 3 PWM")
                .Default(false);
        }

        if (Symbols.S32k3xxEmios1.Value)
        {
            S32k3xxEmios1Ch4Pwm = this.Config<bool>("S32K3XX_EMIOS1_CH4_PWM")
                .Prompt("eMIOS1 Channel 4 PWM")
                .Default(false);
        }

        if (Symbols.S32k3xxEmios1.Value)
        {
            S32k3xxEmios1Ch5Pwm = this.Config<bool>("S32K3XX_EMIOS1_CH5_PWM")
                .Prompt("eMIOS1 Channel 5 PWM")
                .Default(false);
        }

        if (Symbols.S32k3xxEmios1.Value)
        {
            S32k3xxEmios1Ch6Pwm = this.Config<bool>("S32K3XX_EMIOS1_CH6_PWM")
                .Prompt("eMIOS1 Channel 6 PWM")
                .Default(false);
        }

        if (Symbols.S32k3xxEmios1.Value)
        {
            S32k3xxEmios1Ch7Pwm = this.Config<bool>("S32K3XX_EMIOS1_CH7_PWM")
                .Prompt("eMIOS1 Channel 7 PWM")
                .Default(false);
        }

        if (Symbols.S32k3xxEmios1.Value)
        {
            S32k3xxEmios1Ch8Pwm = this.Config<bool>("S32K3XX_EMIOS1_CH8_PWM")
                .Prompt("eMIOS1 Channel 8 PWM")
                .Default(false);
        }

        if (Symbols.S32k3xxEmios1.Value)
        {
            S32k3xxEmios1Ch9Pwm = this.Config<bool>("S32K3XX_EMIOS1_CH9_PWM")
                .Prompt("eMIOS1 Channel 9 PWM")
                .Default(false);
        }

        if (Symbols.S32k3xxEmios1.Value)
        {
            S32k3xxEmios1Ch10Pwm = this.Config<bool>("S32K3XX_EMIOS1_CH10_PWM")
                .Prompt("eMIOS1 Channel 10 PWM")
                .Default(false);
        }

        if (Symbols.S32k3xxEmios1.Value)
        {
            S32k3xxEmios1Ch11Pwm = this.Config<bool>("S32K3XX_EMIOS1_CH11_PWM")
                .Prompt("eMIOS1 Channel 11 PWM")
                .Default(false);
        }

        if (Symbols.S32k3xxEmios1.Value)
        {
            S32k3xxEmios1Ch12Pwm = this.Config<bool>("S32K3XX_EMIOS1_CH12_PWM")
                .Prompt("eMIOS1 Channel 12 PWM")
                .Default(false);
        }

        if (Symbols.S32k3xxEmios1.Value)
        {
            S32k3xxEmios1Ch13Pwm = this.Config<bool>("S32K3XX_EMIOS1_CH13_PWM")
                .Prompt("eMIOS1 Channel 13 PWM")
                .Default(false);
        }

        if (Symbols.S32k3xxEmios1.Value)
        {
            S32k3xxEmios1Ch14Pwm = this.Config<bool>("S32K3XX_EMIOS1_CH14_PWM")
                .Prompt("eMIOS1 Channel 14 PWM")
                .Default(false);
        }

        if (Symbols.S32k3xxEmios1.Value)
        {
            S32k3xxEmios1Ch15Pwm = this.Config<bool>("S32K3XX_EMIOS1_CH15_PWM")
                .Prompt("eMIOS1 Channel 15 PWM")
                .Default(false);
        }

        if (Symbols.S32k3xxEmios1.Value)
        {
            S32k3xxEmios1Ch16Pwm = this.Config<bool>("S32K3XX_EMIOS1_CH16_PWM")
                .Prompt("eMIOS1 Channel 16 PWM")
                .Default(false);
        }

        if (Symbols.S32k3xxEmios1.Value)
        {
            S32k3xxEmios1Ch17Pwm = this.Config<bool>("S32K3XX_EMIOS1_CH17_PWM")
                .Prompt("eMIOS1 Channel 17 PWM")
                .Default(false);
        }

        if (Symbols.S32k3xxEmios1.Value)
        {
            S32k3xxEmios1Ch18Pwm = this.Config<bool>("S32K3XX_EMIOS1_CH18_PWM")
                .Prompt("eMIOS1 Channel 18 PWM")
                .Default(false);
        }

        if (Symbols.S32k3xxEmios1.Value)
        {
            S32k3xxEmios1Ch19Pwm = this.Config<bool>("S32K3XX_EMIOS1_CH19_PWM")
                .Prompt("eMIOS1 Channel 19 PWM")
                .Default(false);
        }

        if (Symbols.S32k3xxEmios1.Value)
        {
            S32k3xxEmios1Ch20Pwm = this.Config<bool>("S32K3XX_EMIOS1_CH20_PWM")
                .Prompt("eMIOS1 Channel 20 PWM")
                .Default(false);
        }

        if (Symbols.S32k3xxEmios1.Value)
        {
            S32k3xxEmios1Ch21Pwm = this.Config<bool>("S32K3XX_EMIOS1_CH21_PWM")
                .Prompt("eMIOS1 Channel 21 PWM")
                .Default(false);
        }

        if (Symbols.S32k3xxEmios1.Value)
        {
            S32k3xxEmios1Ch22Pwm = this.Config<bool>("S32K3XX_EMIOS1_CH22_PWM")
                .Prompt("eMIOS1 Channel 22 PWM")
                .Default(false);
        }

        if (Symbols.S32k3xxEmios1.Value)
        {
            S32k3xxEmios1Ch23Pwm = this.Config<bool>("S32K3XX_EMIOS1_CH23_PWM")
                .Prompt("eMIOS1 Channel 23 PWM")
                .Default(false);
        }

        if (Symbols.S32k3xxEmios2.Value)
        {
            S32k3xxEmios2Ch0Pwm = this.Config<bool>("S32K3XX_EMIOS2_CH0_PWM")
                .Prompt("eMIOS2 Channel 0 PWM")
                .Default(false);
        }

        if (Symbols.S32k3xxEmios2.Value)
        {
            S32k3xxEmios2Ch1Pwm = this.Config<bool>("S32K3XX_EMIOS2_CH1_PWM")
                .Prompt("eMIOS2 Channel 1 PWM")
                .Default(false);
        }

        if (Symbols.S32k3xxEmios2.Value)
        {
            S32k3xxEmios2Ch2Pwm = this.Config<bool>("S32K3XX_EMIOS2_CH2_PWM")
                .Prompt("eMIOS2 Channel 2 PWM")
                .Default(false);
        }

        if (Symbols.S32k3xxEmios2.Value)
        {
            S32k3xxEmios2Ch3Pwm = this.Config<bool>("S32K3XX_EMIOS2_CH3_PWM")
                .Prompt("eMIOS2 Channel 3 PWM")
                .Default(false);
        }

        if (Symbols.S32k3xxEmios2.Value)
        {
            S32k3xxEmios2Ch4Pwm = this.Config<bool>("S32K3XX_EMIOS2_CH4_PWM")
                .Prompt("eMIOS2 Channel 4 PWM")
                .Default(false);
        }

        if (Symbols.S32k3xxEmios2.Value)
        {
            S32k3xxEmios2Ch5Pwm = this.Config<bool>("S32K3XX_EMIOS2_CH5_PWM")
                .Prompt("eMIOS2 Channel 5 PWM")
                .Default(false);
        }

        if (Symbols.S32k3xxEmios2.Value)
        {
            S32k3xxEmios2Ch6Pwm = this.Config<bool>("S32K3XX_EMIOS2_CH6_PWM")
                .Prompt("eMIOS2 Channel 6 PWM")
                .Default(false);
        }

        if (Symbols.S32k3xxEmios2.Value)
        {
            S32k3xxEmios2Ch7Pwm = this.Config<bool>("S32K3XX_EMIOS2_CH7_PWM")
                .Prompt("eMIOS2 Channel 7 PWM")
                .Default(false);
        }

        if (Symbols.S32k3xxEmios2.Value)
        {
            S32k3xxEmios2Ch8Pwm = this.Config<bool>("S32K3XX_EMIOS2_CH8_PWM")
                .Prompt("eMIOS2 Channel 8 PWM")
                .Default(false);
        }

        if (Symbols.S32k3xxEmios2.Value)
        {
            S32k3xxEmios2Ch9Pwm = this.Config<bool>("S32K3XX_EMIOS2_CH9_PWM")
                .Prompt("eMIOS2 Channel 9 PWM")
                .Default(false);
        }

        if (Symbols.S32k3xxEmios2.Value)
        {
            S32k3xxEmios2Ch10Pwm = this.Config<bool>("S32K3XX_EMIOS2_CH10_PWM")
                .Prompt("eMIOS2 Channel 10 PWM")
                .Default(false);
        }

        if (Symbols.S32k3xxEmios2.Value)
        {
            S32k3xxEmios2Ch11Pwm = this.Config<bool>("S32K3XX_EMIOS2_CH11_PWM")
                .Prompt("eMIOS2 Channel 11 PWM")
                .Default(false);
        }

        if (Symbols.S32k3xxEmios2.Value)
        {
            S32k3xxEmios2Ch12Pwm = this.Config<bool>("S32K3XX_EMIOS2_CH12_PWM")
                .Prompt("eMIOS2 Channel 12 PWM")
                .Default(false);
        }

        if (Symbols.S32k3xxEmios2.Value)
        {
            S32k3xxEmios2Ch13Pwm = this.Config<bool>("S32K3XX_EMIOS2_CH13_PWM")
                .Prompt("eMIOS2 Channel 13 PWM")
                .Default(false);
        }

        if (Symbols.S32k3xxEmios2.Value)
        {
            S32k3xxEmios2Ch14Pwm = this.Config<bool>("S32K3XX_EMIOS2_CH14_PWM")
                .Prompt("eMIOS2 Channel 14 PWM")
                .Default(false);
        }

        if (Symbols.S32k3xxEmios2.Value)
        {
            S32k3xxEmios2Ch15Pwm = this.Config<bool>("S32K3XX_EMIOS2_CH15_PWM")
                .Prompt("eMIOS2 Channel 15 PWM")
                .Default(false);
        }

        if (Symbols.S32k3xxEmios2.Value)
        {
            S32k3xxEmios2Ch16Pwm = this.Config<bool>("S32K3XX_EMIOS2_CH16_PWM")
                .Prompt("eMIOS2 Channel 16 PWM")
                .Default(false);
        }

        if (Symbols.S32k3xxEmios2.Value)
        {
            S32k3xxEmios2Ch17Pwm = this.Config<bool>("S32K3XX_EMIOS2_CH17_PWM")
                .Prompt("eMIOS2 Channel 17 PWM")
                .Default(false);
        }

        if (Symbols.S32k3xxEmios2.Value)
        {
            S32k3xxEmios2Ch18Pwm = this.Config<bool>("S32K3XX_EMIOS2_CH18_PWM")
                .Prompt("eMIOS2 Channel 18 PWM")
                .Default(false);
        }

        if (Symbols.S32k3xxEmios2.Value)
        {
            S32k3xxEmios2Ch19Pwm = this.Config<bool>("S32K3XX_EMIOS2_CH19_PWM")
                .Prompt("eMIOS2 Channel 19 PWM")
                .Default(false);
        }

        if (Symbols.S32k3xxEmios2.Value)
        {
            S32k3xxEmios2Ch20Pwm = this.Config<bool>("S32K3XX_EMIOS2_CH20_PWM")
                .Prompt("eMIOS2 Channel 20 PWM")
                .Default(false);
        }

        if (Symbols.S32k3xxEmios2.Value)
        {
            S32k3xxEmios2Ch21Pwm = this.Config<bool>("S32K3XX_EMIOS2_CH21_PWM")
                .Prompt("eMIOS2 Channel 21 PWM")
                .Default(false);
        }

        if (Symbols.S32k3xxEmios2.Value)
        {
            S32k3xxEmios2Ch22Pwm = this.Config<bool>("S32K3XX_EMIOS2_CH22_PWM")
                .Prompt("eMIOS2 Channel 22 PWM")
                .Default(false);
        }

        if (Symbols.S32k3xxEmios2.Value)
        {
            S32k3xxEmios2Ch23Pwm = this.Config<bool>("S32K3XX_EMIOS2_CH23_PWM")
                .Prompt("eMIOS2 Channel 23 PWM")
                .Default(false);
        }
    }
}

internal sealed class S32k3xxGpioInterruptConfigurationMenu : Menu
{
    public Config<bool> S32k3xxGpioirq { get; private set; } = null!;
    public Config<bool> S32k3xxEirqints { get; private set; } = null!;
    public Config<bool> S32k3xxWkpuints { get; private set; } = null!;

    internal S32k3xxGpioInterruptConfigurationMenu() : base("S32K3XX GPIO Interrupt Configuration")
    {
        S32k3xxGpioirq = this.Config<bool>("S32K3XX_GPIOIRQ")
            .Prompt("GPIO pin interrupts")
            .Help("Enable support for interrupting GPIO pins");

        if (S32k3xxGpioirq.Value)
        {
            S32k3xxEirqints = this.Config<bool>("S32K3XX_EIRQINTS")
                .Prompt("EIRQ interrupts")
                .Help("Enable support for EIRQ interrupts");

            S32k3xxWkpuints = this.Config<bool>("S32K3XX_WKPUINTS")
                .Prompt("WKPU interrupts")
                .Help("Enable support for WKPU interrupts");
        }
    }
}

internal sealed class S32k3xxEDMAConfigurationMenu : Menu
{
    public Config<int> S32k3xxEdmaNtcd { get; private set; } = null!;
    public Config<bool> S32k3xxEdmaElink { get; private set; } = null!;
    public Config<bool> S32k3xxEdmaErca { get; private set; } = null!;
    public Config<bool> S32k3xxEdmaHoe { get; private set; } = null!;
    public Config<bool> S32k3xxEdmaClm { get; private set; } = null!;
    public Config<bool> S32k3xxEdmaEmlim { get; private set; } = null!;
    public Config<bool> S32k3xxEdmaEdbg { get; private set; } = null!;

    internal S32k3xxEDMAConfigurationMenu() : base("eDMA Configuration")
    {
        S32k3xxEdmaNtcd = this.Config<int>("S32K3XX_EDMA_NTCD")
            .Prompt("Number of transfer descriptors")
            .Default(32)
            .Help("Number of pre-allocated transfer descriptors.  Needed for scatter-\ngather DMA.  Make to be set to zero to disable in-memory TCDs in\nwhich case only the TCD channel registers will be used and scatter-\nwill not be supported.");

        S32k3xxEdmaElink = this.Config<bool>("S32K3XX_EDMA_ELINK")
            .Prompt("Channeling Linking")
            .Default(true)
            .Help("This option enables optional minor or major loop channel linking:\n\nMinor loop channel linking:  As the channel completes the minor\nloop, this flag enables linking to another channel. The link target\nchannel initiates a channel service request via an internal\nmechanism that sets the TCDn_CSR[START] bit of the specified\nchannel.\n\nIf minor loop channel linking is disabled, this link mechanism is\nsuppressed in favor of the major loop channel linking.\n\nMajor loop channel linking:  As the channel completes the minor\nloop, this option enables the linking to another channel. The link\ntarget channel initiates a channel service request via an internal\nmechanism that sets the TCDn_CSR[START] bit of the linked channel.");

        S32k3xxEdmaErca = this.Config<bool>("S32K3XX_EDMA_ERCA")
            .Prompt("Round Robin Channel Arbitration")
            .Default(true)
            .Help("Normally, a fixed priority arbitration is used for channel\nselection.  If this option is selected, round robin arbitration is\nused for channel selection.");

        S32k3xxEdmaHoe = this.Config<bool>("S32K3XX_EDMA_HOE")
            .Prompt("Halt On Error")
            .Default(true)
            .Help("Any error causes the HALT bit to set. Subsequently, all service\nrequests are ignored until the HALT bit is cleared.");

        S32k3xxEdmaClm = this.Config<bool>("S32K3XX_EDMA_CLM")
            .Prompt("Continuous Link Mode")
            .Default(false)
            .Help("By default, A minor loop channel link made to itself goes through\nchannel arbitration before being activated again.  If this option is\nselected, a minor loop channel link made to itself does not go\nthrough channel arbitration before being activated again. Upon minor\nloop completion, the channel activates again if that channel has a\nminor loop channel link enabled and the link channel is itself. This\neffectively applies the minor loop offsets and restarts the next\nminor loop.");

        S32k3xxEdmaEmlim = this.Config<bool>("S32K3XX_EDMA_EMLIM")
            .Prompt("Minor Loop Mapping")
            .Default(false)
            .Help("Normally TCD word 2 is a 32-bit NBYTES field.  When this option is\nenabled, TCD word 2 is redefined to include individual enable fields,\nan offset field, and the NBYTES field.  The individual enable fields\nallow the minor loop offset to be applied to the source address, the\ndestination address, or both. The NBYTES field is reduced when either\noffset is enabled.");

        S32k3xxEdmaEdbg = this.Config<bool>("S32K3XX_EDMA_EDBG")
            .Prompt("Enable Debug")
            .Default(false)
            .Help("When in debug mode, the DMA stalls the start of a new channel. Executing\nchannels are allowed to complete. Channel execution resumes when the\nsystem exits debug mode or the EDBG bit is cleared");
    }
}

internal sealed class S32k3xxLpspiConfigurationMenu : Menu
{
    public Config<bool> S32k3xxLpspiDword { get; private set; } = null!;
    public Config<bool> S32k3xxLpspiDma { get; private set; } = null!;
    public Config<bool> S32k3xxLpspi0Dma { get; private set; } = null!;
    public Config<bool> S32k3xxLpspi1Dma { get; private set; } = null!;
    public Config<bool> S32k3xxLpspi2Dma { get; private set; } = null!;
    public Config<bool> S32k3xxLpspi3Dma { get; private set; } = null!;
    public Config<bool> S32k3xxLpspi4Dma { get; private set; } = null!;
    public Config<bool> S32k3xxLpspi5Dma { get; private set; } = null!;
    public Config<int> S32k3xxLpspiDmathreshold { get; private set; } = null!;
    public Config<int> S32k3xxLpspi0Pincfg { get; private set; } = null!;
    public Config<int> S32k3xxLpspi1Pincfg { get; private set; } = null!;
    public Config<int> S32k3xxLpspi2Pincfg { get; private set; } = null!;
    public Config<int> S32k3xxLpspi3Pincfg { get; private set; } = null!;
    public Config<int> S32k3xxLpspi4Pincfg { get; private set; } = null!;
    public Config<int> S32k3xxLpspi5Pincfg { get; private set; } = null!;

    internal S32k3xxLpspiConfigurationMenu() : base("LPSPI Configuration")
    {
        S32k3xxLpspiDword = this.Config<bool>("S32K3XX_LPSPI_DWORD")
            .Prompt("DWORD up to 64 bit transfer support")
            .Default(false);

        if (Symbols.S32k3xxEdma.Value)
        {
            S32k3xxLpspiDma = this.Config<bool>("S32K3XX_LPSPI_DMA")
                .Prompt("SPI DMA")
                .Default(false)
                .Help("Use DMA to improve SPI transfer performance.");
        }

        if (Symbols.S32k3xxLpspi0.Value && S32k3xxLpspiDma.Value)
        {
            S32k3xxLpspi0Dma = this.Config<bool>("S32K3XX_LPSPI0_DMA")
                .Prompt("LPSPI0 DMA")
                .Default(false)
                .Help("Use DMA to improve LPSPI0 transfer performance.");
        }

        if (Symbols.S32k3xxLpspi1.Value && S32k3xxLpspiDma.Value)
        {
            S32k3xxLpspi1Dma = this.Config<bool>("S32K3XX_LPSPI1_DMA")
                .Prompt("LPSPI1 DMA")
                .Default(false)
                .Help("Use DMA to improve LPSPI1 transfer performance.");
        }

        if (Symbols.S32k3xxLpspi2.Value && S32k3xxLpspiDma.Value)
        {
            S32k3xxLpspi2Dma = this.Config<bool>("S32K3XX_LPSPI2_DMA")
                .Prompt("LPSPI2 DMA")
                .Default(false)
                .Help("Use DMA to improve LPSPI2 transfer performance.");
        }

        if (Symbols.S32k3xxLpspi3.Value && S32k3xxLpspiDma.Value)
        {
            S32k3xxLpspi3Dma = this.Config<bool>("S32K3XX_LPSPI3_DMA")
                .Prompt("LPSPI3 DMA")
                .Default(false)
                .Help("Use DMA to improve LPSPI3 transfer performance.");
        }

        if (Symbols.S32k3xxLpspi4.Value && S32k3xxLpspiDma.Value)
        {
            S32k3xxLpspi4Dma = this.Config<bool>("S32K3XX_LPSPI4_DMA")
                .Prompt("LPSPI4 DMA")
                .Default(false)
                .Help("Use DMA to improve LPSPI4 transfer performance.");
        }

        if (Symbols.S32k3xxLpspi5.Value && S32k3xxLpspiDma.Value)
        {
            S32k3xxLpspi5Dma = this.Config<bool>("S32K3XX_LPSPI5_DMA")
                .Prompt("LPSPI5 DMA")
                .Default(false)
                .Help("Use DMA to improve LPSPI5 transfer performance.");
        }

        if (Symbols.KinetisSpiDma.Value)
        {
            S32k3xxLpspiDmathreshold = this.Config<int>("S32K3XX_LPSPI_DMATHRESHOLD")
                .Prompt("SPI DMA threshold")
                .Default(4)
                .Help("When SPI DMA is enabled, small DMA transfers will still be performed\nby polling logic.  But we need a threshold value to determine what\nis small.");
        }

        if (Symbols.S32k3xxLpspi0.Value)
        {
            S32k3xxLpspi0Pincfg = this.Config<int>("S32K3XX_LPSPI0_PINCFG")
                .Prompt("LPSPI0 input & data pin config")
                .Default(0)
                .Help("Configures which pins are used for input and output data during serial transfers.\n0 - SIN is used for input data and SOUT is used for output data\n1 - SIN is used for both input and output data, only half-duplex serial transfers are supported\n2 - SOUT is used for both input and output data, only half-duplex serial transfers are supported\n3 - SOUT is used for input data and SIN is used for output data");
        }

        if (Symbols.S32k3xxLpspi1.Value)
        {
            S32k3xxLpspi1Pincfg = this.Config<int>("S32K3XX_LPSPI1_PINCFG")
                .Prompt("LPSPI1 input & data pin config")
                .Default(0)
                .Help("Configures which pins are used for input and output data during serial transfers.\n0 - SIN is used for input data and SOUT is used for output data\n1 - SIN is used for both input and output data, only half-duplex serial transfers are supported\n2 - SOUT is used for both input and output data, only half-duplex serial transfers are supported\n3 - SOUT is used for input data and SIN is used for output data");
        }

        if (Symbols.S32k3xxLpspi2.Value)
        {
            S32k3xxLpspi2Pincfg = this.Config<int>("S32K3XX_LPSPI2_PINCFG")
                .Prompt("LPSPI2 input & data pin config")
                .Default(0)
                .Help("Configures which pins are used for input and output data during serial transfers.\n0 - SIN is used for input data and SOUT is used for output data\n1 - SIN is used for both input and output data, only half-duplex serial transfers are supported\n2 - SOUT is used for both input and output data, only half-duplex serial transfers are supported\n3 - SOUT is used for input data and SIN is used for output data");
        }

        if (Symbols.S32k3xxLpspi3.Value)
        {
            S32k3xxLpspi3Pincfg = this.Config<int>("S32K3XX_LPSPI3_PINCFG")
                .Prompt("LPSPI3 input & data pin config")
                .Default(0)
                .Help("Configures which pins are used for input and output data during serial transfers.\n0 - SIN is used for input data and SOUT is used for output data\n1 - SIN is used for both input and output data, only half-duplex serial transfers are supported\n2 - SOUT is used for both input and output data, only half-duplex serial transfers are supported\n3 - SOUT is used for input data and SIN is used for output data");
        }

        if (Symbols.S32k3xxLpspi4.Value)
        {
            S32k3xxLpspi4Pincfg = this.Config<int>("S32K3XX_LPSPI4_PINCFG")
                .Prompt("LPSPI4 input & data pin config")
                .Default(0)
                .Help("Configures which pins are used for input and output data during serial transfers.\n0 - SIN is used for input data and SOUT is used for output data\n1 - SIN is used for both input and output data, only half-duplex serial transfers are supported\n2 - SOUT is used for both input and output data, only half-duplex serial transfers are supported\n3 - SOUT is used for input data and SIN is used for output data");
        }

        if (Symbols.S32k3xxLpspi5.Value)
        {
            S32k3xxLpspi5Pincfg = this.Config<int>("S32K3XX_LPSPI5_PINCFG")
                .Prompt("LPSPI5 input & data pin config")
                .Default(0)
                .Help("Configures which pins are used for input and output data during serial transfers.\n0 - SIN is used for input data and SOUT is used for output data\n1 - SIN is used for both input and output data, only half-duplex serial transfers are supported\n2 - SOUT is used for both input and output data, only half-duplex serial transfers are supported\n3 - SOUT is used for input data and SIN is used for output data");
        }
    }
}

internal sealed class S32k3xxLpi2cConfigurationMenu : Menu
{
    public Config<bool> S32k3xxLpi2cDma { get; private set; } = null!;
    public Config<int> S32k3xxLpi2cDmaMaxmsg { get; private set; } = null!;
    public Config<bool> S32k3xxLpi2cDyntimeo { get; private set; } = null!;
    public Config<int> S32k3xxLpi2cDyntimeoUsecperbyte { get; private set; } = null!;
    public Config<int> S32k3xxLpi2cDyntimeoStartstop { get; private set; } = null!;
    public Config<int> S32k3xxLpi2cTimeosec { get; private set; } = null!;
    public Config<int> S32k3xxLpi2cTimeoms { get; private set; } = null!;
    public Config<int> S32k3xxLpi2cTimeoticks { get; private set; } = null!;
    public S32k3xxLpi2c0ConfigurationMenu Lpi2c0Configuration { get; private set; } = null!;
    public S32k3xxLpi2c1ConfigurationMenu Lpi2c1Configuration { get; private set; } = null!;

    internal S32k3xxLpi2cConfigurationMenu() : base("LPI2C Configuration")
    {
        if (Symbols.S32k3xxLpi2c.Value && Symbols.S32k3xxEdma.Value && !Symbols.I2cPolled.Value)
        {
            S32k3xxLpi2cDma = this.Config<bool>("S32K3XX_LPI2C_DMA")
                .Prompt("I2C DMA Support")
                .Default(false)
                .Help("This option enables the DMA for I2C transfers.\nNote: The user can define CONFIG_I2C_DMAPRIO: a custom priority value\nfor the I2C dma streams, else the default priority level is set to\nmedium.");
        }

        if (S32k3xxLpi2cDma.Value)
        {
            S32k3xxLpi2cDmaMaxmsg = this.Config<int>("S32K3XX_LPI2C_DMA_MAXMSG")
                .Prompt("Maximum number messages that will be DMAed")
                .Default(8)
                .Help("This option set the number of mesg that can be in a transfer.\nIt is used to allocate space for the 16 bit LPI2C commands\nthat will be DMA-ed to the LPI2C device.");
        }

        if (Symbols.S32k3xxLpi2c.Value)
        {
            S32k3xxLpi2cDyntimeo = this.Config<bool>("S32K3XX_LPI2C_DYNTIMEO")
                .Prompt("Use dynamic timeouts")
                .Default(false);
        }

        if (S32k3xxLpi2cDyntimeo.Value)
        {
            S32k3xxLpi2cDyntimeoUsecperbyte = this.Config<int>("S32K3XX_LPI2C_DYNTIMEO_USECPERBYTE")
                .Prompt("Timeout Microseconds per Byte")
                .Default(500);
        }

        if (S32k3xxLpi2cDyntimeo.Value)
        {
            S32k3xxLpi2cDyntimeoStartstop = this.Config<int>("S32K3XX_LPI2C_DYNTIMEO_STARTSTOP")
                .Prompt("Timeout for Start/Stop (Milliseconds)")
                .Default(1000);
        }

        if (Symbols.S32k3xxLpi2c.Value)
        {
            S32k3xxLpi2cTimeosec = this.Config<int>("S32K3XX_LPI2C_TIMEOSEC")
                .Prompt("Timeout seconds")
                .Default(0);
        }

        if (Symbols.S32k3xxLpi2c.Value && !S32k3xxLpi2cDyntimeo.Value)
        {
            S32k3xxLpi2cTimeoms = this.Config<int>("S32K3XX_LPI2C_TIMEOMS")
                .Prompt("Timeout Milliseconds")
                .Default(500);
        }

        if (Symbols.S32k3xxLpi2c.Value && !S32k3xxLpi2cDyntimeo.Value)
        {
            S32k3xxLpi2cTimeoticks = this.Config<int>("S32K3XX_LPI2C_TIMEOTICKS")
                .Prompt("Timeout for Done and Stop (ticks)")
                .Default(500);
        }

        if (Symbols.S32k3xxLpi2c0.Value)
        {
            Lpi2c0Configuration = this.Add(new S32k3xxLpi2c0ConfigurationMenu());
        }

        if (Symbols.S32k3xxLpi2c1.Value)
        {
            Lpi2c1Configuration = this.Add(new S32k3xxLpi2c1ConfigurationMenu());
        }
    }
}

internal sealed class S32k3xxLpuartConfigurationMenu : Menu
{
    public Config<bool> S32k3xxLpuartInvert { get; private set; } = null!;
    public Config<bool> S32k3xxLpuartSinglewire { get; private set; } = null!;
    public Config<int> S32k3xxSerialRxdmaBufferSize { get; private set; } = null!;

    internal S32k3xxLpuartConfigurationMenu() : base("LPUART Configuration")
    {
        S32k3xxLpuartInvert = this.Config<bool>("S32K3XX_LPUART_INVERT")
            .Prompt("Signal Invert Support")
            .Default(false);

        S32k3xxLpuartSinglewire = this.Config<bool>("S32K3XX_LPUART_SINGLEWIRE")
            .Prompt("Signal Wire Support")
            .Default(false);

        if (Symbols.Lpuart0Rxdma.Value || Symbols.Lpuart1Rxdma.Value || Symbols.Lpuart2Rxdma.Value || Symbols.Lpuart3Rxdma.Value || Symbols.Lpuart4Rxdma.Value || Symbols.Lpuart5Rxdma.Value || Symbols.Lpuart6Rxdma.Value || Symbols.Lpuart7Rxdma.Value || Symbols.Lpuart8Rxdma.Value || Symbols.Lpuart9Rxdma.Value || Symbols.Lpuart10Rxdma.Value || Symbols.Lpuart11Rxdma.Value || Symbols.Lpuart12Rxdma.Value || Symbols.Lpuart13Rxdma.Value || Symbols.Lpuart14Rxdma.Value || Symbols.Lpuart15Rxdma.Value)
        {
            S32k3xxSerialRxdmaBufferSize = this.Config<int>("S32K3XX_SERIAL_RXDMA_BUFFER_SIZE")
                .Prompt("RX DMA buffer size")
                .Default(64)
                .Help("The DMA buffer size when using RX DMA to emulate a FIFO.\n\nWhen streaming data, the generic serial layer will be called\nevery time the FIFO receives half this number of bytes.\n\nValue given here will be rounded up to next multiple of 32 bytes.");
        }
    }
}

internal sealed class S32k3xxEthernetConfigurationMenu : Menu
{
    public Config<int> S32k3xxEnetNrxbuffers { get; private set; } = null!;
    public Config<int> S32k3xxEnetNtxbuffers { get; private set; } = null!;
    public Config<bool> S32k3xxEnetEnhancedbd { get; private set; } = null!;
    public Config<int> S32k3xxEnetNethifs { get; private set; } = null!;
    public Config<bool> S32k3xxEnetPhyinit { get; private set; } = null!;

    internal S32k3xxEthernetConfigurationMenu() : base("Ethernet Configuration")
    {
        S32k3xxEnetNrxbuffers = this.Config<int>("S32K3XX_ENET_NRXBUFFERS")
            .Prompt("Number Rx buffers")
            .Default(6);

        S32k3xxEnetNtxbuffers = this.Config<int>("S32K3XX_ENET_NTXBUFFERS")
            .Prompt("Number Tx buffers")
            .Default(2);

        S32k3xxEnetEnhancedbd = this.Config<bool>("S32K3XX_ENET_ENHANCEDBD")
            .Default(false);

        S32k3xxEnetNethifs = this.Config<int>("S32K3XX_ENET_NETHIFS")
            .Default(1);

        S32k3xxEnetPhyinit = this.Config<bool>("S32K3XX_ENET_PHYINIT")
            .Prompt("Board-specific PHY Initialization")
            .Default(false)
            .Help("Some boards require specialized initialization of the PHY before it\ncan be used.  This may include such things as configuring GPIOs,\nresetting the PHY, etc.  If CONFIG_S32K3XX_ENET_PHYINIT is defined in\nthe configuration then the board specific logic must provide\nimxrt_phy_boardinitialize();  The i.MXRT ENET driver will call this\nfunction one time before it first uses the PHY.");
    }
}

internal sealed class S32k3xxFlexCAN0ConfigurationMenu : Menu
{
    public Config<int> Flexcan0Bitrate { get; private set; } = null!;
    public Config<int> Flexcan0Samplep { get; private set; } = null!;
    public Config<int> Flexcan0ArbiBitrate { get; private set; } = null!;
    public Config<int> Flexcan0ArbiSamplep { get; private set; } = null!;
    public Config<int> Flexcan0DataBitrate { get; private set; } = null!;
    public Config<int> Flexcan0DataSamplep { get; private set; } = null!;

    internal S32k3xxFlexCAN0ConfigurationMenu() : base("FlexCAN0 Configuration")
    {
        if (!Symbols.NetCanCanfd.Value)
        {
            Flexcan0Bitrate = this.Config<int>("FLEXCAN0_BITRATE")
                .Prompt("CAN bitrate")
                .Default(1000000);
        }

        if (!Symbols.NetCanCanfd.Value)
        {
            Flexcan0Samplep = this.Config<int>("FLEXCAN0_SAMPLEP")
                .Prompt("CAN sample point")
                .Default(80);
        }

        if (Symbols.NetCanCanfd.Value)
        {
            Flexcan0ArbiBitrate = this.Config<int>("FLEXCAN0_ARBI_BITRATE")
                .Prompt("CAN FD Arbitration phase bitrate")
                .Default(1000000);
        }

        if (Symbols.NetCanCanfd.Value)
        {
            Flexcan0ArbiSamplep = this.Config<int>("FLEXCAN0_ARBI_SAMPLEP")
                .Prompt("CAN FD Arbitration phase sample point")
                .Default(80);
        }

        if (Symbols.NetCanCanfd.Value)
        {
            Flexcan0DataBitrate = this.Config<int>("FLEXCAN0_DATA_BITRATE")
                .Prompt("CAN FD Arbitration phase bitrate")
                .Default(4000000);
        }

        if (Symbols.NetCanCanfd.Value)
        {
            Flexcan0DataSamplep = this.Config<int>("FLEXCAN0_DATA_SAMPLEP")
                .Prompt("CAN FD Arbitration phase sample point")
                .Default(90);
        }
    }
}

internal sealed class S32k3xxFlexCAN1ConfigurationMenu : Menu
{
    public Config<int> Flexcan1Bitrate { get; private set; } = null!;
    public Config<int> Flexcan1Samplep { get; private set; } = null!;
    public Config<int> Flexcan1ArbiBitrate { get; private set; } = null!;
    public Config<int> Flexcan1ArbiSamplep { get; private set; } = null!;
    public Config<int> Flexcan1DataBitrate { get; private set; } = null!;
    public Config<int> Flexcan1DataSamplep { get; private set; } = null!;

    internal S32k3xxFlexCAN1ConfigurationMenu() : base("FlexCAN1 Configuration")
    {
        if (!Symbols.NetCanCanfd.Value)
        {
            Flexcan1Bitrate = this.Config<int>("FLEXCAN1_BITRATE")
                .Prompt("CAN bitrate")
                .Default(1000000);
        }

        if (!Symbols.NetCanCanfd.Value)
        {
            Flexcan1Samplep = this.Config<int>("FLEXCAN1_SAMPLEP")
                .Prompt("CAN sample point")
                .Default(80);
        }

        if (Symbols.NetCanCanfd.Value)
        {
            Flexcan1ArbiBitrate = this.Config<int>("FLEXCAN1_ARBI_BITRATE")
                .Prompt("CAN FD Arbitration phase bitrate")
                .Default(1000000);
        }

        if (Symbols.NetCanCanfd.Value)
        {
            Flexcan1ArbiSamplep = this.Config<int>("FLEXCAN1_ARBI_SAMPLEP")
                .Prompt("CAN FD Arbitration phase sample point")
                .Default(80);
        }

        if (Symbols.NetCanCanfd.Value)
        {
            Flexcan1DataBitrate = this.Config<int>("FLEXCAN1_DATA_BITRATE")
                .Prompt("CAN FD Arbitration phase bitrate")
                .Default(4000000);
        }

        if (Symbols.NetCanCanfd.Value)
        {
            Flexcan1DataSamplep = this.Config<int>("FLEXCAN1_DATA_SAMPLEP")
                .Prompt("CAN FD Arbitration phase sample point")
                .Default(90);
        }
    }
}

internal sealed class S32k3xxFlexCAN2ConfigurationMenu : Menu
{
    public Config<int> Flexcan2Bitrate { get; private set; } = null!;
    public Config<int> Flexcan2Samplep { get; private set; } = null!;
    public Config<int> Flexcan2ArbiBitrate { get; private set; } = null!;
    public Config<int> Flexcan2ArbiSamplep { get; private set; } = null!;
    public Config<int> Flexcan2DataBitrate { get; private set; } = null!;
    public Config<int> Flexcan2DataSamplep { get; private set; } = null!;

    internal S32k3xxFlexCAN2ConfigurationMenu() : base("FlexCAN2 Configuration")
    {
        if (!Symbols.NetCanCanfd.Value)
        {
            Flexcan2Bitrate = this.Config<int>("FLEXCAN2_BITRATE")
                .Prompt("CAN bitrate")
                .Default(1000000);
        }

        if (!Symbols.NetCanCanfd.Value)
        {
            Flexcan2Samplep = this.Config<int>("FLEXCAN2_SAMPLEP")
                .Prompt("CAN sample point")
                .Default(80);
        }

        if (Symbols.NetCanCanfd.Value)
        {
            Flexcan2ArbiBitrate = this.Config<int>("FLEXCAN2_ARBI_BITRATE")
                .Prompt("CAN FD Arbitration phase bitrate")
                .Default(1000000);
        }

        if (Symbols.NetCanCanfd.Value)
        {
            Flexcan2ArbiSamplep = this.Config<int>("FLEXCAN2_ARBI_SAMPLEP")
                .Prompt("CAN FD Arbitration phase sample point")
                .Default(80);
        }

        if (Symbols.NetCanCanfd.Value)
        {
            Flexcan2DataBitrate = this.Config<int>("FLEXCAN2_DATA_BITRATE")
                .Prompt("CAN FD Arbitration phase bitrate")
                .Default(4000000);
        }

        if (Symbols.NetCanCanfd.Value)
        {
            Flexcan2DataSamplep = this.Config<int>("FLEXCAN2_DATA_SAMPLEP")
                .Prompt("CAN FD Arbitration phase sample point")
                .Default(90);
        }
    }
}

internal sealed class S32k3xxFlexCAN3ConfigurationMenu : Menu
{
    public Config<int> Flexcan3Bitrate { get; private set; } = null!;
    public Config<int> Flexcan3Samplep { get; private set; } = null!;
    public Config<int> Flexcan3ArbiBitrate { get; private set; } = null!;
    public Config<int> Flexcan3ArbiSamplep { get; private set; } = null!;
    public Config<int> Flexcan3DataBitrate { get; private set; } = null!;
    public Config<int> Flexcan3DataSamplep { get; private set; } = null!;

    internal S32k3xxFlexCAN3ConfigurationMenu() : base("FlexCAN3 Configuration")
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
                .Prompt("CAN FD Arbitration phase bitrate")
                .Default(4000000);
        }

        if (Symbols.NetCanCanfd.Value)
        {
            Flexcan3DataSamplep = this.Config<int>("FLEXCAN3_DATA_SAMPLEP")
                .Prompt("CAN FD Arbitration phase sample point")
                .Default(90);
        }
    }
}

internal sealed class S32k3xxFlexCAN4ConfigurationMenu : Menu
{
    public Config<int> Flexcan4Bitrate { get; private set; } = null!;
    public Config<int> Flexcan4Samplep { get; private set; } = null!;
    public Config<int> Flexcan4ArbiBitrate { get; private set; } = null!;
    public Config<int> Flexcan4ArbiSamplep { get; private set; } = null!;
    public Config<int> Flexcan4DataBitrate { get; private set; } = null!;
    public Config<int> Flexcan4DataSamplep { get; private set; } = null!;

    internal S32k3xxFlexCAN4ConfigurationMenu() : base("FlexCAN4 Configuration")
    {
        if (!Symbols.NetCanCanfd.Value)
        {
            Flexcan4Bitrate = this.Config<int>("FLEXCAN4_BITRATE")
                .Prompt("CAN bitrate")
                .Default(1000000);
        }

        if (!Symbols.NetCanCanfd.Value)
        {
            Flexcan4Samplep = this.Config<int>("FLEXCAN4_SAMPLEP")
                .Prompt("CAN sample point")
                .Default(80);
        }

        if (Symbols.NetCanCanfd.Value)
        {
            Flexcan4ArbiBitrate = this.Config<int>("FLEXCAN4_ARBI_BITRATE")
                .Prompt("CAN FD Arbitration phase bitrate")
                .Default(1000000);
        }

        if (Symbols.NetCanCanfd.Value)
        {
            Flexcan4ArbiSamplep = this.Config<int>("FLEXCAN4_ARBI_SAMPLEP")
                .Prompt("CAN FD Arbitration phase sample point")
                .Default(80);
        }

        if (Symbols.NetCanCanfd.Value)
        {
            Flexcan4DataBitrate = this.Config<int>("FLEXCAN4_DATA_BITRATE")
                .Prompt("CAN FD Arbitration phase bitrate")
                .Default(4000000);
        }

        if (Symbols.NetCanCanfd.Value)
        {
            Flexcan4DataSamplep = this.Config<int>("FLEXCAN4_DATA_SAMPLEP")
                .Prompt("CAN FD Arbitration phase sample point")
                .Default(90);
        }
    }
}

internal sealed class S32k3xxFlexCAN5ConfigurationMenu : Menu
{
    public Config<int> Flexcan5Bitrate { get; private set; } = null!;
    public Config<int> Flexcan5Samplep { get; private set; } = null!;
    public Config<int> Flexcan5ArbiBitrate { get; private set; } = null!;
    public Config<int> Flexcan5ArbiSamplep { get; private set; } = null!;
    public Config<int> Flexcan5DataBitrate { get; private set; } = null!;
    public Config<int> Flexcan5DataSamplep { get; private set; } = null!;

    internal S32k3xxFlexCAN5ConfigurationMenu() : base("FlexCAN5 Configuration")
    {
        if (!Symbols.NetCanCanfd.Value)
        {
            Flexcan5Bitrate = this.Config<int>("FLEXCAN5_BITRATE")
                .Prompt("CAN bitrate")
                .Default(1000000);
        }

        if (!Symbols.NetCanCanfd.Value)
        {
            Flexcan5Samplep = this.Config<int>("FLEXCAN5_SAMPLEP")
                .Prompt("CAN sample point")
                .Default(80);
        }

        if (Symbols.NetCanCanfd.Value)
        {
            Flexcan5ArbiBitrate = this.Config<int>("FLEXCAN5_ARBI_BITRATE")
                .Prompt("CAN FD Arbitration phase bitrate")
                .Default(1000000);
        }

        if (Symbols.NetCanCanfd.Value)
        {
            Flexcan5ArbiSamplep = this.Config<int>("FLEXCAN5_ARBI_SAMPLEP")
                .Prompt("CAN FD Arbitration phase sample point")
                .Default(80);
        }

        if (Symbols.NetCanCanfd.Value)
        {
            Flexcan5DataBitrate = this.Config<int>("FLEXCAN5_DATA_BITRATE")
                .Prompt("CAN FD Arbitration phase bitrate")
                .Default(4000000);
        }

        if (Symbols.NetCanCanfd.Value)
        {
            Flexcan5DataSamplep = this.Config<int>("FLEXCAN5_DATA_SAMPLEP")
                .Prompt("CAN FD Arbitration phase sample point")
                .Default(90);
        }
    }
}

internal sealed class S32k3xxFlexCAN6ConfigurationMenu : Menu
{
    public Config<int> Flexcan6Bitrate { get; private set; } = null!;
    public Config<int> Flexcan6Samplep { get; private set; } = null!;
    public Config<int> Flexcan6ArbiBitrate { get; private set; } = null!;
    public Config<int> Flexcan6ArbiSamplep { get; private set; } = null!;
    public Config<int> Flexcan6DataBitrate { get; private set; } = null!;
    public Config<int> Flexcan6DataSamplep { get; private set; } = null!;

    internal S32k3xxFlexCAN6ConfigurationMenu() : base("FlexCAN6 Configuration")
    {
        if (!Symbols.NetCanCanfd.Value)
        {
            Flexcan6Bitrate = this.Config<int>("FLEXCAN6_BITRATE")
                .Prompt("CAN bitrate")
                .Default(1000000);
        }

        if (!Symbols.NetCanCanfd.Value)
        {
            Flexcan6Samplep = this.Config<int>("FLEXCAN6_SAMPLEP")
                .Prompt("CAN sample point")
                .Default(80);
        }

        if (Symbols.NetCanCanfd.Value)
        {
            Flexcan6ArbiBitrate = this.Config<int>("FLEXCAN6_ARBI_BITRATE")
                .Prompt("CAN FD Arbitration phase bitrate")
                .Default(1000000);
        }

        if (Symbols.NetCanCanfd.Value)
        {
            Flexcan6ArbiSamplep = this.Config<int>("FLEXCAN6_ARBI_SAMPLEP")
                .Prompt("CAN FD Arbitration phase sample point")
                .Default(80);
        }

        if (Symbols.NetCanCanfd.Value)
        {
            Flexcan6DataBitrate = this.Config<int>("FLEXCAN6_DATA_BITRATE")
                .Prompt("CAN FD Arbitration phase bitrate")
                .Default(4000000);
        }

        if (Symbols.NetCanCanfd.Value)
        {
            Flexcan6DataSamplep = this.Config<int>("FLEXCAN6_DATA_SAMPLEP")
                .Prompt("CAN FD Arbitration phase sample point")
                .Default(90);
        }
    }
}

internal sealed class S32k3xxFlexCAN7ConfigurationMenu : Menu
{
    public Config<int> Flexcan7Bitrate { get; private set; } = null!;
    public Config<int> Flexcan7Samplep { get; private set; } = null!;
    public Config<int> Flexcan7ArbiBitrate { get; private set; } = null!;
    public Config<int> Flexcan7ArbiSamplep { get; private set; } = null!;
    public Config<int> Flexcan7DataBitrate { get; private set; } = null!;
    public Config<int> Flexcan7DataSamplep { get; private set; } = null!;

    internal S32k3xxFlexCAN7ConfigurationMenu() : base("FlexCAN7 Configuration")
    {
        if (!Symbols.NetCanCanfd.Value)
        {
            Flexcan7Bitrate = this.Config<int>("FLEXCAN7_BITRATE")
                .Prompt("CAN bitrate")
                .Default(1000000);
        }

        if (!Symbols.NetCanCanfd.Value)
        {
            Flexcan7Samplep = this.Config<int>("FLEXCAN7_SAMPLEP")
                .Prompt("CAN sample point")
                .Default(80);
        }

        if (Symbols.NetCanCanfd.Value)
        {
            Flexcan7ArbiBitrate = this.Config<int>("FLEXCAN7_ARBI_BITRATE")
                .Prompt("CAN FD Arbitration phase bitrate")
                .Default(1000000);
        }

        if (Symbols.NetCanCanfd.Value)
        {
            Flexcan7ArbiSamplep = this.Config<int>("FLEXCAN7_ARBI_SAMPLEP")
                .Prompt("CAN FD Arbitration phase sample point")
                .Default(80);
        }

        if (Symbols.NetCanCanfd.Value)
        {
            Flexcan7DataBitrate = this.Config<int>("FLEXCAN7_DATA_BITRATE")
                .Prompt("CAN FD Arbitration phase bitrate")
                .Default(4000000);
        }

        if (Symbols.NetCanCanfd.Value)
        {
            Flexcan7DataSamplep = this.Config<int>("FLEXCAN7_DATA_SAMPLEP")
                .Prompt("CAN FD Arbitration phase sample point")
                .Default(90);
        }
    }
}

internal sealed class S32k3xxQspiConfigurationMenu : Menu
{
    public Config<bool> S32k3xxQspiInterrupts { get; private set; } = null!;
    public Config<bool> S32k3xxQspiDma { get; private set; } = null!;

    internal S32k3xxQspiConfigurationMenu() : base("QSPI Configuration")
    {
        S32k3xxQspiInterrupts = this.Config<bool>("S32K3XX_QSPI_INTERRUPTS")
            .Prompt("QSPI interrupt")
            .Default(false);

        S32k3xxQspiDma = this.Config<bool>("S32K3XX_QSPI_DMA")
            .Prompt("QSPI DMA")
            .Default(false);
    }
}

internal sealed class S32k3xxFs26ConfigurationMenu : Menu
{
    public Config<int> Fs26SpiFrequency { get; private set; } = null!;

    internal S32k3xxFs26ConfigurationMenu() : base("FS26 Configuration")
    {
        Fs26SpiFrequency = this.Config<int>("FS26_SPI_FREQUENCY")
            .Prompt("FS26 Spi frequency")
            .Default(100000);
    }
}

internal sealed class S32k3xxProgmemDataFlashConfigurationMenu : Menu
{
    public Config<int> S32k3xxProgmemSize { get; private set; } = null!;

    internal S32k3xxProgmemDataFlashConfigurationMenu() : base("Progmem (Data-flash) Configuration")
    {
        S32k3xxProgmemSize = this.Config<int>("S32K3XX_PROGMEM_SIZE")
            .Prompt("Progmem size")
            .Default(128)
            .Help("Size of the Data Flash data memory used as a\nMemory-Technology-Device (MTD).");
    }
}

internal sealed class S32k3xxEMIOSMenu : Menu
{
    public Config<bool> S32k3xxEmios0 { get; private set; } = null!;
    public Config<bool> S32k3xxEmios1 { get; private set; } = null!;
    public Config<bool> S32k3xxEmios2 { get; private set; } = null!;

    internal S32k3xxEMIOSMenu() : base("eMIOS")
    {
        S32k3xxEmios0 = this.Config<bool>("S32K3XX_EMIOS0")
            .Prompt("eMIOS0")
            .Default(false);
        if (Symbols.S32k3xxEmios0.Value)
        {
            Symbols.S32k3xxEmios.Value = true;
        }

        S32k3xxEmios1 = this.Config<bool>("S32K3XX_EMIOS1")
            .Prompt("eMIOS1")
            .Default(false);
        if (Symbols.S32k3xxEmios1.Value)
        {
            Symbols.S32k3xxEmios.Value = true;
        }

        if (Symbols.S32k3xxHaveEmios2.Value)
        {
            S32k3xxEmios2 = this.Config<bool>("S32K3XX_EMIOS2")
                .Prompt("eMIOS2")
                .Default(false);
            if (Symbols.S32k3xxEmios2.Value)
            {
                Symbols.S32k3xxEmios.Value = true;
            }
        }
    }
}

internal sealed class S32k3xxFlexCANMenu : Menu
{
    public Config<bool> S32k3xxFlexcan0 { get; private set; } = null!;
    public Config<bool> S32k3xxFlexcan1 { get; private set; } = null!;
    public Config<bool> S32k3xxFlexcan2 { get; private set; } = null!;
    public Config<bool> S32k3xxFlexcan3 { get; private set; } = null!;
    public Config<bool> S32k3xxFlexcan4 { get; private set; } = null!;
    public Config<bool> S32k3xxFlexcan5 { get; private set; } = null!;
    public Config<bool> S32k3xxFlexcan6 { get; private set; } = null!;
    public Config<bool> S32k3xxFlexcan7 { get; private set; } = null!;

    internal S32k3xxFlexCANMenu() : base("FlexCAN")
    {
        S32k3xxFlexcan0 = this.Config<bool>("S32K3XX_FLEXCAN0")
            .Prompt("FlexCAN0")
            .Default(false);
        if (Symbols.S32k3xxFlexcan0.Value)
        {
            Symbols.S32k3xxFlexcan.Value = true;
        }

        S32k3xxFlexcan1 = this.Config<bool>("S32K3XX_FLEXCAN1")
            .Prompt("FlexCAN1")
            .Default(false);
        if (Symbols.S32k3xxFlexcan1.Value)
        {
            Symbols.S32k3xxFlexcan.Value = true;
        }

        S32k3xxFlexcan2 = this.Config<bool>("S32K3XX_FLEXCAN2")
            .Prompt("FlexCAN2")
            .Default(false);
        if (Symbols.S32k3xxFlexcan2.Value)
        {
            Symbols.S32k3xxFlexcan.Value = true;
        }

        if (Symbols.S32k3xxHaveFlexcan3.Value)
        {
            S32k3xxFlexcan3 = this.Config<bool>("S32K3XX_FLEXCAN3")
                .Prompt("FlexCAN3")
                .Default(false);
            if (Symbols.S32k3xxFlexcan3.Value)
            {
                Symbols.S32k3xxFlexcan.Value = true;
            }
        }

        if (Symbols.S32k3xxHaveFlexcan4.Value)
        {
            S32k3xxFlexcan4 = this.Config<bool>("S32K3XX_FLEXCAN4")
                .Prompt("FlexCAN4")
                .Default(false);
            if (Symbols.S32k3xxFlexcan4.Value)
            {
                Symbols.S32k3xxFlexcan.Value = true;
            }
        }

        if (Symbols.S32k3xxHaveFlexcan5.Value)
        {
            S32k3xxFlexcan5 = this.Config<bool>("S32K3XX_FLEXCAN5")
                .Prompt("FlexCAN5")
                .Default(false);
            if (Symbols.S32k3xxFlexcan5.Value)
            {
                Symbols.S32k3xxFlexcan.Value = true;
            }
        }

        if (Symbols.S32k3xxHaveFlexcan6.Value)
        {
            S32k3xxFlexcan6 = this.Config<bool>("S32K3XX_FLEXCAN6")
                .Prompt("FlexCAN6")
                .Default(false);
            if (Symbols.S32k3xxFlexcan6.Value)
            {
                Symbols.S32k3xxFlexcan.Value = true;
            }
        }

        if (Symbols.S32k3xxHaveFlexcan7.Value)
        {
            S32k3xxFlexcan7 = this.Config<bool>("S32K3XX_FLEXCAN7")
                .Prompt("FlexCAN7")
                .Default(false);
            if (Symbols.S32k3xxFlexcan7.Value)
            {
                Symbols.S32k3xxFlexcan.Value = true;
            }
        }
    }
}

internal sealed class S32k3xxLpi2cMenu : Menu
{
    public Config<bool> S32k3xxLpi2c0 { get; private set; } = null!;
    public Config<bool> S32k3xxLpi2c1 { get; private set; } = null!;

    internal S32k3xxLpi2cMenu() : base("LPI2C")
    {
        S32k3xxLpi2c0 = this.Config<bool>("S32K3XX_LPI2C0")
            .Prompt("LPI2C0")
            .Default(false);
        if (Symbols.S32k3xxLpi2c0.Value)
        {
            Symbols.S32k3xxLpi2c.Value = true;
        }

        S32k3xxLpi2c1 = this.Config<bool>("S32K3XX_LPI2C1")
            .Prompt("LPI2C1")
            .Default(false);
        if (Symbols.S32k3xxLpi2c1.Value)
        {
            Symbols.S32k3xxLpi2c.Value = true;
        }
    }
}

internal sealed class S32k3xxLpspiMenu : Menu
{
    public Config<bool> S32k3xxLpspi0 { get; private set; } = null!;
    public Config<bool> S32k3xxLpspi1 { get; private set; } = null!;
    public Config<bool> S32k3xxLpspi2 { get; private set; } = null!;
    public Config<bool> S32k3xxLpspi3 { get; private set; } = null!;
    public Config<bool> S32k3xxLpspi4 { get; private set; } = null!;
    public Config<bool> S32k3xxLpspi5 { get; private set; } = null!;

    internal S32k3xxLpspiMenu() : base("LPSPI")
    {
        S32k3xxLpspi0 = this.Config<bool>("S32K3XX_LPSPI0")
            .Prompt("LPSPI0")
            .Default(false);
        if (Symbols.S32k3xxLpspi0.Value)
        {
            Symbols.S32k3xxLpspi.Value = true;
        }

        S32k3xxLpspi1 = this.Config<bool>("S32K3XX_LPSPI1")
            .Prompt("LPSPI1")
            .Default(false);
        if (Symbols.S32k3xxLpspi1.Value)
        {
            Symbols.S32k3xxLpspi.Value = true;
        }

        S32k3xxLpspi2 = this.Config<bool>("S32K3XX_LPSPI2")
            .Prompt("LPSPI2")
            .Default(false);
        if (Symbols.S32k3xxLpspi2.Value)
        {
            Symbols.S32k3xxLpspi.Value = true;
        }

        S32k3xxLpspi3 = this.Config<bool>("S32K3XX_LPSPI3")
            .Prompt("LPSPI3")
            .Default(false);
        if (Symbols.S32k3xxLpspi3.Value)
        {
            Symbols.S32k3xxLpspi.Value = true;
        }

        if (Symbols.S32k3xxHaveLpspi4.Value)
        {
            S32k3xxLpspi4 = this.Config<bool>("S32K3XX_LPSPI4")
                .Prompt("LPSPI4")
                .Default(false);
            if (Symbols.S32k3xxLpspi4.Value)
            {
                Symbols.S32k3xxLpspi.Value = true;
            }
        }

        if (Symbols.S32k3xxHaveLpspi5.Value)
        {
            S32k3xxLpspi5 = this.Config<bool>("S32K3XX_LPSPI5")
                .Prompt("LPSPI5")
                .Default(false);
            if (Symbols.S32k3xxLpspi5.Value)
            {
                Symbols.S32k3xxLpspi.Value = true;
            }
        }
    }
}

internal sealed class S32k3xxLpuartMenu : Menu
{
    public Config<bool> S32k3xxLpuart0 { get; private set; } = null!;
    public Config<bool> S32k3xxLpuart1 { get; private set; } = null!;
    public Config<bool> S32k3xxLpuart2 { get; private set; } = null!;
    public Config<bool> S32k3xxLpuart3 { get; private set; } = null!;
    public Config<bool> S32k3xxLpuart4 { get; private set; } = null!;
    public Config<bool> S32k3xxLpuart5 { get; private set; } = null!;
    public Config<bool> S32k3xxLpuart6 { get; private set; } = null!;
    public Config<bool> S32k3xxLpuart7 { get; private set; } = null!;
    public Config<bool> S32k3xxLpuart8 { get; private set; } = null!;
    public Config<bool> S32k3xxLpuart9 { get; private set; } = null!;
    public Config<bool> S32k3xxLpuart10 { get; private set; } = null!;
    public Config<bool> S32k3xxLpuart11 { get; private set; } = null!;
    public Config<bool> S32k3xxLpuart12 { get; private set; } = null!;
    public Config<bool> S32k3xxLpuart13 { get; private set; } = null!;
    public Config<bool> S32k3xxLpuart14 { get; private set; } = null!;
    public Config<bool> S32k3xxLpuart15 { get; private set; } = null!;

    internal S32k3xxLpuartMenu() : base("LPUART")
    {
        S32k3xxLpuart0 = this.Config<bool>("S32K3XX_LPUART0")
            .Prompt("LPUART0")
            .Default(false);
        if (Symbols.S32k3xxLpuart0.Value)
        {
            Symbols.S32k3xxLpuart.Value = true;
            Symbols.Lpuart0Serialdriver.Value = true;
        }

        S32k3xxLpuart1 = this.Config<bool>("S32K3XX_LPUART1")
            .Prompt("LPUART1")
            .Default(false);
        if (Symbols.S32k3xxLpuart1.Value)
        {
            Symbols.S32k3xxLpuart.Value = true;
            Symbols.Lpuart1Serialdriver.Value = true;
        }

        S32k3xxLpuart2 = this.Config<bool>("S32K3XX_LPUART2")
            .Prompt("LPUART2")
            .Default(false);
        if (Symbols.S32k3xxLpuart2.Value)
        {
            Symbols.S32k3xxLpuart.Value = true;
            Symbols.Lpuart2Serialdriver.Value = true;
        }

        S32k3xxLpuart3 = this.Config<bool>("S32K3XX_LPUART3")
            .Prompt("LPUART3")
            .Default(false);
        if (Symbols.S32k3xxLpuart3.Value)
        {
            Symbols.S32k3xxLpuart.Value = true;
            Symbols.Lpuart3Serialdriver.Value = true;
        }

        if (Symbols.S32k3xxHaveLpuart4.Value)
        {
            S32k3xxLpuart4 = this.Config<bool>("S32K3XX_LPUART4")
                .Prompt("LPUART4")
                .Default(false);
            if (Symbols.S32k3xxLpuart4.Value)
            {
                Symbols.S32k3xxLpuart.Value = true;
                Symbols.Lpuart4Serialdriver.Value = true;
            }
        }

        if (Symbols.S32k3xxHaveLpuart5.Value)
        {
            S32k3xxLpuart5 = this.Config<bool>("S32K3XX_LPUART5")
                .Prompt("LPUART5")
                .Default(false);
            if (Symbols.S32k3xxLpuart5.Value)
            {
                Symbols.S32k3xxLpuart.Value = true;
                Symbols.Lpuart5Serialdriver.Value = true;
            }
        }

        if (Symbols.S32k3xxHaveLpuart6.Value)
        {
            S32k3xxLpuart6 = this.Config<bool>("S32K3XX_LPUART6")
                .Prompt("LPUART6")
                .Default(false);
            if (Symbols.S32k3xxLpuart6.Value)
            {
                Symbols.S32k3xxLpuart.Value = true;
                Symbols.Lpuart6Serialdriver.Value = true;
            }
        }

        if (Symbols.S32k3xxHaveLpuart7.Value)
        {
            S32k3xxLpuart7 = this.Config<bool>("S32K3XX_LPUART7")
                .Prompt("LPUART7")
                .Default(false);
            if (Symbols.S32k3xxLpuart7.Value)
            {
                Symbols.S32k3xxLpuart.Value = true;
                Symbols.Lpuart7Serialdriver.Value = true;
            }
        }

        if (Symbols.S32k3xxHaveLpuart8.Value)
        {
            S32k3xxLpuart8 = this.Config<bool>("S32K3XX_LPUART8")
                .Prompt("LPUART8")
                .Default(false);
            if (Symbols.S32k3xxLpuart8.Value)
            {
                Symbols.S32k3xxLpuart.Value = true;
                Symbols.Lpuart8Serialdriver.Value = true;
            }
        }

        if (Symbols.S32k3xxHaveLpuart9.Value)
        {
            S32k3xxLpuart9 = this.Config<bool>("S32K3XX_LPUART9")
                .Prompt("LPUART9")
                .Default(false);
            if (Symbols.S32k3xxLpuart9.Value)
            {
                Symbols.S32k3xxLpuart.Value = true;
                Symbols.Lpuart9Serialdriver.Value = true;
            }
        }

        if (Symbols.S32k3xxHaveLpuart10.Value)
        {
            S32k3xxLpuart10 = this.Config<bool>("S32K3XX_LPUART10")
                .Prompt("LPUART10")
                .Default(false);
            if (Symbols.S32k3xxLpuart10.Value)
            {
                Symbols.S32k3xxLpuart.Value = true;
                Symbols.Lpuart10Serialdriver.Value = true;
            }
        }

        if (Symbols.S32k3xxHaveLpuart11.Value)
        {
            S32k3xxLpuart11 = this.Config<bool>("S32K3XX_LPUART11")
                .Prompt("LPUART11")
                .Default(false);
            if (Symbols.S32k3xxLpuart11.Value)
            {
                Symbols.S32k3xxLpuart.Value = true;
                Symbols.Lpuart11Serialdriver.Value = true;
            }
        }

        if (Symbols.S32k3xxHaveLpuart12.Value)
        {
            S32k3xxLpuart12 = this.Config<bool>("S32K3XX_LPUART12")
                .Prompt("LPUART12")
                .Default(false);
            if (Symbols.S32k3xxLpuart12.Value)
            {
                Symbols.S32k3xxLpuart.Value = true;
                Symbols.Lpuart12Serialdriver.Value = true;
            }
        }

        if (Symbols.S32k3xxHaveLpuart13.Value)
        {
            S32k3xxLpuart13 = this.Config<bool>("S32K3XX_LPUART13")
                .Prompt("LPUART13")
                .Default(false);
            if (Symbols.S32k3xxLpuart13.Value)
            {
                Symbols.S32k3xxLpuart.Value = true;
                Symbols.Lpuart13Serialdriver.Value = true;
            }
        }

        if (Symbols.S32k3xxHaveLpuart14.Value)
        {
            S32k3xxLpuart14 = this.Config<bool>("S32K3XX_LPUART14")
                .Prompt("LPUART14")
                .Default(false);
            if (Symbols.S32k3xxLpuart14.Value)
            {
                Symbols.S32k3xxLpuart.Value = true;
                Symbols.Lpuart14Serialdriver.Value = true;
            }
        }

        if (Symbols.S32k3xxHaveLpuart15.Value)
        {
            S32k3xxLpuart15 = this.Config<bool>("S32K3XX_LPUART15")
                .Prompt("LPUART15")
                .Default(false);
            if (Symbols.S32k3xxLpuart15.Value)
            {
                Symbols.S32k3xxLpuart.Value = true;
                Symbols.Lpuart15Serialdriver.Value = true;
            }
        }
    }
}

internal sealed class S32k3xxLpi2c0ConfigurationMenu : Menu
{
    public Config<int> Lpi2c0Busyidle { get; private set; } = null!;
    public Config<bool> Lpi2c0Dma { get; private set; } = null!;
    public Config<int> Lpi2c0Filtscl { get; private set; } = null!;
    public Config<int> Lpi2c0Filtsda { get; private set; } = null!;

    internal S32k3xxLpi2c0ConfigurationMenu() : base("LPI2C0 Configuration")
    {
        Lpi2c0Busyidle = this.Config<int>("LPI2C0_BUSYIDLE")
            .Prompt("Bus idle timeout period in clock cycles")
            .Default(0);

        if (Symbols.S32k3xxLpi2cDma.Value)
        {
            Lpi2c0Dma = this.Config<bool>("LPI2C0_DMA")
                .Prompt("Enable DMA for I2C0")
                .Default(false);
        }

        Lpi2c0Filtscl = this.Config<int>("LPI2C0_FILTSCL")
            .Prompt("I2C master digital glitch filters for SCL input in clock cycles")
            .Default(0);

        Lpi2c0Filtsda = this.Config<int>("LPI2C0_FILTSDA")
            .Prompt("I2C master digital glitch filters for SDA input in clock cycles")
            .Default(0);
    }
}

internal sealed class S32k3xxLpi2c1ConfigurationMenu : Menu
{
    public Config<int> Lpi2c1Busyidle { get; private set; } = null!;
    public Config<bool> Lpi2c1Dma { get; private set; } = null!;
    public Config<int> Lpi2c1Filtscl { get; private set; } = null!;
    public Config<int> Lpi2c1Filtsda { get; private set; } = null!;

    internal S32k3xxLpi2c1ConfigurationMenu() : base("LPI2C1 Configuration")
    {
        Lpi2c1Busyidle = this.Config<int>("LPI2C1_BUSYIDLE")
            .Prompt("Bus idle timeout period in clock cycles")
            .Default(0);

        if (Symbols.S32k3xxLpi2cDma.Value)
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
}
