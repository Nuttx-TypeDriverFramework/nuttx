using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Arch.Arm.Src.Kinetis;

internal sealed class KinetisMenu : Menu
{
    public enum KinetisChipSelection { Mk20dn32vlh5, Mk20dx32vlh5, Mk20dn64vlh5, Mk20dx64vlh5, Mk20dn128vlh5, Mk20dx128vlh5, Mk20dx64vlh7, Mk20dx128vlh7, Mk20dx256vlh7, Mk28fn2m0vmi15, Mk28fn2m0cau15r, Mk40n512vlq100, Mk40n512vmd100, Mk40x128vlq100, Mk40x128vmd100, Mk40x256vlq100, Mk40x256vmd100, Mk60n256vlq100, Mk60n256vmd100, Mk60n512vll100, Mk60n512vlq100, Mk60n512vmd100, Mk60x256vlq100, Mk60x256vmd100, Mk60fn1m0vlq12, Mk64fn1m0vll12, Mk64fx512vll12, Mk64fx512vdc12, Mk64fn1m0vdc12, Mk64fx512vlq12, Mk64fx512vmd12, Mk64fn1m0vmd12, Mk66fx1m0vmd18, Mk66fn2m0vmd18, Mk66fx1m0vlq18, Mk66fn2m0vlq18 }
    public Choice<KinetisChipSelection> SelectedKinetisChipSelection { get; private set; } = null!;
    public Config<bool> KinetisHaveUart5 { get; private set; } = null!;
    public Config<bool> KinetisHaveLpuart0 { get; private set; } = null!;
    public Config<bool> KinetisHaveLpuart1 { get; private set; } = null!;
    public Config<bool> KinetisHaveLpuart2 { get; private set; } = null!;
    public Config<bool> KinetisHaveLpuart3 { get; private set; } = null!;
    public Config<bool> KinetisHaveLpuart4 { get; private set; } = null!;
    public Config<bool> KinetisSerialdriver { get; private set; } = null!;
    public Config<bool> KinetisLpuart { get; private set; } = null!;
    public Config<bool> KinetisUart { get; private set; } = null!;
    public Config<bool> ArchFamilyK20 { get; private set; } = null!;
    public Config<bool> ArchFamilyK28 { get; private set; } = null!;
    public Config<bool> ArchFamilyK40 { get; private set; } = null!;
    public Config<bool> ArchFamilyK60 { get; private set; } = null!;
    public Config<bool> ArchFamilyK64 { get; private set; } = null!;
    public Config<bool> ArchFamilyK66 { get; private set; } = null!;
    public KinetisPeripheralSupportMenu PeripheralSupport { get; private set; } = null!;
    public KinetisFtmPwmConfigurationMenu FtmPwmConfiguration { get; private set; } = null!;
    public KinetisGpioInterruptConfigurationMenu GpioInterruptConfiguration { get; private set; } = null!;
    public KinetisEthernetConfigurationMenu EthernetConfiguration { get; private set; } = null!;
    public KinetisFlexcan0ConfigurationMenu Flexcan0Configuration { get; private set; } = null!;
    public KinetisFlexcan1ConfigurationMenu Flexcan1Configuration { get; private set; } = null!;
    public KinetisSdhcConfigurationMenu SdhcConfiguration { get; private set; } = null!;
    public KinetisEDMAConfigurationMenu EDMAConfiguration { get; private set; } = null!;
    public KinetisSpiConfigurationMenu SpiConfiguration { get; private set; } = null!;
    public KinetisUsbHostControllerDriverHcdOptionsMenu UsbHostControllerDriverHcdOptions { get; private set; } = null!;
    public KinetisUartConfigurationMenu UartConfiguration { get; private set; } = null!;
    public KinetisLpuartConfigurationMenu LpuartConfiguration { get; private set; } = null!;
    public Config<bool> KinetisMergeTty { get; private set; } = null!;
    public Config<bool> KinetsLpuartLowest { get; private set; } = null!;

    internal KinetisMenu()
    {
        this.Comment("Kinetis Configuration Options");

        if (Symbols.ArchChipKinetis.Value)
        {
            SelectedKinetisChipSelection = this.Choice<KinetisChipSelection>(choice =>
            {
                choice.Prompt("Kinetis Chip Selection");
                choice.Default(KinetisChipSelection.Mk60n512vmd100);

                choice.Option(KinetisChipSelection.Mk20dn32vlh5, "ARCH_CHIP_MK20DN32VLH5", "MK20DN32VLH5");
                if (choice.Is(KinetisChipSelection.Mk20dn32vlh5))
                {
                    Symbols.ArchFamilyK20.Value = true;
                }

                choice.Option(KinetisChipSelection.Mk20dx32vlh5, "ARCH_CHIP_MK20DX32VLH5", "MK20DX32VLH5");
                if (choice.Is(KinetisChipSelection.Mk20dx32vlh5))
                {
                    Symbols.ArchFamilyK20.Value = true;
                }

                choice.Option(KinetisChipSelection.Mk20dn64vlh5, "ARCH_CHIP_MK20DN64VLH5", "MK20DN64VLH5");
                if (choice.Is(KinetisChipSelection.Mk20dn64vlh5))
                {
                    Symbols.ArchFamilyK20.Value = true;
                }

                choice.Option(KinetisChipSelection.Mk20dx64vlh5, "ARCH_CHIP_MK20DX64VLH5", "MK20DX64VLH5");
                if (choice.Is(KinetisChipSelection.Mk20dx64vlh5))
                {
                    Symbols.ArchFamilyK20.Value = true;
                }

                choice.Option(KinetisChipSelection.Mk20dn128vlh5, "ARCH_CHIP_MK20DN128VLH5", "MK20DN128VLH5");
                if (choice.Is(KinetisChipSelection.Mk20dn128vlh5))
                {
                    Symbols.ArchFamilyK20.Value = true;
                }

                choice.Option(KinetisChipSelection.Mk20dx128vlh5, "ARCH_CHIP_MK20DX128VLH5", "MK20DX128VLH5");
                if (choice.Is(KinetisChipSelection.Mk20dx128vlh5))
                {
                    Symbols.ArchFamilyK20.Value = true;
                }

                choice.Option(KinetisChipSelection.Mk20dx64vlh7, "ARCH_CHIP_MK20DX64VLH7", "MK20DX64VLH7");
                if (choice.Is(KinetisChipSelection.Mk20dx64vlh7))
                {
                    Symbols.ArchFamilyK20.Value = true;
                    Symbols.KinetisHaveI2c1.Value = true;
                }

                choice.Option(KinetisChipSelection.Mk20dx128vlh7, "ARCH_CHIP_MK20DX128VLH7", "MK20DX128VLH7");
                if (choice.Is(KinetisChipSelection.Mk20dx128vlh7))
                {
                    Symbols.ArchFamilyK20.Value = true;
                    Symbols.KinetisHaveI2c1.Value = true;
                }

                choice.Option(KinetisChipSelection.Mk20dx256vlh7, "ARCH_CHIP_MK20DX256VLH7", "MK20DX256VLH7");
                if (choice.Is(KinetisChipSelection.Mk20dx256vlh7))
                {
                    Symbols.ArchFamilyK20.Value = true;
                    Symbols.KinetisHaveI2c1.Value = true;
                }

                choice.Option(KinetisChipSelection.Mk28fn2m0vmi15, "ARCH_CHIP_MK28FN2M0VMI15", "MK28FN2M0VMI15");
                if (choice.Is(KinetisChipSelection.Mk28fn2m0vmi15))
                {
                    Symbols.ArchFamilyK28.Value = true;
                }

                choice.Option(KinetisChipSelection.Mk28fn2m0cau15r, "ARCH_CHIP_MK28FN2M0CAU15R", "MK28FN2M0CAU15R");
                if (choice.Is(KinetisChipSelection.Mk28fn2m0cau15r))
                {
                    Symbols.ArchFamilyK28.Value = true;
                }

                choice.Option(KinetisChipSelection.Mk40n512vlq100, "ARCH_CHIP_MK40N512VLQ100", "MK40N512VLQ100");
                if (choice.Is(KinetisChipSelection.Mk40n512vlq100))
                {
                    Symbols.ArchFamilyK40.Value = true;
                    Symbols.KinetisHaveI2c1.Value = true;
                }

                choice.Option(KinetisChipSelection.Mk40n512vmd100, "ARCH_CHIP_MK40N512VMD100", "MK40N512VMD100");
                if (choice.Is(KinetisChipSelection.Mk40n512vmd100))
                {
                    Symbols.ArchFamilyK40.Value = true;
                    Symbols.KinetisHaveI2c1.Value = true;
                }

                choice.Option(KinetisChipSelection.Mk40x128vlq100, "ARCH_CHIP_MK40X128VLQ100", "MK40X128VLQ100");
                if (choice.Is(KinetisChipSelection.Mk40x128vlq100))
                {
                    Symbols.ArchFamilyK40.Value = true;
                    Symbols.KinetisHaveI2c1.Value = true;
                }

                choice.Option(KinetisChipSelection.Mk40x128vmd100, "ARCH_CHIP_MK40X128VMD100", "MK40X128VMD100");
                if (choice.Is(KinetisChipSelection.Mk40x128vmd100))
                {
                    Symbols.ArchFamilyK40.Value = true;
                    Symbols.KinetisHaveI2c1.Value = true;
                }

                choice.Option(KinetisChipSelection.Mk40x256vlq100, "ARCH_CHIP_MK40X256VLQ100", "MK40X256VLQ100");
                if (choice.Is(KinetisChipSelection.Mk40x256vlq100))
                {
                    Symbols.ArchFamilyK40.Value = true;
                    Symbols.KinetisHaveI2c1.Value = true;
                }

                choice.Option(KinetisChipSelection.Mk40x256vmd100, "ARCH_CHIP_MK40X256VMD100", "MK40X256VMD100");
                if (choice.Is(KinetisChipSelection.Mk40x256vmd100))
                {
                    Symbols.ArchFamilyK40.Value = true;
                    Symbols.KinetisHaveI2c1.Value = true;
                }

                choice.Option(KinetisChipSelection.Mk60n256vlq100, "ARCH_CHIP_MK60N256VLQ100", "MK60N256VLQ100");
                if (choice.Is(KinetisChipSelection.Mk60n256vlq100))
                {
                    Symbols.ArchFamilyK60.Value = true;
                    Symbols.KinetisHaveI2c1.Value = true;
                }

                choice.Option(KinetisChipSelection.Mk60n256vmd100, "ARCH_CHIP_MK60N256VMD100", "MK60N256VMD100");
                if (choice.Is(KinetisChipSelection.Mk60n256vmd100))
                {
                    Symbols.ArchFamilyK60.Value = true;
                    Symbols.KinetisHaveI2c1.Value = true;
                    Symbols.KinetisHaveI2c2.Value = true;
                }

                choice.Option(KinetisChipSelection.Mk60n512vll100, "ARCH_CHIP_MK60N512VLL100", "MK60N512VLL100");
                if (choice.Is(KinetisChipSelection.Mk60n512vll100))
                {
                    Symbols.ArchFamilyK60.Value = true;
                    Symbols.KinetisHaveI2c1.Value = true;
                    Symbols.KinetisHaveI2c2.Value = true;
                }

                choice.Option(KinetisChipSelection.Mk60n512vlq100, "ARCH_CHIP_MK60N512VLQ100", "MK60N512VLQ100");
                if (choice.Is(KinetisChipSelection.Mk60n512vlq100))
                {
                    Symbols.ArchFamilyK60.Value = true;
                    Symbols.KinetisHaveI2c1.Value = true;
                    Symbols.KinetisHaveI2c2.Value = true;
                }

                choice.Option(KinetisChipSelection.Mk60n512vmd100, "ARCH_CHIP_MK60N512VMD100", "MK60N512VMD100");
                if (choice.Is(KinetisChipSelection.Mk60n512vmd100))
                {
                    Symbols.ArchFamilyK60.Value = true;
                    Symbols.KinetisHaveI2c1.Value = true;
                    Symbols.KinetisHaveI2c2.Value = true;
                }

                choice.Option(KinetisChipSelection.Mk60x256vlq100, "ARCH_CHIP_MK60X256VLQ100", "MK60X256VLQ100");
                if (choice.Is(KinetisChipSelection.Mk60x256vlq100))
                {
                    Symbols.ArchFamilyK60.Value = true;
                    Symbols.KinetisHaveI2c1.Value = true;
                    Symbols.KinetisHaveI2c2.Value = true;
                }

                choice.Option(KinetisChipSelection.Mk60x256vmd100, "ARCH_CHIP_MK60X256VMD100", "MK60X256VMD100");
                if (choice.Is(KinetisChipSelection.Mk60x256vmd100))
                {
                    Symbols.ArchFamilyK60.Value = true;
                    Symbols.KinetisHaveI2c1.Value = true;
                    Symbols.KinetisHaveI2c2.Value = true;
                }

                choice.Option(KinetisChipSelection.Mk60fn1m0vlq12, "ARCH_CHIP_MK60FN1M0VLQ12", "MK60FN1M0VLQ12");
                if (choice.Is(KinetisChipSelection.Mk60fn1m0vlq12))
                {
                    Symbols.ArchFamilyK60.Value = true;
                    Symbols.KinetisHaveI2c1.Value = true;
                    Symbols.KinetisHaveI2c2.Value = true;
                    Symbols.KinetisHaveSpi1.Value = true;
                    Symbols.KinetisHaveSpi2.Value = true;
                }

                choice.Option(KinetisChipSelection.Mk64fn1m0vll12, "ARCH_CHIP_MK64FN1M0VLL12", "MK64FN1M0VLL12");
                if (choice.Is(KinetisChipSelection.Mk64fn1m0vll12))
                {
                    Symbols.ArchFamilyK64.Value = true;
                    Symbols.KinetisHaveI2c1.Value = true;
                    Symbols.KinetisHaveI2c2.Value = true;
                    Symbols.KinetisHaveSpi1.Value = true;
                    Symbols.KinetisHaveSpi2.Value = true;
                }

                choice.Option(KinetisChipSelection.Mk64fx512vll12, "ARCH_CHIP_MK64FX512VLL12", "MK64FX512VLL12");
                if (choice.Is(KinetisChipSelection.Mk64fx512vll12))
                {
                    Symbols.ArchFamilyK64.Value = true;
                    Symbols.KinetisHaveI2c1.Value = true;
                    Symbols.KinetisHaveI2c2.Value = true;
                    Symbols.KinetisHaveSpi1.Value = true;
                    Symbols.KinetisHaveSpi2.Value = true;
                }

                choice.Option(KinetisChipSelection.Mk64fx512vdc12, "ARCH_CHIP_MK64FX512VDC12", "MK64FX512VDC12");
                if (choice.Is(KinetisChipSelection.Mk64fx512vdc12))
                {
                    Symbols.ArchFamilyK64.Value = true;
                    Symbols.KinetisHaveI2c1.Value = true;
                    Symbols.KinetisHaveI2c2.Value = true;
                    Symbols.KinetisHaveSpi1.Value = true;
                    Symbols.KinetisHaveSpi2.Value = true;
                }

                choice.Option(KinetisChipSelection.Mk64fn1m0vdc12, "ARCH_CHIP_MK64FN1M0VDC12", "MK64FN1M0VDC12");
                if (choice.Is(KinetisChipSelection.Mk64fn1m0vdc12))
                {
                    Symbols.ArchFamilyK64.Value = true;
                    Symbols.KinetisHaveI2c1.Value = true;
                    Symbols.KinetisHaveI2c2.Value = true;
                    Symbols.KinetisHaveSpi1.Value = true;
                    Symbols.KinetisHaveSpi2.Value = true;
                }

                choice.Option(KinetisChipSelection.Mk64fx512vlq12, "ARCH_CHIP_MK64FX512VLQ12", "MK64FX512VLQ12");
                if (choice.Is(KinetisChipSelection.Mk64fx512vlq12))
                {
                    Symbols.ArchFamilyK64.Value = true;
                    Symbols.KinetisHaveI2c1.Value = true;
                    Symbols.KinetisHaveI2c2.Value = true;
                    Symbols.KinetisHaveSpi1.Value = true;
                    Symbols.KinetisHaveSpi2.Value = true;
                }

                choice.Option(KinetisChipSelection.Mk64fx512vmd12, "ARCH_CHIP_MK64FX512VMD12", "MK64FX512VMD12");
                if (choice.Is(KinetisChipSelection.Mk64fx512vmd12))
                {
                    Symbols.ArchFamilyK64.Value = true;
                    Symbols.KinetisHaveI2c1.Value = true;
                    Symbols.KinetisHaveI2c2.Value = true;
                    Symbols.KinetisHaveSpi1.Value = true;
                    Symbols.KinetisHaveSpi2.Value = true;
                }

                choice.Option(KinetisChipSelection.Mk64fn1m0vmd12, "ARCH_CHIP_MK64FN1M0VMD12", "MK64FN1M0VMD12");
                if (choice.Is(KinetisChipSelection.Mk64fn1m0vmd12))
                {
                    Symbols.ArchFamilyK64.Value = true;
                    Symbols.KinetisHaveI2c1.Value = true;
                    Symbols.KinetisHaveI2c2.Value = true;
                    Symbols.KinetisHaveSpi1.Value = true;
                    Symbols.KinetisHaveSpi2.Value = true;
                }

                choice.Option(KinetisChipSelection.Mk66fx1m0vmd18, "ARCH_CHIP_MK66FX1M0VMD18", "MK66FX1M0VMD18");
                if (choice.Is(KinetisChipSelection.Mk66fx1m0vmd18))
                {
                    Symbols.ArchFamilyK66.Value = true;
                    Symbols.KinetisHaveI2c1.Value = true;
                    Symbols.KinetisHaveI2c2.Value = true;
                    Symbols.KinetisHaveI2c3.Value = true;
                    Symbols.KinetisHaveSpi1.Value = true;
                    Symbols.KinetisHaveSpi2.Value = true;
                }

                choice.Option(KinetisChipSelection.Mk66fn2m0vmd18, "ARCH_CHIP_MK66FN2M0VMD18", "MK66FN2M0VMD18");
                if (choice.Is(KinetisChipSelection.Mk66fn2m0vmd18))
                {
                    Symbols.ArchFamilyK66.Value = true;
                    Symbols.KinetisHaveI2c1.Value = true;
                    Symbols.KinetisHaveI2c2.Value = true;
                    Symbols.KinetisHaveI2c3.Value = true;
                    Symbols.KinetisHaveSpi1.Value = true;
                    Symbols.KinetisHaveSpi2.Value = true;
                }

                choice.Option(KinetisChipSelection.Mk66fx1m0vlq18, "ARCH_CHIP_MK66FX1M0VLQ18", "MK66FX1M0VLQ18");
                if (choice.Is(KinetisChipSelection.Mk66fx1m0vlq18))
                {
                    Symbols.ArchFamilyK66.Value = true;
                    Symbols.KinetisHaveI2c1.Value = true;
                    Symbols.KinetisHaveI2c2.Value = true;
                    Symbols.KinetisHaveI2c3.Value = true;
                    Symbols.KinetisHaveSpi1.Value = true;
                    Symbols.KinetisHaveSpi2.Value = true;
                }

                choice.Option(KinetisChipSelection.Mk66fn2m0vlq18, "ARCH_CHIP_MK66FN2M0VLQ18", "MK66FN2M0VLQ18");
                if (choice.Is(KinetisChipSelection.Mk66fn2m0vlq18))
                {
                    Symbols.ArchFamilyK66.Value = true;
                    Symbols.KinetisHaveI2c1.Value = true;
                    Symbols.KinetisHaveI2c2.Value = true;
                    Symbols.KinetisHaveI2c3.Value = true;
                    Symbols.KinetisHaveSpi1.Value = true;
                    Symbols.KinetisHaveSpi2.Value = true;
                }
            });
        }

        KinetisHaveUart5 = this.Config<bool>("KINETIS_HAVE_UART5")
            .Default(false);

        KinetisHaveLpuart0 = this.Config<bool>("KINETIS_HAVE_LPUART0")
            .Default(false);

        KinetisHaveLpuart1 = this.Config<bool>("KINETIS_HAVE_LPUART1")
            .Default(false);

        KinetisHaveLpuart2 = this.Config<bool>("KINETIS_HAVE_LPUART2")
            .Default(false);

        KinetisHaveLpuart3 = this.Config<bool>("KINETIS_HAVE_LPUART3")
            .Default(false);

        KinetisHaveLpuart4 = this.Config<bool>("KINETIS_HAVE_LPUART4")
            .Default(false);

        KinetisSerialdriver = this.Config<bool>("KINETIS_SERIALDRIVER")
            .Default(false);

        KinetisLpuart = this.Config<bool>("KINETIS_LPUART")
            .Default(false);
        if (Symbols.KinetisLpuart.Value)
        {
            Symbols.McuSerial.Value = true;
        }

        KinetisUart = this.Config<bool>("KINETIS_UART")
            .Default(false);
        if (Symbols.KinetisUart.Value)
        {
            Symbols.McuSerial.Value = true;
        }

        ArchFamilyK20 = this.Config<bool>("ARCH_FAMILY_K20")
            .Default(false);
        if (Symbols.ArchFamilyK20.Value)
        {
            Symbols.KinetisHaveUart5.Value = true;
        }

        ArchFamilyK28 = this.Config<bool>("ARCH_FAMILY_K28")
            .Default(false);
        if (Symbols.ArchFamilyK28.Value)
        {
            Symbols.KinetisHaveI2c1.Value = true;
            Symbols.KinetisHaveFtm3.Value = true;
            Symbols.KinetisHaveLpuart0.Value = true;
            Symbols.KinetisHaveLpuart1.Value = true;
            Symbols.KinetisHaveLpuart2.Value = true;
            Symbols.KinetisHaveLpuart3.Value = true;
            Symbols.KinetisHaveLpuart4.Value = true;
            Symbols.KinetisHaveTpm1.Value = true;
            Symbols.KinetisHaveTpm2.Value = true;
        }

        ArchFamilyK40 = this.Config<bool>("ARCH_FAMILY_K40")
            .Default(false);
        if (Symbols.ArchFamilyK40.Value)
        {
            Symbols.KinetisHaveUart5.Value = true;
        }

        ArchFamilyK60 = this.Config<bool>("ARCH_FAMILY_K60")
            .Default(false);
        if (Symbols.ArchFamilyK60.Value)
        {
            Symbols.KinetisHaveUart5.Value = true;
            Symbols.KinetisHaveFtm3.Value = true;
        }

        ArchFamilyK64 = this.Config<bool>("ARCH_FAMILY_K64")
            .Default(false);
        if (Symbols.ArchFamilyK64.Value)
        {
            Symbols.KinetisHaveFtm3.Value = true;
            Symbols.KinetisHaveUart5.Value = true;
        }

        ArchFamilyK66 = this.Config<bool>("ARCH_FAMILY_K66")
            .Default(false);
        if (Symbols.ArchFamilyK66.Value)
        {
            Symbols.KinetisHaveFtm3.Value = true;
            Symbols.KinetisHaveLpuart0.Value = true;
            Symbols.KinetisHaveTpm1.Value = true;
            Symbols.KinetisHaveTpm2.Value = true;
            Symbols.KinetisHaveDma.Value = true;
            Symbols.KinetisHaveFlexcan0.Value = true;
            Symbols.KinetisHaveFlexcan1.Value = true;
        }

        PeripheralSupport = this.Add(new KinetisPeripheralSupportMenu());

        if (Symbols.KinetisFtm0.Value || Symbols.KinetisFtm1.Value || Symbols.KinetisFtm2.Value || Symbols.KinetisFtm3.Value)
        {
            FtmPwmConfiguration = this.Add(new KinetisFtmPwmConfigurationMenu());
        }

        GpioInterruptConfiguration = this.Add(new KinetisGpioInterruptConfigurationMenu());

        if (Symbols.KinetisEnet.Value)
        {
            EthernetConfiguration = this.Add(new KinetisEthernetConfigurationMenu());
        }

        if (Symbols.KinetisFlexcan0.Value)
        {
            Flexcan0Configuration = this.Add(new KinetisFlexcan0ConfigurationMenu());
        }

        if (Symbols.KinetisFlexcan1.Value)
        {
            Flexcan1Configuration = this.Add(new KinetisFlexcan1ConfigurationMenu());
        }

        if (Symbols.KinetisSdhc.Value)
        {
            SdhcConfiguration = this.Add(new KinetisSdhcConfigurationMenu());
        }

        if (Symbols.KinetisEdma.Value)
        {
            EDMAConfiguration = this.Add(new KinetisEDMAConfigurationMenu());
        }

        if (Symbols.KinetisSpi.Value && Symbols.KinetisEdma.Value)
        {
            SpiConfiguration = this.Add(new KinetisSpiConfigurationMenu());
        }

        if (Symbols.KinetisUsbhs.Value && Symbols.Usbhost.Value)
        {
            UsbHostControllerDriverHcdOptions = this.Add(new KinetisUsbHostControllerDriverHcdOptionsMenu());
        }

        UartConfiguration = this.Add(new KinetisUartConfigurationMenu());

        LpuartConfiguration = this.Add(new KinetisLpuartConfigurationMenu());

        if (KinetisLpuart.Value)
        {
            KinetisMergeTty = this.Config<bool>("KINETIS_MERGE_TTY")
                .Prompt("Kinetis Merge TTY names for LPUARTS")
                .Default(false)
                .Help("Enable the merging of the TTY names when both LPUARTs and UARTs\nare defined.  When enabled, all both LPUARTS and UART types will be\nlisted as dev/ttySn. When disabled, LPUARTS willbe listed as\n/dev/ttyLPn and UARTs as /dev/ttySn see also (KINETS_LPUART_LOWEST)");
        }

        if (KinetisLpuart.Value && KinetisUart.Value)
        {
            if (KinetisMergeTty.Value)
            {
                KinetsLpuartLowest = this.Config<bool>("KINETS_LPUART_LOWEST")
                    .Prompt("Kinetis Order ttySn LPUARTs before UARTS")
                    .Default(false)
                    .Help("Used with KINETIS_MERGE_TTY, will set the order of ttySn assignments\nEnabled will order the LPUART's before the UARTS.");
            }
        }
    }
}

internal sealed class KinetisPeripheralSupportMenu : Menu
{
    public Config<bool> KinetisHaveFtm3 { get; private set; } = null!;
    public Config<bool> KinetisHaveDma { get; private set; } = null!;
    public Config<bool> KinetisSpi { get; private set; } = null!;
    public Config<bool> KinetisHaveI2c1 { get; private set; } = null!;
    public Config<bool> KinetisHaveI2c2 { get; private set; } = null!;
    public Config<bool> KinetisHaveI2c3 { get; private set; } = null!;
    public Config<bool> KinetisHaveSpi1 { get; private set; } = null!;
    public Config<bool> KinetisHaveSpi2 { get; private set; } = null!;
    public Config<bool> KinetisHaveTpm1 { get; private set; } = null!;
    public Config<bool> KinetisHaveTpm2 { get; private set; } = null!;
    public Config<bool> KinetisHaveFlexcan0 { get; private set; } = null!;
    public Config<bool> KinetisHaveFlexcan1 { get; private set; } = null!;
    public Config<bool> KinetisTrace { get; private set; } = null!;
    public Config<bool> KinetisFlexbus { get; private set; } = null!;
    public Config<bool> KinetisUart0 { get; private set; } = null!;
    public Config<bool> KinetisUart1 { get; private set; } = null!;
    public Config<bool> KinetisUart2 { get; private set; } = null!;
    public Config<bool> KinetisUart3 { get; private set; } = null!;
    public Config<bool> KinetisUart4 { get; private set; } = null!;
    public Config<bool> KinetisUart5 { get; private set; } = null!;
    public Config<bool> KinetisLpuart0 { get; private set; } = null!;
    public Config<bool> KinetisLpuart1 { get; private set; } = null!;
    public Config<bool> KinetisLpuart2 { get; private set; } = null!;
    public Config<bool> KinetisLpuart3 { get; private set; } = null!;
    public Config<bool> KinetisLpuart4 { get; private set; } = null!;
    public Config<bool> KinetisEnet { get; private set; } = null!;
    public Config<bool> KinetisRngb { get; private set; } = null!;
    public Config<bool> KinetisFlexcan { get; private set; } = null!;
    public Config<bool> KinetisFlexcan0 { get; private set; } = null!;
    public Config<bool> KinetisFlexcan1 { get; private set; } = null!;
    public Config<bool> KinetisSpi0 { get; private set; } = null!;
    public Config<bool> KinetisSpi1 { get; private set; } = null!;
    public Config<bool> KinetisSpi2 { get; private set; } = null!;
    public Config<bool> KinetisI2c0 { get; private set; } = null!;
    public Config<bool> KinetisI2c1 { get; private set; } = null!;
    public Config<bool> KinetisI2c2 { get; private set; } = null!;
    public Config<bool> KinetisI2c3 { get; private set; } = null!;
    public Config<bool> KinetisI2s { get; private set; } = null!;
    public Config<bool> KinetisDac0 { get; private set; } = null!;
    public Config<bool> KinetisDac1 { get; private set; } = null!;
    public Config<bool> KinetisAdc0 { get; private set; } = null!;
    public Config<bool> KinetisAdc1 { get; private set; } = null!;
    public Config<bool> KinetisCmp { get; private set; } = null!;
    public Config<bool> KinetisVref { get; private set; } = null!;
    public Config<bool> KinetisSdhc { get; private set; } = null!;
    public Config<bool> KinetisFtm0 { get; private set; } = null!;
    public Config<bool> KinetisFtm1 { get; private set; } = null!;
    public Config<bool> KinetisFtm2 { get; private set; } = null!;
    public Config<bool> KinetisFtm3 { get; private set; } = null!;
    public Config<bool> KinetisTpm1 { get; private set; } = null!;
    public Config<bool> KinetisTpm2 { get; private set; } = null!;
    public Config<bool> KinetisPit { get; private set; } = null!;
    public Config<bool> KinetisPitCh0 { get; private set; } = null!;
    public Config<bool> KinetisPitCh1 { get; private set; } = null!;
    public Config<bool> KinetisPitCh2 { get; private set; } = null!;
    public Config<bool> KinetisPitCh3 { get; private set; } = null!;
    public Config<bool> KinetisLptmr0 { get; private set; } = null!;
    public Config<bool> KinetisLptmr1 { get; private set; } = null!;
    public Config<bool> KinetisRtc { get; private set; } = null!;
    public Config<bool> KinetisSlcd { get; private set; } = null!;
    public Config<bool> KinetisEwm { get; private set; } = null!;
    public Config<bool> KinetisCmt { get; private set; } = null!;
    public Config<bool> KinetisUsbhs { get; private set; } = null!;
    public Config<bool> KinetisUsbotg { get; private set; } = null!;
    public Config<bool> KinetisUsbdcd { get; private set; } = null!;
    public Config<bool> KinetisLlwu { get; private set; } = null!;
    public Config<bool> KinetisTsi { get; private set; } = null!;
    public Config<bool> KinetisFtfl { get; private set; } = null!;
    public Config<bool> KinetisEdma { get; private set; } = null!;
    public Config<bool> KinetisCrc { get; private set; } = null!;
    public Config<bool> KinetisPdb { get; private set; } = null!;

    internal KinetisPeripheralSupportMenu() : base("Kinetis Peripheral Support")
    {
        KinetisHaveFtm3 = this.Config<bool>("KINETIS_HAVE_FTM3")
            .Default(false);

        KinetisHaveDma = this.Config<bool>("KINETIS_HAVE_DMA")
            .Default(false);

        KinetisSpi = this.Config<bool>("KINETIS_SPI")
            .Default(false);
        if (Symbols.KinetisSpi.Value)
        {
            Symbols.Spi.Value = true;
        }

        KinetisHaveI2c1 = this.Config<bool>("KINETIS_HAVE_I2C1")
            .Default(false);

        KinetisHaveI2c2 = this.Config<bool>("KINETIS_HAVE_I2C2")
            .Default(false);

        KinetisHaveI2c3 = this.Config<bool>("KINETIS_HAVE_I2C3")
            .Default(false);

        KinetisHaveSpi1 = this.Config<bool>("KINETIS_HAVE_SPI1")
            .Default(false);

        KinetisHaveSpi2 = this.Config<bool>("KINETIS_HAVE_SPI2")
            .Default(false);

        KinetisHaveTpm1 = this.Config<bool>("KINETIS_HAVE_TPM1")
            .Default(false);

        KinetisHaveTpm2 = this.Config<bool>("KINETIS_HAVE_TPM2")
            .Default(false);

        KinetisHaveFlexcan0 = this.Config<bool>("KINETIS_HAVE_FLEXCAN0")
            .Default(false);

        KinetisHaveFlexcan1 = this.Config<bool>("KINETIS_HAVE_FLEXCAN1")
            .Default(false);

        KinetisTrace = this.Config<bool>("KINETIS_TRACE")
            .Prompt("Trace")
            .Default(false)
            .Help("Enable trace clocking on power up.");

        KinetisFlexbus = this.Config<bool>("KINETIS_FLEXBUS")
            .Prompt("FlexBus")
            .Default(false)
            .Help("Enable flexbus clocking on power up.");

        KinetisUart0 = this.Config<bool>("KINETIS_UART0")
            .Prompt("UART0")
            .Default(false)
            .Help("Support UART0");
        if (Symbols.KinetisUart0.Value)
        {
            Symbols.Uart0Serialdriver.Value = true;
            Symbols.KinetisUart.Value = true;
            Symbols.KinetisSerialdriver.Value = true;
            Symbols.ArchHaveSerialTermios.Value = true;
        }

        KinetisUart1 = this.Config<bool>("KINETIS_UART1")
            .Prompt("UART1")
            .Default(false)
            .Help("Support UART1");
        if (Symbols.KinetisUart1.Value)
        {
            Symbols.Uart1Serialdriver.Value = true;
            Symbols.KinetisUart.Value = true;
            Symbols.KinetisSerialdriver.Value = true;
            Symbols.ArchHaveSerialTermios.Value = true;
        }

        KinetisUart2 = this.Config<bool>("KINETIS_UART2")
            .Prompt("UART2")
            .Default(false)
            .Help("Support UART2");
        if (Symbols.KinetisUart2.Value)
        {
            Symbols.Uart2Serialdriver.Value = true;
            Symbols.KinetisUart.Value = true;
            Symbols.KinetisSerialdriver.Value = true;
            Symbols.ArchHaveSerialTermios.Value = true;
        }

        KinetisUart3 = this.Config<bool>("KINETIS_UART3")
            .Prompt("UART3")
            .Default(false)
            .Help("Support UART3");
        if (Symbols.KinetisUart3.Value)
        {
            Symbols.Uart3Serialdriver.Value = true;
            Symbols.KinetisUart.Value = true;
            Symbols.KinetisSerialdriver.Value = true;
            Symbols.ArchHaveSerialTermios.Value = true;
        }

        KinetisUart4 = this.Config<bool>("KINETIS_UART4")
            .Prompt("UART4")
            .Default(false)
            .Help("Support UART4");
        if (Symbols.KinetisUart4.Value)
        {
            Symbols.Uart4Serialdriver.Value = true;
            Symbols.KinetisUart.Value = true;
            Symbols.KinetisSerialdriver.Value = true;
            Symbols.ArchHaveSerialTermios.Value = true;
        }

        if (Symbols.KinetisHaveUart5.Value)
        {
            KinetisUart5 = this.Config<bool>("KINETIS_UART5")
                .Prompt("UART5")
                .Default(false)
                .Help("Support UART5");
            if (Symbols.KinetisUart5.Value)
            {
                Symbols.Uart5Serialdriver.Value = true;
                Symbols.KinetisUart.Value = true;
                Symbols.KinetisSerialdriver.Value = true;
                Symbols.ArchHaveSerialTermios.Value = true;
            }
        }

        if (Symbols.KinetisHaveLpuart0.Value)
        {
            KinetisLpuart0 = this.Config<bool>("KINETIS_LPUART0")
                .Prompt("Low power LPUART0")
                .Default(false)
                .Help("Support the low power UART0");
            if (Symbols.KinetisLpuart0.Value)
            {
                Symbols.Lpuart0Serialdriver.Value = true;
                Symbols.KinetisLpuart.Value = true;
                Symbols.KinetisSerialdriver.Value = true;
                Symbols.ArchHaveSerialTermios.Value = true;
            }
        }

        if (Symbols.KinetisHaveLpuart1.Value)
        {
            KinetisLpuart1 = this.Config<bool>("KINETIS_LPUART1")
                .Prompt("Low power LPUART1")
                .Default(false)
                .Help("Support the low power UART1");
            if (Symbols.KinetisLpuart1.Value)
            {
                Symbols.Lpuart1Serialdriver.Value = true;
                Symbols.KinetisLpuart.Value = true;
                Symbols.KinetisSerialdriver.Value = true;
                Symbols.ArchHaveSerialTermios.Value = true;
            }
        }

        if (Symbols.KinetisHaveLpuart2.Value)
        {
            KinetisLpuart2 = this.Config<bool>("KINETIS_LPUART2")
                .Prompt("Low power LPUART2")
                .Default(false)
                .Help("Support the low power UART2");
            if (Symbols.KinetisLpuart2.Value)
            {
                Symbols.Lpuart2Serialdriver.Value = true;
                Symbols.KinetisLpuart.Value = true;
                Symbols.KinetisSerialdriver.Value = true;
                Symbols.ArchHaveSerialTermios.Value = true;
            }
        }

        if (Symbols.KinetisHaveLpuart3.Value)
        {
            KinetisLpuart3 = this.Config<bool>("KINETIS_LPUART3")
                .Prompt("Low power LPUART3")
                .Default(false)
                .Help("Support the low power UART3");
            if (Symbols.KinetisLpuart3.Value)
            {
                Symbols.Lpuart3Serialdriver.Value = true;
                Symbols.KinetisLpuart.Value = true;
                Symbols.KinetisSerialdriver.Value = true;
                Symbols.ArchHaveSerialTermios.Value = true;
            }
        }

        if (Symbols.KinetisHaveLpuart4.Value)
        {
            KinetisLpuart4 = this.Config<bool>("KINETIS_LPUART4")
                .Prompt("Low power LPUART4")
                .Default(false)
                .Help("Support the low power UART4");
            if (Symbols.KinetisLpuart4.Value)
            {
                Symbols.Lpuart4Serialdriver.Value = true;
                Symbols.KinetisLpuart.Value = true;
                Symbols.KinetisSerialdriver.Value = true;
                Symbols.ArchHaveSerialTermios.Value = true;
            }
        }

        if (Symbols.ArchFamilyK60.Value || Symbols.ArchFamilyK64.Value || Symbols.ArchFamilyK66.Value)
        {
            KinetisEnet = this.Config<bool>("KINETIS_ENET")
                .Prompt("Ethernet")
                .Default(false)
                .Help("Support Ethernet (K6x only)");
            if (Symbols.KinetisEnet.Value)
            {
                Symbols.ArchHavePhy.Value = true;
                Symbols.ArchHaveNetdevStatistics.Value = true;
                Symbols.Net.Value = true;
                Symbols.Netdevices.Value = true;
            }
        }

        if (Symbols.ArchFamilyK60.Value || Symbols.ArchFamilyK64.Value || Symbols.ArchFamilyK66.Value)
        {
            KinetisRngb = this.Config<bool>("KINETIS_RNGB")
                .Prompt("Random number generator")
                .Default(false)
                .Help("Support the random number generator(K6x only)");
            if (Symbols.KinetisRngb.Value)
            {
                Symbols.ArchHaveRng.Value = true;
            }
        }

        KinetisFlexcan = this.Config<bool>("KINETIS_FLEXCAN")
            .Default(false);

        KinetisFlexcan0 = this.Config<bool>("KINETIS_FLEXCAN0")
            .Prompt("FLEXCAN0")
            .Default(false)
            .Help("Support FlexCAN0");
        if (Symbols.KinetisFlexcan0.Value)
        {
            Symbols.KinetisFlexcan.Value = true;
            Symbols.NetCanHaveTxDeadline.Value = true;
        }

        KinetisFlexcan1 = this.Config<bool>("KINETIS_FLEXCAN1")
            .Prompt("FLEXCAN1")
            .Default(false)
            .Help("Support FlexCAN1");
        if (Symbols.KinetisFlexcan1.Value)
        {
            Symbols.KinetisFlexcan.Value = true;
            Symbols.NetCanHaveTxDeadline.Value = true;
        }

        KinetisSpi0 = this.Config<bool>("KINETIS_SPI0")
            .Prompt("SPI0")
            .Default(false)
            .Help("Support SPI0");
        if (Symbols.KinetisSpi0.Value)
        {
            Symbols.KinetisSpi.Value = true;
        }

        if (KinetisHaveSpi1.Value)
        {
            KinetisSpi1 = this.Config<bool>("KINETIS_SPI1")
                .Prompt("SPI1")
                .Default(false)
                .Help("Support SPI1");
            if (Symbols.KinetisSpi1.Value)
            {
                Symbols.KinetisSpi.Value = true;
            }
        }

        if (KinetisHaveSpi2.Value)
        {
            KinetisSpi2 = this.Config<bool>("KINETIS_SPI2")
                .Prompt("SPI2")
                .Default(false)
                .Help("Support SPI2");
            if (Symbols.KinetisSpi2.Value)
            {
                Symbols.KinetisSpi.Value = true;
            }
        }

        KinetisI2c0 = this.Config<bool>("KINETIS_I2C0")
            .Prompt("I2C0")
            .Default(false)
            .Help("Support I2C0");
        if (Symbols.KinetisI2c0.Value)
        {
            Symbols.I2c.Value = true;
        }

        if (KinetisHaveI2c1.Value)
        {
            KinetisI2c1 = this.Config<bool>("KINETIS_I2C1")
                .Prompt("I2C1")
                .Default(false)
                .Help("Support I2C1");
            if (Symbols.KinetisI2c1.Value)
            {
                Symbols.I2c.Value = true;
            }
        }

        if (KinetisHaveI2c2.Value)
        {
            KinetisI2c2 = this.Config<bool>("KINETIS_I2C2")
                .Prompt("I2C2")
                .Default(false)
                .Help("Support I2C2");
            if (Symbols.KinetisI2c2.Value)
            {
                Symbols.I2c.Value = true;
            }
        }

        if (KinetisHaveI2c3.Value)
        {
            KinetisI2c3 = this.Config<bool>("KINETIS_I2C3")
                .Prompt("I2C3")
                .Default(false)
                .Help("Support I2C3");
            if (Symbols.KinetisI2c3.Value)
            {
                Symbols.I2c.Value = true;
            }
        }

        KinetisI2s = this.Config<bool>("KINETIS_I2S")
            .Prompt("I2S")
            .Default(false)
            .Help("Support I2S");

        KinetisDac0 = this.Config<bool>("KINETIS_DAC0")
            .Prompt("DAC0")
            .Default(false)
            .Help("Support DAC0");
        if (Symbols.KinetisDac0.Value)
        {
            Symbols.Analog.Value = true;
            Symbols.Dac.Value = true;
        }

        KinetisDac1 = this.Config<bool>("KINETIS_DAC1")
            .Prompt("DAC1")
            .Default(false)
            .Help("Support DAC1");
        if (Symbols.KinetisDac1.Value)
        {
            Symbols.Analog.Value = true;
            Symbols.Dac.Value = true;
        }

        KinetisAdc0 = this.Config<bool>("KINETIS_ADC0")
            .Prompt("ADC0")
            .Default(false)
            .Help("Support ADC0");

        KinetisAdc1 = this.Config<bool>("KINETIS_ADC1")
            .Prompt("ADC1")
            .Default(false)
            .Help("Support ADC1");

        KinetisCmp = this.Config<bool>("KINETIS_CMP")
            .Prompt("CMP")
            .Default(false)
            .Help("Support CMP");

        KinetisVref = this.Config<bool>("KINETIS_VREF")
            .Prompt("VREF")
            .Default(false)
            .Help("Support VREF");

        KinetisSdhc = this.Config<bool>("KINETIS_SDHC")
            .Prompt("SDHC")
            .Default(false)
            .Help("Support SD host controller");
        if (Symbols.KinetisSdhc.Value)
        {
            Symbols.ArchHaveSdio.Value = true;
        }

        KinetisFtm0 = this.Config<bool>("KINETIS_FTM0")
            .Prompt("FTM0")
            .Default(false)
            .Help("Support FlexTimer 0");

        KinetisFtm1 = this.Config<bool>("KINETIS_FTM1")
            .Prompt("FTM1")
            .Default(false)
            .Help("Support FlexTimer 1");

        KinetisFtm2 = this.Config<bool>("KINETIS_FTM2")
            .Prompt("FTM2")
            .Default(false)
            .Help("Support FlexTimer 2");

        if (KinetisHaveFtm3.Value)
        {
            KinetisFtm3 = this.Config<bool>("KINETIS_FTM3")
                .Prompt("FTM3")
                .Default(false)
                .Help("Support FlexTimer 3");
        }

        if (KinetisHaveTpm1.Value)
        {
            KinetisTpm1 = this.Config<bool>("KINETIS_TPM1")
                .Prompt("TPM1")
                .Default(false)
                .Help("Support TPM module 1");
        }

        if (KinetisHaveTpm2.Value)
        {
            KinetisTpm2 = this.Config<bool>("KINETIS_TPM2")
                .Prompt("TPM2")
                .Default(false)
                .Help("Support TPM module 2");
        }

        KinetisPit = this.Config<bool>("KINETIS_PIT")
            .Prompt("Periodic Interrupt Timer (PIT)")
            .Default(false)
            .Help("Support for Periodic Interrupt Timer (PIT).\n\nFrom the Reference Manual:\n\n        The PIT module is an array of timers that can be\n        used to raise interrupts and trigger DMA channels.\n\nCurrently, PIT is used for oneshot lower half driver.");
        if (Symbols.KinetisPit.Value)
        {
            Symbols.Oneshot.Value = true;
            Symbols.OneshotCount.Value = true;
        }

        if (KinetisPit.Value)
        {
            KinetisPitCh0 = this.Config<bool>("KINETIS_PIT_CH0")
                .Prompt("Channel 0")
                .Default(false)
                .Help("Enable Channel 0 of the Periodic Interrupt Timer (PIT).");
        }

        if (KinetisPit.Value)
        {
            KinetisPitCh1 = this.Config<bool>("KINETIS_PIT_CH1")
                .Prompt("Channel 1")
                .Default(false)
                .Help("Enable Channel 1 of the Periodic Interrupt Timer (PIT).");
        }

        if (KinetisPit.Value)
        {
            KinetisPitCh2 = this.Config<bool>("KINETIS_PIT_CH2")
                .Prompt("Channel 2")
                .Default(false)
                .Help("Enable Channel 2 of the Periodic Interrupt Timer (PIT).");
        }

        if (KinetisPit.Value)
        {
            KinetisPitCh3 = this.Config<bool>("KINETIS_PIT_CH3")
                .Prompt("Channel 3")
                .Default(false)
                .Help("Enable Channel 3 of the Periodic Interrupt Timer (PIT).");
        }

        KinetisLptmr0 = this.Config<bool>("KINETIS_LPTMR0")
            .Prompt("Low power timer 0 (LPTMR0)")
            .Default(false)
            .Help("Support the low power timer 0");

        if (Symbols.KinetisHaveLptmr1.Raw)
        {
            KinetisLptmr1 = this.Config<bool>("KINETIS_LPTMR1")
                .Prompt("Low power timer 0 (LPTMR1)")
                .Default(false)
                .Help("Support the low power timer 1");
        }

        KinetisRtc = this.Config<bool>("KINETIS_RTC")
            .Prompt("RTC")
            .Default(false)
            .Help("Support RTC");

        if (Symbols.ArchFamilyK40.Value)
        {
            KinetisSlcd = this.Config<bool>("KINETIS_SLCD")
                .Prompt("Segment LCD (SLCD)")
                .Default(false)
                .Help("Support the segment LCD (K40 only)");
        }

        KinetisEwm = this.Config<bool>("KINETIS_EWM")
            .Prompt("External watchdog (WVM)")
            .Default(false)
            .Help("Support the external watchdog");

        KinetisCmt = this.Config<bool>("KINETIS_CMT")
            .Prompt("Carrier modulator transmitter (CMT)")
            .Default(false)
            .Help("Support Carrier Modulator Transmitter");

        KinetisUsbhs = this.Config<bool>("KINETIS_USBHS")
            .Prompt("USB HS")
            .Default(false)
            .Help("Support USB HIGH SPEED (see also USBHOST and USBDEV)");
        if (Symbols.KinetisUsbhs.Value)
        {
            if (Symbols.Usbhost.Value)
            {
                Symbols.UsbhostHaveAsynch.Value = true;
            }
            Symbols.UsbhostAsynch.Value = true;
        }

        KinetisUsbotg = this.Config<bool>("KINETIS_USBOTG")
            .Prompt("USB OTG")
            .Default(false)
            .Help("Support USB OTG (see also USBHOST and USBDEV)");

        KinetisUsbdcd = this.Config<bool>("KINETIS_USBDCD")
            .Prompt("USB device controller")
            .Default(false)
            .Help("Support the USB Device Charger Detection module");

        KinetisLlwu = this.Config<bool>("KINETIS_LLWU")
            .Prompt("Low leakage wake-up unit (LLWU)")
            .Default(false)
            .Help("Support the Low Leakage Wake-Up Unit");

        KinetisTsi = this.Config<bool>("KINETIS_TSI")
            .Prompt("Touchscreen interface (TSI)")
            .Default(false)
            .Help("Support the touch screeen interface");

        KinetisFtfl = this.Config<bool>("KINETIS_FTFL")
            .Prompt("FLASH (FTFL)")
            .Default(false)
            .Help("Support FLASH");

        if (KinetisHaveDma.Value)
        {
            KinetisEdma = this.Config<bool>("KINETIS_EDMA")
                .Prompt("eDMA")
                .Default(false)
                .Help("Support DMA");
            if (Symbols.KinetisEdma.Value)
            {
                Symbols.ArchDma.Value = true;
            }
        }

        KinetisCrc = this.Config<bool>("KINETIS_CRC")
            .Prompt("CRC")
            .Default(false)
            .Help("Support CRC");

        KinetisPdb = this.Config<bool>("KINETIS_PDB")
            .Prompt("Programmable delay block (PDB)")
            .Default(false)
            .Help("Support the Programmable Delay Block");
    }
}

internal sealed class KinetisFtmPwmConfigurationMenu : Menu
{
    public Config<bool> KinetisFtm0Pwm { get; private set; } = null!;
    public Config<int> KinetisFtm0Channel { get; private set; } = null!;
    public Config<bool> KinetisFtm1Pwm { get; private set; } = null!;
    public Config<int> KinetisFtm1Channel { get; private set; } = null!;
    public Config<bool> KinetisFtm2Pwm { get; private set; } = null!;
    public Config<int> KinetisFtm2Channel { get; private set; } = null!;
    public Config<bool> KinetisFtm3Pwm { get; private set; } = null!;
    public Config<int> KinetisFtm3Channel { get; private set; } = null!;

    internal KinetisFtmPwmConfigurationMenu() : base("Kinetis FTM PWM Configuration")
    {
        if (Symbols.KinetisFtm0.Value)
        {
            KinetisFtm0Pwm = this.Config<bool>("KINETIS_FTM0_PWM")
                .Prompt("FTM0 PWM")
                .Default(false)
                .Help("Reserve timer 0 for use by PWM\n\nTimer devices may be used for different purposes.  One special\npurpose is to generate modulated outputs for such things as motor\ncontrol.  If KINETIS_FTM0 is defined then THIS following may also be\ndefined to indicate that the timer is intended to be used for pulsed\noutput modulation.");
        }

        if (KinetisFtm0Pwm.Value)
        {
            KinetisFtm0Channel = this.Config<int>("KINETIS_FTM0_CHANNEL")
                .Prompt("FTM0 PWM Output Channel")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("7"))
                .Help("If FTM0 is enabled for PWM usage, you also need specifies the timer output\nchannel {0,..,7}");
        }

        if (Symbols.KinetisFtm1.Value)
        {
            KinetisFtm1Pwm = this.Config<bool>("KINETIS_FTM1_PWM")
                .Prompt("FTM1 PWM")
                .Default(false)
                .Help("Reserve timer 1 for use by PWM\n\nTimer devices may be used for different purposes.  One special purpose is\nto generate modulated outputs for such things as motor control.  If KINETIS_FTM1\nis defined then THIS following may also be defined to indicate that\nthe timer is intended to be used for pulsed output modulation.");
        }

        if (KinetisFtm1Pwm.Value)
        {
            KinetisFtm1Channel = this.Config<int>("KINETIS_FTM1_CHANNEL")
                .Prompt("FTM1 PWM Output Channel")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("If FTM1 is enabled for PWM usage, you also need specifies the timer output\nchannel {0,..,1}");
        }

        if (Symbols.KinetisFtm2.Value)
        {
            KinetisFtm2Pwm = this.Config<bool>("KINETIS_FTM2_PWM")
                .Prompt("FTM2 PWM")
                .Default(false)
                .Help("Reserve timer 2 for use by PWM\n\nTimer devices may be used for different purposes.  One special purpose is\nto generate modulated outputs for such things as motor control.  If KINETIS_FTM2\nis defined then THIS following may also be defined to indicate that\nthe timer is intended to be used for pulsed output modulation.");
        }

        if (KinetisFtm2Pwm.Value)
        {
            KinetisFtm2Channel = this.Config<int>("KINETIS_FTM2_CHANNEL")
                .Prompt("FTM2 PWM Output Channel")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("If FTM2 is enabled for PWM usage, you also need specifies the timer output\nchannel {0,..,1}");
        }

        if (Symbols.KinetisFtm3.Value)
        {
            KinetisFtm3Pwm = this.Config<bool>("KINETIS_FTM3_PWM")
                .Prompt("FTM3 PWM")
                .Default(false)
                .Help("Reserve timer 3 for use by PWM\n\nTimer devices may be used for different purposes.  One special purpose is\nto generate modulated outputs for such things as motor control.  If KINETIS_FTM3\nis defined then THIS following may also be defined to indicate that\nthe timer is intended to be used for pulsed output modulation.");
        }

        if (KinetisFtm3Pwm.Value)
        {
            KinetisFtm3Channel = this.Config<int>("KINETIS_FTM3_CHANNEL")
                .Prompt("FTM3 PWM Output Channel")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("7"))
                .Help("If FTM3 is enabled for PWM usage, you also need specifies the timer output\nchannel {0,..,7}");
        }
    }
}

internal sealed class KinetisGpioInterruptConfigurationMenu : Menu
{
    public Config<bool> KinetisGpioirq { get; private set; } = null!;
    public Config<bool> KinetisPortaints { get; private set; } = null!;
    public Config<bool> KinetisPortbints { get; private set; } = null!;
    public Config<bool> KinetisPortcints { get; private set; } = null!;
    public Config<bool> KinetisPortdints { get; private set; } = null!;
    public Config<bool> KinetisPorteints { get; private set; } = null!;

    internal KinetisGpioInterruptConfigurationMenu() : base("Kinetis GPIO Interrupt Configuration")
    {
        KinetisGpioirq = this.Config<bool>("KINETIS_GPIOIRQ")
            .Prompt("GPIO pin interrupts")
            .Help("Enable support for interrupting GPIO pins");

        if (KinetisGpioirq.Value)
        {
            KinetisPortaints = this.Config<bool>("KINETIS_PORTAINTS")
                .Prompt("GPIOA interrupts")
                .Help("Enable support for 32 interrupts from GPIO port A pins");

            KinetisPortbints = this.Config<bool>("KINETIS_PORTBINTS")
                .Prompt("GPIOB interrupts")
                .Help("Enable support for 32 interrupts from GPIO port B pins");

            KinetisPortcints = this.Config<bool>("KINETIS_PORTCINTS")
                .Prompt("GPIOC interrupts")
                .Help("Enable support for 32 interrupts from GPIO port C pins");

            KinetisPortdints = this.Config<bool>("KINETIS_PORTDINTS")
                .Prompt("GPIOD interrupts")
                .Help("Enable support for 32 interrupts from GPIO port D pins");

            KinetisPorteints = this.Config<bool>("KINETIS_PORTEINTS")
                .Prompt("GPIOE interrupts")
                .Help("Enable support for 32 interrupts from GPIO port E pins");
        }
    }
}

internal sealed class KinetisEthernetConfigurationMenu : Menu
{
    public enum RmiiClockSource { Rmiiclkextal, Rmiiclk1588clkin }
    public Config<bool> KinetisEnetenhancedbd { get; private set; } = null!;
    public Config<int> KinetisEnetnethifs { get; private set; } = null!;
    public Config<int> KinetisEnetnrxbuffers { get; private set; } = null!;
    public Config<int> KinetisEnetntxbuffers { get; private set; } = null!;
    public Config<bool> KinetisEnetusemii { get; private set; } = null!;
    public Config<bool> KinetisEnetMdiopullup { get; private set; } = null!;
    public Config<bool> KinetisEnetNorxer { get; private set; } = null!;
    public Choice<RmiiClockSource> SelectedRmiiClockSource { get; private set; } = null!;

    internal KinetisEthernetConfigurationMenu() : base("Kinetis Ethernet Configuration")
    {
        KinetisEnetenhancedbd = this.Config<bool>("KINETIS_ENETENHANCEDBD")
            .Prompt("Use enhanced buffer descriptors")
            .Default(false)
            .Help("Use enhanced, 32-byte buffer descriptors");

        KinetisEnetnethifs = this.Config<int>("KINETIS_ENETNETHIFS")
            .Prompt("Number of Ethernet interfaces")
            .Default(1)
            .Help("Number of Ethernet interfaces supported by the hardware.  Must be\none for now.");

        KinetisEnetnrxbuffers = this.Config<int>("KINETIS_ENETNRXBUFFERS")
            .Prompt("Number of Ethernet Rx buffers")
            .Default(6)
            .Help("Number of Ethernet Rx buffers to use.  The size of one buffer is\ndetermined by NET_BUFSIZE");

        KinetisEnetntxbuffers = this.Config<int>("KINETIS_ENETNTXBUFFERS")
            .Prompt("Number of Ethernet Tx buffers")
            .Default(2)
            .Help("Number of Ethernet Tx buffers to use. The size of one buffer is\ndetermined by NET_BUFSIZE");

        KinetisEnetusemii = this.Config<bool>("KINETIS_ENETUSEMII")
            .Prompt("Use MII interface")
            .Default(false)
            .Help("The the MII PHY interface.  Default:  Use RMII interface");

        KinetisEnetMdiopullup = this.Config<bool>("KINETIS_ENET_MDIOPULLUP")
            .Prompt("MDIO pull-up")
            .Default(false)
            .Help("If there is no on-board pull-up resister on the MII/RMII MDIO line,\nthen this option may be selected in order to configure an internal\npull-up on MDIO.");

        KinetisEnetNorxer = this.Config<bool>("KINETIS_ENET_NORXER")
            .Prompt("Suppress RXER")
            .Default(false)
            .Help("If selected, then the MII/RMII RXER output will be configured as a\nGPIO and pulled low.");

        if (!KinetisEnetusemii.Value && (Symbols.ArchFamilyK64.Value || Symbols.ArchFamilyK66.Value))
        {
            SelectedRmiiClockSource = this.Choice<RmiiClockSource>(choice =>
            {
                choice.Prompt("RMII Clock Source");
                choice.Default(RmiiClockSource.Rmiiclkextal);
                choice.Help("The RMII clock can be selected between EXTAL or ENET_1588_CLKIN");

                choice.Option(RmiiClockSource.Rmiiclkextal, "KINETIS_EMAC_RMIICLKEXTAL", "Use EXTAL for RMII Clock");

                choice.Option(RmiiClockSource.Rmiiclk1588clkin, "KINETIS_EMAC_RMIICLK1588CLKIN", "Use ENET_1588_CLKIN for RMII Clock");
            });
        }
    }
}

internal sealed class KinetisFlexcan0ConfigurationMenu : Menu
{
    public Config<int> Flexcan0Bitrate { get; private set; } = null!;
    public Config<int> Flexcan0Samplep { get; private set; } = null!;
    public Config<int> Flexcan0ArbiBitrate { get; private set; } = null!;
    public Config<int> Flexcan0ArbiSamplep { get; private set; } = null!;
    public Config<int> Flexcan0DataBitrate { get; private set; } = null!;
    public Config<int> Flexcan0DataSamplep { get; private set; } = null!;

    internal KinetisFlexcan0ConfigurationMenu() : base("Kinetis FLEXCAN0 Configuration")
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
                .Default(75);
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

internal sealed class KinetisFlexcan1ConfigurationMenu : Menu
{
    public Config<int> Flexcan1Bitrate { get; private set; } = null!;
    public Config<int> Flexcan1Samplep { get; private set; } = null!;
    public Config<int> Flexcan1ArbiBitrate { get; private set; } = null!;
    public Config<int> Flexcan1ArbiSamplep { get; private set; } = null!;
    public Config<int> Flexcan1DataBitrate { get; private set; } = null!;
    public Config<int> Flexcan1DataSamplep { get; private set; } = null!;

    internal KinetisFlexcan1ConfigurationMenu() : base("Kinetis FLEXCAN1 Configuration")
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
                .Default(75);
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

internal sealed class KinetisSdhcConfigurationMenu : Menu
{
    public Config<bool> KinetisSdhcDma { get; private set; } = null!;
    public Config<bool> KinetisSdhcPullup { get; private set; } = null!;
    public Config<bool> KinetisSdhcWidthD1Only { get; private set; } = null!;
    public Config<bool> KinetisSdhcAbsfreq { get; private set; } = null!;
    public Config<int> KinetisIdmodeFreq { get; private set; } = null!;
    public Config<int> KinetisMmcxfrFreq { get; private set; } = null!;
    public Config<int> KinetisSd1bitFreq { get; private set; } = null!;
    public Config<int> KinetisSd4bitFreq { get; private set; } = null!;

    internal KinetisSdhcConfigurationMenu() : base("Kinetis SDHC Configuration")
    {
        KinetisSdhcDma = this.Config<bool>("KINETIS_SDHC_DMA")
            .Prompt("Support DMA data transfers")
            .Default(true)
            .Help("Support DMA data transfers.\nEnable SD card DMA data transfers.  This is marginally optional.\nFor most usages, SD accesses will cause data overruns if used without\nDMA.");
        if (Symbols.KinetisSdhcDma.Value)
        {
            Symbols.SdioDma.Value = true;
        }

        KinetisSdhcPullup = this.Config<bool>("KINETIS_SDHC_PULLUP")
            .Prompt("Enable internal Pull-Ups")
            .Default(false)
            .Help("If you are using an external SDCard module that does not have the\npull-up resistors for the SDIO interface (like the Gadgeteer SD Card\nModule) then enable this option to activate the internal pull-up\nresistors.");

        KinetisSdhcWidthD1Only = this.Config<bool>("KINETIS_SDHC_WIDTH_D1_ONLY")
            .Prompt("Use D1 only")
            .Default(false)
            .Help("Select 1-bit transfer mode.  Default: 4-bit transfer mode.");

        KinetisSdhcAbsfreq = this.Config<bool>("KINETIS_SDHC_ABSFREQ")
            .Prompt("Custom transfer frequencies")
            .Default(false)
            .Help("Select SDCLK frequencies corresponding to various modes of operation.\nThese values may be provided in either the NuttX configuration file\nor in the board.h file\n\nNOTE:  These settings are not currently used.  Since there are only\nfour frequencies, it makes more sense to just \"can\" the fixed\nfrequency prescaler and divider values.");

        if (KinetisSdhcAbsfreq.Value)
        {
            KinetisIdmodeFreq = this.Config<int>("KINETIS_IDMODE_FREQ")
                .Prompt("ID mode frequency")
                .Default(400000)
                .Help("Initial, ID mode SD frequency");

            KinetisMmcxfrFreq = this.Config<int>("KINETIS_MMCXFR_FREQ")
                .Prompt("MMC transfer frequency")
                .Default(20000000)
                .Help("Frequency to use for transferring data to/from an MMC card");

            if (KinetisSdhcWidthD1Only.Value)
            {
                KinetisSd1bitFreq = this.Config<int>("KINETIS_SD1BIT_FREQ")
                    .Prompt("SD 1-bit transfer frequency")
                    .Default(20000000)
                    .Help("Frequency to use for transferring data to/from an SD card using on a single data liune.");
            }

            if (!KinetisSdhcWidthD1Only.Value)
            {
                KinetisSd4bitFreq = this.Config<int>("KINETIS_SD4BIT_FREQ")
                    .Prompt("SD 4-bit transfer frequency")
                    .Default(20000000)
                    .Help("Frequency to use for transferring data to/from an SD card using all four data lines.");
            }
        }
    }
}

internal sealed class KinetisEDMAConfigurationMenu : Menu
{
    public Config<int> KinetisEdmaNtcd { get; private set; } = null!;
    public Config<bool> KinetisEdmaElink { get; private set; } = null!;
    public Config<bool> KinetisEdmaErca { get; private set; } = null!;
    public Config<bool> KinetisEdmaErga { get; private set; } = null!;
    public Config<bool> KinetisEdmaHoe { get; private set; } = null!;
    public Config<bool> KinetisEdmaClm { get; private set; } = null!;
    public Config<bool> KinetisEdmaEmlim { get; private set; } = null!;
    public Config<bool> KinetisEdmaEdbg { get; private set; } = null!;

    internal KinetisEDMAConfigurationMenu() : base("eDMA Configuration")
    {
        KinetisEdmaNtcd = this.Config<int>("KINETIS_EDMA_NTCD")
            .Prompt("Number of transfer descriptors")
            .Default(0)
            .Help("Number of pre-allocated transfer descriptors.  Needed for scatter-\ngather DMA.  Make to be set to zero to disable in-memory TCDs in\nwhich case only the TCD channel registers will be used and scatter-\nwill not be supported.");

        KinetisEdmaElink = this.Config<bool>("KINETIS_EDMA_ELINK")
            .Prompt("Channeling Linking")
            .Default(false)
            .Help("This option enables optional minor or major loop channel linking:\n\nMinor loop channel linking:  As the channel completes the minor\nloop, this flag enables linking to another channel. The link target\nchannel initiates a channel service request via an internal\nmechanism that sets the TCDn_CSR[START] bit of the specified\nchannel.\n\nIf minor loop channel linking is disabled, this link mechanism is\nsuppressed in favor of the major loop channel linking.\n\nMajor loop channel linking:  As the channel completes the minor\nloop, this option enables the linking to another channel. The link\ntarget channel initiates a channel service request via an internal\nmechanism that sets the TCDn_CSR[START] bit of the linked channel.");

        KinetisEdmaErca = this.Config<bool>("KINETIS_EDMA_ERCA")
            .Prompt("Round Robin Channel Arbitration")
            .Default(false)
            .Help("Normally, a fixed priority arbitration is used for channel\nselection.  If this option is selected, round robin arbitration is\nused for channel selection.");

        KinetisEdmaErga = this.Config<bool>("KINETIS_EDMA_ERGA")
            .Prompt("Round Robin Group Arbitration")
            .Default(false)
            .Help("Normally, a fixed priority arbitration is used for channel\nselection among the groups.  If this option is selected,\nround Round robin arbitration is used for selection among\nthe groups.");

        KinetisEdmaHoe = this.Config<bool>("KINETIS_EDMA_HOE")
            .Prompt("Halt On Error")
            .Default(true)
            .Help("Any error causes the HALT bit to set. Subsequently, all service\nrequests are ignored until the HALT bit is cleared.");

        KinetisEdmaClm = this.Config<bool>("KINETIS_EDMA_CLM")
            .Prompt("Continuous Link Mode")
            .Default(false)
            .Help("By default, A minor loop channel link made to itself goes through\nchannel arbitration before being activated again.  If this option is\nselected, a minor loop channel link made to itself does not go\nthrough channel arbitration before being activated again. Upon minor\nloop completion, the channel activates again if that channel has a\nminor loop channel link enabled and the link channel is itself. This\neffectively applies the minor loop offsets and restarts the next\nminor loop.");

        KinetisEdmaEmlim = this.Config<bool>("KINETIS_EDMA_EMLIM")
            .Prompt("Minor Loop Mapping")
            .Default(false)
            .Help("Normally TCD word 2 is a 32-bit NBYTES field.  When this option is\nenabled, TCD word 2 is redefined to include individual enable fields,\nan offset field, and the NBYTES field.  The individual enable fields\nallow the minor loop offset to be applied to the source address, the\ndestination address, or both. The NBYTES field is reduced when either\noffset is enabled.");

        KinetisEdmaEdbg = this.Config<bool>("KINETIS_EDMA_EDBG")
            .Prompt("Enable Debug")
            .Default(false)
            .Help("When in debug mode, the DMA stalls the start of a new channel. Executing\nchannels are allowed to complete. Channel execution resumes when the\nsystem exits debug mode or the EDBG bit is cleared");
    }
}

internal sealed class KinetisSpiConfigurationMenu : Menu
{
    public Config<bool> KinetisSpiDma { get; private set; } = null!;
    public Config<int> KinetisSpiDmathreshold { get; private set; } = null!;
    public Config<bool> KinetisSpi0Dma { get; private set; } = null!;
    public Config<bool> KinetisSpi1Dma { get; private set; } = null!;
    public Config<bool> KinetisSpi2Dma { get; private set; } = null!;

    internal KinetisSpiConfigurationMenu() : base("Kinetis SPI Configuration")
    {
        if (Symbols.KinetisEdma.Value)
        {
            KinetisSpiDma = this.Config<bool>("KINETIS_SPI_DMA")
                .Prompt("SPI DMA")
                .Default(false)
                .Help("Use DMA to improve SPI transfer performance.");
        }

        if (KinetisSpiDma.Value)
        {
            KinetisSpiDmathreshold = this.Config<int>("KINETIS_SPI_DMATHRESHOLD")
                .Prompt("SPI DMA threshold")
                .Default(4)
                .Help("When SPI DMA is enabled, small DMA transfers will still be performed\nby polling logic.  But we need a threshold value to determine what\nis small.");
        }

        if (Symbols.KinetisSpi0.Value && KinetisSpiDma.Value)
        {
            KinetisSpi0Dma = this.Config<bool>("KINETIS_SPI0_DMA")
                .Prompt("SPI0 DMA")
                .Default(false)
                .Help("Use DMA to improve SPI0 transfer performance.");
        }

        if (Symbols.KinetisSpi1.Value && KinetisSpiDma.Value)
        {
            KinetisSpi1Dma = this.Config<bool>("KINETIS_SPI1_DMA")
                .Prompt("SPI1 DMA")
                .Default(false)
                .Help("Use DMA to improve SPI1 transfer performance.");
        }

        if (Symbols.KinetisSpi2.Value && KinetisSpiDma.Value)
        {
            KinetisSpi2Dma = this.Config<bool>("KINETIS_SPI2_DMA")
                .Prompt("SPI2 DMA")
                .Default(false)
                .Help("Use DMA to improve SPI2 transfer performance.");
        }
    }
}

internal sealed class KinetisUsbHostControllerDriverHcdOptionsMenu : Menu
{
    public Config<int> KinetisEhciNqhs { get; private set; } = null!;
    public Config<int> KinetisEhciNqtds { get; private set; } = null!;
    public Config<int> KinetisEhciBufsize { get; private set; } = null!;
    public Config<bool> KinetisEhciPreallocate { get; private set; } = null!;

    internal KinetisUsbHostControllerDriverHcdOptionsMenu() : base("USB host controller driver (HCD) options")
    {
        KinetisEhciNqhs = this.Config<int>("KINETIS_EHCI_NQHS")
            .Prompt("Number of Queue Head (QH) structures")
            .Default(4)
            .Help("Configurable number of Queue Head (QH) structures.");

        KinetisEhciNqtds = this.Config<int>("KINETIS_EHCI_NQTDS")
            .Prompt("Number of Queue Element Transfer Descriptor (qTDs)")
            .Default(6)
            .Help("Configurable number of Queue Element Transfer Descriptor (qTDs).");

        KinetisEhciBufsize = this.Config<int>("KINETIS_EHCI_BUFSIZE")
            .Prompt("Size of one request/descriptor buffer")
            .Default(128)
            .Help("The size of one request/descriptor buffer in bytes.  The TD buffe\nsize must be an even number of 32-bit words and must be large enough\nto hangle the largest transfer via a SETUP request.");

        KinetisEhciPreallocate = this.Config<bool>("KINETIS_EHCI_PREALLOCATE")
            .Prompt("Preallocate descriptor pool")
            .Default(true)
            .Help("Select this option to pre-allocate EHCI queue and descriptor\nstructure pools in .bss.  Otherwise, these pools will be\ndynamically allocated using kmm_memalign().");
    }
}

internal sealed class KinetisUartConfigurationMenu : Menu
{
    public Config<bool> KinetisUartBreaks { get; private set; } = null!;
    public Config<bool> KinetisUartExtededBreak { get; private set; } = null!;
    public Config<bool> KinetisSerialbrkBsdcompat { get; private set; } = null!;
    public Config<bool> KinetisUartSinglewire { get; private set; } = null!;
    public Config<bool> KinetisUartInvert { get; private set; } = null!;
    public Config<bool> KinetisUartfifos { get; private set; } = null!;
    public Config<bool> KinetisUart0Rxdma { get; private set; } = null!;
    public Config<bool> KinetisUart1Rxdma { get; private set; } = null!;
    public Config<bool> KinetisUart2Rxdma { get; private set; } = null!;
    public Config<bool> KinetisUart3Rxdma { get; private set; } = null!;
    public Config<bool> KinetisUart4Rxdma { get; private set; } = null!;
    public Config<bool> KinetisUart5Rxdma { get; private set; } = null!;
    public Config<int> KinetisSerialRxdmaBufferSize { get; private set; } = null!;
    public KinetisRs485TransmitEnableSupportMenu Rs485TransmitEnableSupport { get; private set; } = null!;

    internal KinetisUartConfigurationMenu() : base("Kinetis UART Configuration")
    {
        if (Symbols.KinetisSerialdriver.Raw | Symbols.OtherSerialdriver.Raw)
        {
            this.Comment("Serial Driver Configuration");

            if (Symbols.KinetisUart.Value || Symbols.KinetisLpuart.Value)
            {
                KinetisUartBreaks = this.Config<bool>("KINETIS_UART_BREAKS")
                    .Prompt("Add TIOxSBRK to support sending Breaks")
                    .Default(false)
                    .Help("Add TIOCxBRK routines to send a line break per the Kinetis manual, the\nbreak will be a pulse based on the value M. This is not a BSD compatible\nbreak.");
            }

            if (KinetisUartBreaks.Value)
            {
                KinetisUartExtededBreak = this.Config<bool>("KINETIS_UART_EXTEDED_BREAK")
                    .Prompt("Selects a longer transmitted break character length")
                    .Default(false)
                    .Help("Sets BRK13 to send a longer transmitted break character.");
            }

            if ((Symbols.KinetisUart.Value || Symbols.KinetisLpuart.Value) && KinetisUartBreaks.Value)
            {
                KinetisSerialbrkBsdcompat = this.Config<bool>("KINETIS_SERIALBRK_BSDCOMPAT")
                    .Prompt("BSD compatible break the break asserted until released")
                    .Default(false)
                    .Help("Enable using a BSD compatible break: TIOCSBRK will start the break\nand TIOCCBRK will end the break.");
            }

            if (Symbols.KinetisUart.Value || Symbols.KinetisLpuart.Value)
            {
                KinetisUartSinglewire = this.Config<bool>("KINETIS_UART_SINGLEWIRE")
                    .Prompt("Single Wire Support")
                    .Default(false)
                    .Help("Enable single wire UART and LPUART support. The option enables support\nfor the TIOCSSINGLEWIRE ioctl in the Kinetis serial drivers.");
            }

            if (Symbols.KinetisUart.Value || Symbols.KinetisLpuart.Value)
            {
                KinetisUartInvert = this.Config<bool>("KINETIS_UART_INVERT")
                    .Prompt("Signal Invert Support")
                    .Default(false)
                    .Help("Enable signal inversion UART support. The option enables support for the\nTIOCSINVERT ioctl in the Kinetis serial driver.");
            }
        }

        if (Symbols.KinetisUart0.Value)
        {
            KinetisUartfifos = this.Config<bool>("KINETIS_UARTFIFOS")
                .Prompt("Enable UART0 FIFO")
                .Default(false);
        }

        if (Symbols.KinetisUart0.Value && Symbols.KinetisEdma.Value)
        {
            KinetisUart0Rxdma = this.Config<bool>("KINETIS_UART0_RXDMA")
                .Prompt("UART0 Rx DMA")
                .Default(false)
                .Help("In high data rate usage, Rx DMA may eliminate Rx overrun errors");
        }

        if (Symbols.KinetisUart1.Value && Symbols.KinetisEdma.Value)
        {
            KinetisUart1Rxdma = this.Config<bool>("KINETIS_UART1_RXDMA")
                .Prompt("UART1 Rx DMA")
                .Default(false)
                .Help("In high data rate usage, Rx DMA may eliminate Rx overrun errors");
        }

        if (Symbols.KinetisUart2.Value && Symbols.KinetisEdma.Value)
        {
            KinetisUart2Rxdma = this.Config<bool>("KINETIS_UART2_RXDMA")
                .Prompt("UART2 Rx DMA")
                .Default(false)
                .Help("In high data rate usage, Rx DMA may eliminate Rx overrun errors");
        }

        if (Symbols.KinetisUart3.Value && Symbols.KinetisEdma.Value)
        {
            KinetisUart3Rxdma = this.Config<bool>("KINETIS_UART3_RXDMA")
                .Prompt("UART3 Rx DMA")
                .Default(false)
                .Help("In high data rate usage, Rx DMA may eliminate Rx overrun errors");
        }

        if (Symbols.KinetisUart4.Value && Symbols.KinetisEdma.Value)
        {
            KinetisUart4Rxdma = this.Config<bool>("KINETIS_UART4_RXDMA")
                .Prompt("UART4 Rx DMA")
                .Default(false)
                .Help("In high data rate usage, Rx DMA may eliminate Rx overrun errors");
        }

        if (Symbols.KinetisUart5.Value && Symbols.KinetisEdma.Value)
        {
            KinetisUart5Rxdma = this.Config<bool>("KINETIS_UART5_RXDMA")
                .Prompt("UART5 Rx DMA")
                .Default(false)
                .Help("In high data rate usage, Rx DMA may eliminate Rx overrun errors");
        }

        if (Symbols.Uart1Rxdma.Value || Symbols.Uart2Rxdma.Value || Symbols.Uart3Rxdma.Value || Symbols.Uart4Rxdma.Value || Symbols.Uart5Rxdma.Value)
        {
            KinetisSerialRxdmaBufferSize = this.Config<int>("KINETIS_SERIAL_RXDMA_BUFFER_SIZE")
                .Prompt("Rx DMA buffer size")
                .Default(32)
                .Help("The DMA buffer size when using RX DMA to emulate a FIFO.\n\nWhen streaming data, the generic serial layer will be called\nevery time the FIFO receives half this number of bytes.\n\nValue given here will be rounded up to next multiple of 32 bytes.");
        }

        Rs485TransmitEnableSupport = this.Add(new KinetisRs485TransmitEnableSupportMenu());
    }
}

internal sealed class KinetisLpuartConfigurationMenu : Menu
{
    public Config<bool> KinetisLpuart0Rxdma { get; private set; } = null!;
    public Config<bool> KinetisLpuart1Rxdma { get; private set; } = null!;
    public Config<bool> KinetisLpuart2Rxdma { get; private set; } = null!;
    public Config<bool> KinetisLpuart3Rxdma { get; private set; } = null!;
    public Config<bool> KinetisLpuart4Rxdma { get; private set; } = null!;
    public Config<int> KinetisLpuartRxdmaBufferSize { get; private set; } = null!;

    internal KinetisLpuartConfigurationMenu() : base("Kinetis LPUART Configuration")
    {
        if (Symbols.KinetisSerialdriver.Raw | Symbols.OtherSerialdriver.Raw)
        {
            this.Comment("LP Uart Driver Configuration");

            if (Symbols.KinetisLpuart0.Value && Symbols.KinetisEdma.Value)
            {
                KinetisLpuart0Rxdma = this.Config<bool>("KINETIS_LPUART0_RXDMA")
                    .Prompt("LPUART0 Rx DMA")
                    .Default(false)
                    .Help("In high data rate usage, Rx DMA may eliminate Rx overrun errors");
            }

            if (Symbols.KinetisLpuart1.Value && Symbols.KinetisEdma.Value)
            {
                KinetisLpuart1Rxdma = this.Config<bool>("KINETIS_LPUART1_RXDMA")
                    .Prompt("LPUART1 Rx DMA")
                    .Default(false)
                    .Help("In high data rate usage, Rx DMA may eliminate Rx overrun errors");
            }

            if (Symbols.KinetisLpuart2.Value && Symbols.KinetisEdma.Value)
            {
                KinetisLpuart2Rxdma = this.Config<bool>("KINETIS_LPUART2_RXDMA")
                    .Prompt("LPUART2 Rx DMA")
                    .Default(false)
                    .Help("In high data rate usage, Rx DMA may eliminate Rx overrun errors");
            }

            if (Symbols.KinetisLpuart3.Value && Symbols.KinetisEdma.Value)
            {
                KinetisLpuart3Rxdma = this.Config<bool>("KINETIS_LPUART3_RXDMA")
                    .Prompt("LPUART3 Rx DMA")
                    .Default(false)
                    .Help("In high data rate usage, Rx DMA may eliminate Rx overrun errors");
            }

            if (Symbols.KinetisLpuart4.Value && Symbols.KinetisEdma.Value)
            {
                KinetisLpuart4Rxdma = this.Config<bool>("KINETIS_LPUART4_RXDMA")
                    .Prompt("LPUART4 Rx DMA")
                    .Default(false)
                    .Help("In high data rate usage, Rx DMA may eliminate Rx overrun errors");
            }

            if (KinetisLpuart0Rxdma.Value || KinetisLpuart1Rxdma.Value || KinetisLpuart2Rxdma.Value || KinetisLpuart3Rxdma.Value || KinetisLpuart4Rxdma.Value)
            {
                KinetisLpuartRxdmaBufferSize = this.Config<int>("KINETIS_LPUART_RXDMA_BUFFER_SIZE")
                    .Prompt("Rx DMA buffer size")
                    .Default(32)
                    .Help("The DMA buffer size when using RX DMA to emulate a FIFO.\n\nWhen streaming data, the generic serial layer will be called\nevery time the FIFO receives half this number of bytes.\n\nValue given here will be rounded up to next multiple of 32 bytes.");
            }
        }
    }
}

internal sealed class KinetisRs485TransmitEnableSupportMenu : Menu
{
    public Config<bool> Uart0Rs485control { get; private set; } = null!;
    public Config<bool> Uart0Rs485controlRtsisgpio { get; private set; } = null!;
    public Config<bool> Uart1Rs485control { get; private set; } = null!;
    public Config<bool> Uart1Rs485controlRtsisgpio { get; private set; } = null!;
    public Config<bool> Uart2Rs485control { get; private set; } = null!;
    public Config<bool> Uart2Rs485controlRtsisgpio { get; private set; } = null!;
    public Config<bool> Uart3Rs485control { get; private set; } = null!;
    public Config<bool> Uart3Rs485controlRtsisgpio { get; private set; } = null!;
    public Config<bool> Uart4Rs485control { get; private set; } = null!;
    public Config<bool> Uart4Rs485controlRtsisgpio { get; private set; } = null!;
    public Config<bool> Uart5Rs485control { get; private set; } = null!;
    public Config<bool> Uart5Rs485controlRtsisgpio { get; private set; } = null!;

    internal KinetisRs485TransmitEnableSupportMenu() : base("RS485 transmit enable support")
    {
        if (Symbols.KinetisUart0.Value && Symbols.Uart0Iflowcontrol.Value)
        {
            Uart0Rs485control = this.Config<bool>("UART0_RS485CONTROL")
                .Prompt("Use UART0 RTS as RS-485 transmit enable")
                .Default(false)
                .Help("Enable RS-485 transmit enable on UART0.");
            if (Symbols.Uart0Rs485control.Value)
            {
                Symbols.SerialRs485control.Value = true;
            }
        }

        if (Uart0Rs485control.Value)
        {
            Uart0Rs485controlRtsisgpio = this.Config<bool>("UART0_RS485CONTROL_RTSISGPIO")
                .Prompt("RTS pin of the UART0 is GPIO")
                .Default(false)
                .Help("RTS pin of the UART0 is wired to something else than the chip's\nALT pin with UART0 RTS functionality.\n\nThe GPIO, to which the UART0's RTS pin is wired to, is set to\nhigh when sending data and low otherwise.");
        }

        if (Symbols.KinetisUart1.Value && Symbols.Uart1Iflowcontrol.Value)
        {
            Uart1Rs485control = this.Config<bool>("UART1_RS485CONTROL")
                .Prompt("Use UART1 RTS as RS-485 transmit enable")
                .Default(false)
                .Help("Enable RS-485 transmit enable on UART1.");
            if (Symbols.Uart1Rs485control.Value)
            {
                Symbols.SerialRs485control.Value = true;
            }
        }

        if (Uart1Rs485control.Value)
        {
            Uart1Rs485controlRtsisgpio = this.Config<bool>("UART1_RS485CONTROL_RTSISGPIO")
                .Prompt("RTS pin of the UART1 is GPIO")
                .Default(false)
                .Help("RTS pin of the UART1 is wired to something else than the chip's\nALT pin with UART1 RTS functionality.\n\nThe GPIO, to which the UART1's RTS pin is wired to, is set to\nhigh when sending data and low otherwise.");
        }

        if (Symbols.KinetisUart2.Value && Symbols.Uart2Iflowcontrol.Value)
        {
            Uart2Rs485control = this.Config<bool>("UART2_RS485CONTROL")
                .Prompt("Use UART2 RTS as RS-485 transmit enable")
                .Default(false)
                .Help("Enable RS-485 transmit enable on UART2.");
            if (Symbols.Uart2Rs485control.Value)
            {
                Symbols.SerialRs485control.Value = true;
            }
        }

        if (Uart2Rs485control.Value)
        {
            Uart2Rs485controlRtsisgpio = this.Config<bool>("UART2_RS485CONTROL_RTSISGPIO")
                .Prompt("RTS pin of the UART2 is GPIO")
                .Default(false)
                .Help("RTS pin of the UART2 is wired to something else than the chip's\nALT pin with UART2 RTS functionality.\n\nThe GPIO, to which the UART2's RTS pin is wired to, is set to\nhigh when sending data and low otherwise.");
        }

        if (Symbols.KinetisUart3.Value && Symbols.Uart3Iflowcontrol.Value)
        {
            Uart3Rs485control = this.Config<bool>("UART3_RS485CONTROL")
                .Prompt("Use UART3 RTS as RS-485 transmit enable")
                .Default(false)
                .Help("Enable RS-485 transmit enable on UART3.");
            if (Symbols.Uart3Rs485control.Value)
            {
                Symbols.SerialRs485control.Value = true;
            }
        }

        if (Uart3Rs485control.Value)
        {
            Uart3Rs485controlRtsisgpio = this.Config<bool>("UART3_RS485CONTROL_RTSISGPIO")
                .Prompt("RTS pin of the UART3 is GPIO")
                .Default(false)
                .Help("RTS pin of the UART3 is wired to something else than the chip's\nALT pin with UART3 RTS functionality.\n\nThe GPIO, to which the UART3's RTS pin is wired to, is set to\nhigh when sending data and low otherwise.");
        }

        if (Symbols.KinetisUart4.Value && Symbols.Uart4Iflowcontrol.Value)
        {
            Uart4Rs485control = this.Config<bool>("UART4_RS485CONTROL")
                .Prompt("Use UART4 RTS as RS-485 transmit enable")
                .Default(false)
                .Help("Enable RS-485 transmit enable on UART4.");
            if (Symbols.Uart4Rs485control.Value)
            {
                Symbols.SerialRs485control.Value = true;
            }
        }

        if (Uart4Rs485control.Value)
        {
            Uart4Rs485controlRtsisgpio = this.Config<bool>("UART4_RS485CONTROL_RTSISGPIO")
                .Prompt("RTS pin of the UART4 is GPIO")
                .Default(false)
                .Help("RTS pin of the UART4 is wired to something else than the chip's\nALT pin with UART4 RTS functionality.\n\nThe GPIO, to which the UART4's RTS pin is wired to, is set to\nhigh when sending data and low otherwise.");
        }

        if (Symbols.KinetisUart5.Value && Symbols.Uart5Iflowcontrol.Value)
        {
            Uart5Rs485control = this.Config<bool>("UART5_RS485CONTROL")
                .Prompt("Use UART5 RTS as RS-485 transmit enable")
                .Default(false)
                .Help("Enable RS-485 transmit enable on UART5.");
            if (Symbols.Uart5Rs485control.Value)
            {
                Symbols.SerialRs485control.Value = true;
            }
        }

        if (Uart5Rs485control.Value)
        {
            Uart5Rs485controlRtsisgpio = this.Config<bool>("UART5_RS485CONTROL_RTSISGPIO")
                .Prompt("RTS pin of the UART5 is GPIO")
                .Default(false)
                .Help("RTS pin of the UART5 is wired to something else than the chip's\nALT pin with UART5 RTS functionality.\n\nThe GPIO, to which the UART5's RTS pin is wired to, is set to\nhigh when sending data and low otherwise.");
        }
    }
}
