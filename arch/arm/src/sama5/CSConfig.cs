using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Arch.Arm.Src.Sama5;

internal sealed class Sama5Menu : Menu
{
    public enum AtmelAt91sama5ChipSelection { Atsama5d21, Atsama5d22, Atsama5d23, Atsama5d24, Atsama5d26, Atsama5d27, Atsama5d28, Atsama5d31, Atsama5d33, Atsama5d34, Atsama5d35, Atsama5d36, Atsama5d41, Atsama5d42, Atsama5d43, Atsama5d44 }
    public enum WhichDeviceIsEth0 { EmacIseth0, Emac0Iseth0, Emac1Iseth0, GmacIseth0 }
    public enum Sama5BootConfiguration { Isram, Sdram, Cs0flash, Cs0sram, Cs1flash, Cs1sram, Cs2flash, Cs2sram, Cs3sram }
    public enum SdmmcMaximumBusSpeed { Value25mhz, Value50mhz }
    public Config<bool> Sama5HaveAesb { get; private set; } = null!;
    public Config<bool> Sama5HaveClassd { get; private set; } = null!;
    public Config<bool> Sama5HaveIcm { get; private set; } = null!;
    public Config<bool> Sama5HaveRxlp { get; private set; } = null!;
    public Config<bool> Sama5HaveUart0 { get; private set; } = null!;
    public Config<bool> Sama5HaveUart1 { get; private set; } = null!;
    public Config<bool> Sama5HaveUart2 { get; private set; } = null!;
    public Config<bool> Sama5HaveUart3 { get; private set; } = null!;
    public Config<bool> Sama5HaveUart4 { get; private set; } = null!;
    public Config<bool> Sama5HaveUsart0 { get; private set; } = null!;
    public Config<bool> Sama5HaveUsart1 { get; private set; } = null!;
    public Config<bool> Sama5HaveUsart2 { get; private set; } = null!;
    public Config<bool> Sama5HaveUsart3 { get; private set; } = null!;
    public Config<bool> Sama5HaveUsart4 { get; private set; } = null!;
    public Config<bool> Sama5HaveFlexcom0 { get; private set; } = null!;
    public Config<bool> Sama5HaveFlexcom1 { get; private set; } = null!;
    public Config<bool> Sama5HaveFlexcom2 { get; private set; } = null!;
    public Config<bool> Sama5HaveFlexcom3 { get; private set; } = null!;
    public Config<bool> Sama5HaveFlexcom4 { get; private set; } = null!;
    public Config<bool> Sama5HaveCan0 { get; private set; } = null!;
    public Config<bool> Sama5HaveCan1 { get; private set; } = null!;
    public Config<bool> Sama5Mcan { get; private set; } = null!;
    public Config<bool> Sama5HaveMcan0 { get; private set; } = null!;
    public Config<bool> Sama5HaveMcan1 { get; private set; } = null!;
    public Config<bool> Sama5HaveDma { get; private set; } = null!;
    public Config<bool> Sama5HaveDdr32 { get; private set; } = null!;
    public Config<bool> Sama5HaveXdma { get; private set; } = null!;
    public Config<bool> Sama5HaveLcdc { get; private set; } = null!;
    public Config<bool> Sama5HaveGmac { get; private set; } = null!;
    public Config<bool> Sama5HaveEmaca { get; private set; } = null!;
    public Config<bool> Sama5HaveEmacb { get; private set; } = null!;
    public Config<bool> Sama5HaveEmac1 { get; private set; } = null!;
    public Config<bool> Sama5HaveSdmmc { get; private set; } = null!;
    public Config<bool> Sama5HaveHsmci2 { get; private set; } = null!;
    public Config<bool> Sama5HavePioe { get; private set; } = null!;
    public Config<bool> Sama5HaveQspi0 { get; private set; } = null!;
    public Config<bool> Sama5HaveQspi1 { get; private set; } = null!;
    public Config<bool> Sama5HaveSaic { get; private set; } = null!;
    public Config<bool> Sama5HaveSbm { get; private set; } = null!;
    public Config<bool> Sama5HaveSfc { get; private set; } = null!;
    public Config<bool> Sama5HaveSpi2 { get; private set; } = null!;
    public Config<bool> Sama5HaveTc { get; private set; } = null!;
    public Config<bool> Sama5HaveTc1 { get; private set; } = null!;
    public Config<bool> Sama5HaveTc2 { get; private set; } = null!;
    public Config<bool> Sama5HaveTwi3 { get; private set; } = null!;
    public Config<bool> Sama5HaveVdec { get; private set; } = null!;
    public Config<bool> Sama5HaveRstcExtrst { get; private set; } = null!;
    public Config<bool> Sama5Flexcom { get; private set; } = null!;
    public Config<bool> Sama5FlexcomUsart { get; private set; } = null!;
    public Config<bool> Sama5FlexcomSpi { get; private set; } = null!;
    public Config<bool> Sama5FlexcomTwi { get; private set; } = null!;
    public Config<bool> Sama5FlexcomTwi0 { get; private set; } = null!;
    public Config<bool> Sama5FlexcomTwi1 { get; private set; } = null!;
    public Config<bool> Sama5FlexcomTwi2 { get; private set; } = null!;
    public Config<bool> Sama5FlexcomTwi3 { get; private set; } = null!;
    public Config<bool> Sama5FlexcomTwi4 { get; private set; } = null!;
    public Config<bool> ArchChipSama5d2 { get; private set; } = null!;
    public Config<bool> ArchChipSama5d3 { get; private set; } = null!;
    public Config<bool> ArchChipSama5d4 { get; private set; } = null!;
    public Choice<AtmelAt91sama5ChipSelection> SelectedAtmelAt91sama5ChipSelection { get; private set; } = null!;
    public Sama5PeripheralSupportMenu PeripheralSupport { get; private set; } = null!;
    public Config<bool> Sama5Systemreset { get; private set; } = null!;
    public Config<int> Sama5ExtresetErst { get; private set; } = null!;
    public Config<bool> Sama5PioIrq { get; private set; } = null!;
    public Config<bool> Sama5PioaIrq { get; private set; } = null!;
    public Config<bool> Sama5PiobIrq { get; private set; } = null!;
    public Config<bool> Sama5PiocIrq { get; private set; } = null!;
    public Config<bool> Sama5PiodIrq { get; private set; } = null!;
    public Config<bool> Sama5PioeIrq { get; private set; } = null!;
    public Sama5FlexcomConfigurationMenu FlexcomConfiguration { get; private set; } = null!;
    public Sama5DbguConfigurationMenu DbguConfiguration { get; private set; } = null!;
    public Sama5ClassDPeripheralConfigurationMenu ClassDPeripheralConfiguration { get; private set; } = null!;
    public Sama5LcdcConfigurationMenu LcdcConfiguration { get; private set; } = null!;
    public Config<bool> Sama5McanQueueMode { get; private set; } = null!;
    public Sama5McanDeviceDriverOptionsMenu McanDeviceDriverOptions { get; private set; } = null!;
    public Sama5GmacDeviceDriverOptionsMenu GmacDeviceDriverOptions { get; private set; } = null!;
    public Sama5EmacDeviceDriverOptionsMenu EmacDeviceDriverOptions { get; private set; } = null!;
    public Sama5EmacDeviceDriverOptionsMenu2 EmacDeviceDriverOptions2 { get; private set; } = null!;
    public Choice<WhichDeviceIsEth0> SelectedWhichDeviceIsEth0 { get; private set; } = null!;
    public Sama5CanDeviceDriverOptionsMenu CanDeviceDriverOptions { get; private set; } = null!;
    public Sama5SpiDeviceDriverOptionsMenu SpiDeviceDriverOptions { get; private set; } = null!;
    public Sama5FlexcomSpiDeviceDriverOptionsMenu FlexcomSpiDeviceDriverOptions { get; private set; } = null!;
    public Sama5QspiDeviceDriverConfigurationMenu QspiDeviceDriverConfiguration { get; private set; } = null!;
    public Sama5TwiDeviceDriverOptionsMenu TwiDeviceDriverOptions { get; private set; } = null!;
    public Sama5SscConfigurationMenu SscConfiguration { get; private set; } = null!;
    public Sama5HsmciDeviceDriverOptionsMenu HsmciDeviceDriverOptions { get; private set; } = null!;
    public Sama5UsbHighSpeedDeviceControllerDriverDcdOptionsMenu UsbHighSpeedDeviceControllerDriverDcdOptions { get; private set; } = null!;
    public Sama5UsbHighSpeedHostControllerDriverHcdOptionsMenu UsbHighSpeedHostControllerDriverHcdOptions { get; private set; } = null!;
    public Sama5AdcConfigurationMenu AdcConfiguration { get; private set; } = null!;
    public Sama5TouchscreenConfigurationMenu TouchscreenConfiguration { get; private set; } = null!;
    public Sama5TimerCounterConfigurationMenu TimerCounterConfiguration { get; private set; } = null!;
    public Sama5PwmConfigurationMenu PwmConfiguration { get; private set; } = null!;
    public Sama5WatchdogConfigurationMenu WatchdogConfiguration { get; private set; } = null!;
    public Sama5ExternalMemoryConfigurationMenu ExternalMemoryConfiguration { get; private set; } = null!;
    public Choice<Sama5BootConfiguration> SelectedSama5BootConfiguration { get; private set; } = null!;
    public Sama5HeapConfigurationMenu HeapConfiguration { get; private set; } = null!;
    public Config<bool> Sama5Sdmmc { get; private set; } = null!;
    public Choice<SdmmcMaximumBusSpeed> SelectedSdmmcMaximumBusSpeed { get; private set; } = null!;

    internal Sama5Menu()
    {
        if (Symbols.ArchChipSama5.Value)
        {
            this.Comment("SAMA5 Configuration Options");

            Sama5HaveAesb = this.Config<bool>("SAMA5_HAVE_AESB")
                .Default(false);

            Sama5HaveClassd = this.Config<bool>("SAMA5_HAVE_CLASSD")
                .Default(false);

            Sama5HaveIcm = this.Config<bool>("SAMA5_HAVE_ICM")
                .Default(false);

            Sama5HaveRxlp = this.Config<bool>("SAMA5_HAVE_RXLP")
                .Default(false);

            Sama5HaveUart0 = this.Config<bool>("SAMA5_HAVE_UART0")
                .Default(false);

            Sama5HaveUart1 = this.Config<bool>("SAMA5_HAVE_UART1")
                .Default(false);

            Sama5HaveUart2 = this.Config<bool>("SAMA5_HAVE_UART2")
                .Default(false);

            Sama5HaveUart3 = this.Config<bool>("SAMA5_HAVE_UART3")
                .Default(false);

            Sama5HaveUart4 = this.Config<bool>("SAMA5_HAVE_UART4")
                .Default(false);

            Sama5HaveUsart0 = this.Config<bool>("SAMA5_HAVE_USART0")
                .Default(false);

            Sama5HaveUsart1 = this.Config<bool>("SAMA5_HAVE_USART1")
                .Default(false);

            Sama5HaveUsart2 = this.Config<bool>("SAMA5_HAVE_USART2")
                .Default(false);

            Sama5HaveUsart3 = this.Config<bool>("SAMA5_HAVE_USART3")
                .Default(false);

            Sama5HaveUsart4 = this.Config<bool>("SAMA5_HAVE_USART4")
                .Default(false);

            Sama5HaveFlexcom0 = this.Config<bool>("SAMA5_HAVE_FLEXCOM0")
                .Default(false);

            Sama5HaveFlexcom1 = this.Config<bool>("SAMA5_HAVE_FLEXCOM1")
                .Default(false);

            Sama5HaveFlexcom2 = this.Config<bool>("SAMA5_HAVE_FLEXCOM2")
                .Default(false);

            Sama5HaveFlexcom3 = this.Config<bool>("SAMA5_HAVE_FLEXCOM3")
                .Default(false);

            Sama5HaveFlexcom4 = this.Config<bool>("SAMA5_HAVE_FLEXCOM4")
                .Default(false);

            Sama5HaveCan0 = this.Config<bool>("SAMA5_HAVE_CAN0")
                .Default(false);

            Sama5HaveCan1 = this.Config<bool>("SAMA5_HAVE_CAN1")
                .Default(false);

            Sama5Mcan = this.Config<bool>("SAMA5_MCAN")
                .Default(false);

            Sama5HaveMcan0 = this.Config<bool>("SAMA5_HAVE_MCAN0")
                .Default(false);

            Sama5HaveMcan1 = this.Config<bool>("SAMA5_HAVE_MCAN1")
                .Default(false);

            Sama5HaveDma = this.Config<bool>("SAMA5_HAVE_DMA")
                .Default(false);

            Sama5HaveDdr32 = this.Config<bool>("SAMA5_HAVE_DDR32")
                .Default(false);

            Sama5HaveXdma = this.Config<bool>("SAMA5_HAVE_XDMA")
                .Default(false);

            Sama5HaveLcdc = this.Config<bool>("SAMA5_HAVE_LCDC")
                .Default(false);

            Sama5HaveGmac = this.Config<bool>("SAMA5_HAVE_GMAC")
                .Default(false);

            Sama5HaveEmaca = this.Config<bool>("SAMA5_HAVE_EMACA")
                .Default(false);

            Sama5HaveEmacb = this.Config<bool>("SAMA5_HAVE_EMACB")
                .Default(false);

            Sama5HaveEmac1 = this.Config<bool>("SAMA5_HAVE_EMAC1")
                .Default(false);

            Sama5HaveSdmmc = this.Config<bool>("SAMA5_HAVE_SDMMC")
                .Default(false);

            Sama5HaveHsmci2 = this.Config<bool>("SAMA5_HAVE_HSMCI2")
                .Default(false);

            Sama5HavePioe = this.Config<bool>("SAMA5_HAVE_PIOE")
                .Default(false);

            Sama5HaveQspi0 = this.Config<bool>("SAMA5_HAVE_QSPI0")
                .Default(false);

            Sama5HaveQspi1 = this.Config<bool>("SAMA5_HAVE_QSPI1")
                .Default(false);

            Sama5HaveSaic = this.Config<bool>("SAMA5_HAVE_SAIC")
                .Default(false);

            Sama5HaveSbm = this.Config<bool>("SAMA5_HAVE_SBM")
                .Default(false);

            Sama5HaveSfc = this.Config<bool>("SAMA5_HAVE_SFC")
                .Default(false);

            Sama5HaveSpi2 = this.Config<bool>("SAMA5_HAVE_SPI2")
                .Default(false);

            Sama5HaveTc = this.Config<bool>("SAMA5_HAVE_TC")
                .Default(false);

            Sama5HaveTc1 = this.Config<bool>("SAMA5_HAVE_TC1")
                .Default(false);

            Sama5HaveTc2 = this.Config<bool>("SAMA5_HAVE_TC2")
                .Default(false);

            Sama5HaveTwi3 = this.Config<bool>("SAMA5_HAVE_TWI3")
                .Default(false);

            Sama5HaveVdec = this.Config<bool>("SAMA5_HAVE_VDEC")
                .Default(false);

            Sama5HaveRstcExtrst = this.Config<bool>("SAMA5_HAVE_RSTC_EXTRST")
                .Default(false);

            Sama5Flexcom = this.Config<bool>("SAMA5_FLEXCOM")
                .Default(false);

            Sama5FlexcomUsart = this.Config<bool>("SAMA5_FLEXCOM_USART")
                .Default(false);

            Sama5FlexcomSpi = this.Config<bool>("SAMA5_FLEXCOM_SPI")
                .Default(false);

            Sama5FlexcomTwi = this.Config<bool>("SAMA5_FLEXCOM_TWI")
                .Default(false);

            Sama5FlexcomTwi0 = this.Config<bool>("SAMA5_FLEXCOM_TWI0")
                .Default(false);

            Sama5FlexcomTwi1 = this.Config<bool>("SAMA5_FLEXCOM_TWI1")
                .Default(false);

            Sama5FlexcomTwi2 = this.Config<bool>("SAMA5_FLEXCOM_TWI2")
                .Default(false);

            Sama5FlexcomTwi3 = this.Config<bool>("SAMA5_FLEXCOM_TWI3")
                .Default(false);

            Sama5FlexcomTwi4 = this.Config<bool>("SAMA5_FLEXCOM_TWI4")
                .Default(false);

            ArchChipSama5d2 = this.Config<bool>("ARCH_CHIP_SAMA5D2")
                .Default(false);
            if (Symbols.ArchChipSama5d2.Value)
            {
                Symbols.Armv7aHaveL2ccPl310.Value = true;
                Symbols.ArmHaveNeon.Value = true;
                Symbols.Sama5HaveAesb.Value = true;
                Symbols.ArchNandHwecc.Value = true;
                Symbols.Sama5HaveEmacb.Value = true;
                Symbols.Sama5HaveIcm.Value = true;
                Symbols.Sama5HaveLcdc.Value = true;
                Symbols.Sama5HaveRxlp.Value = true;
                Symbols.Sama5HaveUart0.Value = true;
                Symbols.Sama5HaveUart1.Value = true;
                Symbols.Sama5HaveUart2.Value = true;
                Symbols.Sama5HaveUart3.Value = true;
                Symbols.Sama5HaveUart4.Value = true;
                Symbols.Sama5HaveFlexcom0.Value = true;
                Symbols.Sama5HaveFlexcom1.Value = true;
                Symbols.Sama5HaveFlexcom2.Value = true;
                Symbols.Sama5HaveFlexcom3.Value = true;
                Symbols.Sama5HaveFlexcom4.Value = true;
                Symbols.Sama5HaveQspi0.Value = true;
                Symbols.Sama5HaveQspi1.Value = true;
                Symbols.Sama5HaveXdma.Value = true;
                Symbols.Sama5HaveSaic.Value = true;
                Symbols.Sama5HaveSfc.Value = true;
                Symbols.Sama5HaveSpi2.Value = true;
                Symbols.Sama5HaveTc1.Value = true;
                Symbols.ArchHaveTrustzone.Value = true;
            }

            ArchChipSama5d3 = this.Config<bool>("ARCH_CHIP_SAMA5D3")
                .Default(false);
            if (Symbols.ArchChipSama5d3.Value)
            {
                Symbols.ArmHaveDpfpu.Raw = "y";
                Symbols.Sama5HaveDma.Value = true;
                Symbols.Sama5HavePioe.Value = true;
                Symbols.Sama5HaveUsart0.Value = true;
                Symbols.Sama5HaveUsart1.Value = true;
                Symbols.Sama5HaveUsart2.Value = true;
                Symbols.Sama5HaveUsart3.Value = true;
                Symbols.Sama5HaveRstcExtrst.Value = true;
            }

            ArchChipSama5d4 = this.Config<bool>("ARCH_CHIP_SAMA5D4")
                .Default(false);
            if (Symbols.ArchChipSama5d4.Value)
            {
                Symbols.Armv7aHaveL2ccPl310.Value = true;
                Symbols.ArmHaveNeon.Value = true;
                Symbols.ArchNandHwecc.Value = true;
                Symbols.Sama5HaveAesb.Value = true;
                Symbols.Sama5HaveEmacb.Value = true;
                Symbols.Sama5HaveEmac1.Value = true;
                Symbols.Sama5HaveIcm.Value = true;
                Symbols.Sama5HaveLcdc.Value = true;
                Symbols.Sama5HaveUart0.Value = true;
                Symbols.Sama5HaveUart1.Value = true;
                Symbols.Sama5HaveUsart0.Value = true;
                Symbols.Sama5HaveUsart1.Value = true;
                Symbols.Sama5HaveUsart2.Value = true;
                Symbols.Sama5HaveUsart3.Value = true;
                Symbols.Sama5HaveUsart4.Value = true;
                Symbols.Sama5HaveXdma.Value = true;
                Symbols.Sama5HavePioe.Value = true;
                Symbols.Sama5HaveSaic.Value = true;
                Symbols.Sama5HaveSbm.Value = true;
                Symbols.Sama5HaveSfc.Value = true;
                Symbols.Sama5HaveSpi2.Value = true;
                Symbols.Sama5HaveTc1.Value = true;
                Symbols.Sama5HaveTc2.Value = true;
                Symbols.ArchHaveTrustzone.Value = true;
                Symbols.Sama5HaveTwi3.Value = true;
            }

            SelectedAtmelAt91sama5ChipSelection = this.Choice<AtmelAt91sama5ChipSelection>(choice =>
            {
                choice.Prompt("Atmel AT91SAMA5 Chip Selection");
                choice.Default(AtmelAt91sama5ChipSelection.Atsama5d33);

                choice.Option(AtmelAt91sama5ChipSelection.Atsama5d21, "ARCH_CHIP_ATSAMA5D21", "Atmel ATSAMA5D21");
                if (choice.Is(AtmelAt91sama5ChipSelection.Atsama5d21))
                {
                    Symbols.ArchChipSama5d2.Value = true;
                    Symbols.Sama5HaveClassd.Value = true;
                }

                choice.Option(AtmelAt91sama5ChipSelection.Atsama5d22, "ARCH_CHIP_ATSAMA5D22", "Atmel ATSAMA5D22");
                if (choice.Is(AtmelAt91sama5ChipSelection.Atsama5d22))
                {
                    Symbols.ArchChipSama5d2.Value = true;
                    Symbols.Sama5HaveMcan0.Value = true;
                }

                choice.Option(AtmelAt91sama5ChipSelection.Atsama5d23, "ARCH_CHIP_ATSAMA5D23", "Atmel ATSAMA5D23");
                if (choice.Is(AtmelAt91sama5ChipSelection.Atsama5d23))
                {
                    Symbols.ArchChipSama5d2.Value = true;
                    Symbols.Sama5HaveMcan0.Value = true;
                    Symbols.Sama5HaveClassd.Value = true;
                }

                choice.Option(AtmelAt91sama5ChipSelection.Atsama5d24, "ARCH_CHIP_ATSAMA5D24", "Atmel ATSAMA5D24");
                if (choice.Is(AtmelAt91sama5ChipSelection.Atsama5d24))
                {
                    Symbols.ArchChipSama5d2.Value = true;
                    Symbols.Sama5HaveDdr32.Value = true;
                    Symbols.Sama5HaveClassd.Value = true;
                }

                choice.Option(AtmelAt91sama5ChipSelection.Atsama5d26, "ARCH_CHIP_ATSAMA5D26", "Atmel ATSAMA5D26");
                if (choice.Is(AtmelAt91sama5ChipSelection.Atsama5d26))
                {
                    Symbols.ArchChipSama5d2.Value = true;
                    Symbols.Sama5HaveDdr32.Value = true;
                    Symbols.Sama5HaveClassd.Value = true;
                }

                choice.Option(AtmelAt91sama5ChipSelection.Atsama5d27, "ARCH_CHIP_ATSAMA5D27", "Atmel ATSAMA5D27");
                if (choice.Is(AtmelAt91sama5ChipSelection.Atsama5d27))
                {
                    Symbols.ArchChipSama5d2.Value = true;
                    Symbols.Sama5HaveMcan0.Value = true;
                    Symbols.Sama5HaveMcan1.Value = true;
                    Symbols.Sama5HaveDdr32.Value = true;
                    Symbols.Sama5HaveSdmmc.Value = true;
                    Symbols.Sama5HaveGmac.Value = true;
                    Symbols.Sama5HaveClassd.Value = true;
                }

                choice.Option(AtmelAt91sama5ChipSelection.Atsama5d28, "ARCH_CHIP_ATSAMA5D28", "Atmel ATSAMA5D28");
                if (choice.Is(AtmelAt91sama5ChipSelection.Atsama5d28))
                {
                    Symbols.ArchChipSama5d2.Value = true;
                    Symbols.Sama5HaveMcan0.Value = true;
                    Symbols.Sama5HaveMcan1.Value = true;
                    Symbols.Sama5HaveDdr32.Value = true;
                    Symbols.Sama5HaveClassd.Value = true;
                }

                choice.Option(AtmelAt91sama5ChipSelection.Atsama5d31, "ARCH_CHIP_ATSAMA5D31", "Atmel ATSAMA5D31");
                if (choice.Is(AtmelAt91sama5ChipSelection.Atsama5d31))
                {
                    Symbols.ArchChipSama5d3.Value = true;
                    Symbols.Sama5HaveEmaca.Value = true;
                    Symbols.Sama5HaveHsmci2.Value = true;
                    Symbols.Sama5HaveLcdc.Value = true;
                    Symbols.Sama5HaveUart0.Value = true;
                    Symbols.Sama5HaveUart1.Value = true;
                    Symbols.ArchNandHwecc.Value = true;
                }

                choice.Option(AtmelAt91sama5ChipSelection.Atsama5d33, "ARCH_CHIP_ATSAMA5D33", "Atmel ATSAMA5D33");
                if (choice.Is(AtmelAt91sama5ChipSelection.Atsama5d33))
                {
                    Symbols.ArchChipSama5d3.Value = true;
                    Symbols.Sama5HaveGmac.Value = true;
                    Symbols.Sama5HaveLcdc.Value = true;
                    Symbols.ArchNandHwecc.Value = true;
                }

                choice.Option(AtmelAt91sama5ChipSelection.Atsama5d34, "ARCH_CHIP_ATSAMA5D34", "Atmel ATSAMA5D34");
                if (choice.Is(AtmelAt91sama5ChipSelection.Atsama5d34))
                {
                    Symbols.ArchChipSama5d3.Value = true;
                    Symbols.Sama5HaveGmac.Value = true;
                    Symbols.Sama5HaveHsmci2.Value = true;
                    Symbols.Sama5HaveLcdc.Value = true;
                    Symbols.Sama5HaveCan0.Value = true;
                    Symbols.Sama5HaveCan1.Value = true;
                    Symbols.ArchNandHwecc.Value = true;
                }

                choice.Option(AtmelAt91sama5ChipSelection.Atsama5d35, "ARCH_CHIP_ATSAMA5D35", "Atmel ATSAMA5D35");
                if (choice.Is(AtmelAt91sama5ChipSelection.Atsama5d35))
                {
                    Symbols.ArchChipSama5d3.Value = true;
                    Symbols.Sama5HaveEmaca.Value = true;
                    Symbols.Sama5HaveGmac.Value = true;
                    Symbols.Sama5HaveHsmci2.Value = true;
                    Symbols.Sama5HaveUart0.Value = true;
                    Symbols.Sama5HaveUart1.Value = true;
                    Symbols.Sama5HaveCan0.Value = true;
                    Symbols.Sama5HaveCan1.Value = true;
                    Symbols.Sama5HaveTc1.Value = true;
                    Symbols.ArchNandHwecc.Value = true;
                }

                choice.Option(AtmelAt91sama5ChipSelection.Atsama5d36, "ARCH_CHIP_ATSAMA5D36", "Atmel ATSAMA5D356");
                if (choice.Is(AtmelAt91sama5ChipSelection.Atsama5d36))
                {
                    Symbols.ArchChipSama5d3.Value = true;
                    Symbols.Sama5HaveEmaca.Value = true;
                    Symbols.Sama5HaveGmac.Value = true;
                    Symbols.Sama5HaveHsmci2.Value = true;
                    Symbols.Sama5HaveLcdc.Value = true;
                    Symbols.Sama5HaveUart0.Value = true;
                    Symbols.Sama5HaveUart1.Value = true;
                    Symbols.Sama5HaveCan0.Value = true;
                    Symbols.Sama5HaveCan1.Value = true;
                    Symbols.Sama5HaveTc1.Value = true;
                    Symbols.ArchNandHwecc.Value = true;
                }

                choice.Option(AtmelAt91sama5ChipSelection.Atsama5d41, "ARCH_CHIP_ATSAMA5D41", "Atmel ATSAMA5D41");
                if (choice.Is(AtmelAt91sama5ChipSelection.Atsama5d41))
                {
                    Symbols.ArchChipSama5d4.Value = true;
                }

                choice.Option(AtmelAt91sama5ChipSelection.Atsama5d42, "ARCH_CHIP_ATSAMA5D42", "Atmel ATSAMA5D42");
                if (choice.Is(AtmelAt91sama5ChipSelection.Atsama5d42))
                {
                    Symbols.ArchChipSama5d4.Value = true;
                    Symbols.Sama5HaveDdr32.Value = true;
                }

                choice.Option(AtmelAt91sama5ChipSelection.Atsama5d43, "ARCH_CHIP_ATSAMA5D43", "Atmel ATSAMA5D43");
                if (choice.Is(AtmelAt91sama5ChipSelection.Atsama5d43))
                {
                    Symbols.ArchChipSama5d4.Value = true;
                    Symbols.Sama5HaveVdec.Value = true;
                }

                choice.Option(AtmelAt91sama5ChipSelection.Atsama5d44, "ARCH_CHIP_ATSAMA5D44", "Atmel ATSAMA5D44");
                if (choice.Is(AtmelAt91sama5ChipSelection.Atsama5d44))
                {
                    Symbols.ArchChipSama5d4.Value = true;
                    Symbols.Sama5HaveDdr32.Value = true;
                    Symbols.Sama5HaveVdec.Value = true;
                }
            });

            PeripheralSupport = this.Add(new Sama5PeripheralSupportMenu());

            Sama5Systemreset = this.Config<bool>("SAMA5_SYSTEMRESET")
                .Prompt("Enable System Reset")
                .Help("Enable up_systemreset");
            if (Symbols.Sama5Systemreset.Value)
            {
                Symbols.ArchHaveReset.Value = true;
            }

            if (Sama5Systemreset.Value && Sama5HaveRstcExtrst.Value)
            {
                Sama5ExtresetErst = this.Config<int>("SAMA5_EXTRESET_ERST")
                    .Prompt("Drive External nRST duration")
                    .Default(0)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("16"))
                    .Help("Define if the external reset (nRST) will be generated in up_systemreset\nand for how long:\n\n- A value of 0 will not drive the external reset\n- A value of 1-16 will drive the external reset for 2^SAMA5_EXTRESET_ERST\n  slow clock cycles.");
            }

            Sama5PioIrq = this.Config<bool>("SAMA5_PIO_IRQ")
                .Prompt("PIO pin interrupts")
                .Help("Enable support for interrupting PIO pins");

            if (Sama5PioIrq.Value)
            {
                Sama5PioaIrq = this.Config<bool>("SAMA5_PIOA_IRQ")
                    .Prompt("PIOA interrupts")
                    .Default(false);

                Sama5PiobIrq = this.Config<bool>("SAMA5_PIOB_IRQ")
                    .Prompt("PIOB interrupts")
                    .Default(false);

                Sama5PiocIrq = this.Config<bool>("SAMA5_PIOC_IRQ")
                    .Prompt("PIOC interrupts")
                    .Default(false);

                Sama5PiodIrq = this.Config<bool>("SAMA5_PIOD_IRQ")
                    .Prompt("PIOD interrupts")
                    .Default(false);

                if (Sama5HavePioe.Value)
                {
                    Sama5PioeIrq = this.Config<bool>("SAMA5_PIOE_IRQ")
                        .Prompt("PIOE interrupts")
                        .Default(false);
                }
            }

            if (Sama5Flexcom.Value)
            {
                FlexcomConfiguration = this.Add(new Sama5FlexcomConfigurationMenu());
            }

            if (Symbols.Sama5Dbgu.Value)
            {
                DbguConfiguration = this.Add(new Sama5DbguConfigurationMenu());
            }

            if (Symbols.Sama5d2Classd.Value)
            {
                ClassDPeripheralConfiguration = this.Add(new Sama5ClassDPeripheralConfigurationMenu());
            }

            if (Symbols.Sama5Lcdc.Value)
            {
                LcdcConfiguration = this.Add(new Sama5LcdcConfigurationMenu());
            }

            if (Sama5Mcan.Value)
            {
                Sama5McanQueueMode = this.Config<bool>("SAMA5_MCAN_QUEUE_MODE")
                    .Prompt("MCAN QUEUE mode (vs FIFO mode)")
                    .Default(false);

                McanDeviceDriverOptions = this.Add(new Sama5McanDeviceDriverOptionsMenu());
            }

            if (Symbols.Sama5Gmac.Value)
            {
                GmacDeviceDriverOptions = this.Add(new Sama5GmacDeviceDriverOptionsMenu());
            }

            if (Symbols.Sama5Emaca.Value)
            {
                EmacDeviceDriverOptions = this.Add(new Sama5EmacDeviceDriverOptionsMenu());
            }

            if (Symbols.Sama5Emacb.Value)
            {
                EmacDeviceDriverOptions2 = this.Add(new Sama5EmacDeviceDriverOptionsMenu2());
            }

            if (Symbols.Sama5Emaca.Value || Symbols.Sama5Emac0.Value || Symbols.Sama5Emac1.Value || Symbols.Sama5Gmac.Value)
            {
                SelectedWhichDeviceIsEth0 = this.Choice<WhichDeviceIsEth0>(choice =>
                {
                    choice.Prompt("Which device is eth0");
                    choice.Default(WhichDeviceIsEth0.GmacIseth0, when: static () => Symbols.Sama5Gmac.Value);
                    choice.Default(WhichDeviceIsEth0.EmacIseth0, when: static () => Symbols.Sama5Emaca.Value && !Symbols.Sama5Gmac.Value);
                    choice.Default(WhichDeviceIsEth0.Emac0Iseth0, when: static () => Symbols.Sama5Emac0.Raw & !Symbols.SamEmac.Raw & (RuleValue)(!Symbols.Sama5Gmac.Value));
                    choice.Default(WhichDeviceIsEth0.Emac1Iseth0, when: static () => Symbols.Sama5Emac1.Raw & !Symbols.SamEmac.Raw & (RuleValue)(!Symbols.Sama5Emac0.Value) & (RuleValue)(!Symbols.Sama5Gmac.Value));

                    if (Symbols.Sama5Emaca.Value)
                    {
                        choice.Option(WhichDeviceIsEth0.EmacIseth0, "SAMA5_EMAC_ISETH0", "EMAC is eth0");
                    }

                    if (Symbols.Sama5Emac0.Value)
                    {
                        choice.Option(WhichDeviceIsEth0.Emac0Iseth0, "SAMA5_EMAC0_ISETH0", "EMAC0 is eth0");
                    }

                    if (Symbols.Sama5Emac1.Value)
                    {
                        choice.Option(WhichDeviceIsEth0.Emac1Iseth0, "SAMA5_EMAC1_ISETH0", "EMAC1 is eth0");
                    }

                    if (Symbols.Sama5Gmac.Value)
                    {
                        choice.Option(WhichDeviceIsEth0.GmacIseth0, "SAMA5_GMAC_ISETH0", "GMAC is ETH0");
                    }
                });
            }

            if (Symbols.Sama5Can0.Value || Symbols.Sama5Can1.Value)
            {
                CanDeviceDriverOptions = this.Add(new Sama5CanDeviceDriverOptionsMenu());
            }

            if (Symbols.Sama5Spi0.Value || Symbols.Sama5Spi1.Value)
            {
                SpiDeviceDriverOptions = this.Add(new Sama5SpiDeviceDriverOptionsMenu());
            }

            if (Symbols.Sama5Flexcom0Spi.Value || Symbols.Sama5Flexcom1Spi.Value || Symbols.Sama5Flexcom2Spi.Value || Symbols.Sama5Flexcom3Spi.Value || Symbols.Sama5Flexcom4Spi.Value)
            {
                FlexcomSpiDeviceDriverOptions = this.Add(new Sama5FlexcomSpiDeviceDriverOptionsMenu());
            }

            if (Symbols.Sama5Qspi0.Value || Symbols.Sama5Qspi1.Value)
            {
                QspiDeviceDriverConfiguration = this.Add(new Sama5QspiDeviceDriverConfigurationMenu());
            }

            if (Symbols.Sama5Twi0.Value || Symbols.Sama5Twi1.Value || Symbols.Sama5Twi2.Value || Symbols.Sama5Twi3.Value || Sama5FlexcomTwi.Value)
            {
                TwiDeviceDriverOptions = this.Add(new Sama5TwiDeviceDriverOptionsMenu());
            }

            if (Symbols.Sama5Ssc0.Value || Symbols.Sama5Ssc1.Value)
            {
                SscConfiguration = this.Add(new Sama5SscConfigurationMenu());
            }

            if (Symbols.Sama5Hsmci0.Value || Symbols.Sama5Hsmci1.Value || Symbols.Sama5Hsmci2.Value)
            {
                HsmciDeviceDriverOptions = this.Add(new Sama5HsmciDeviceDriverOptionsMenu());
            }

            if (Symbols.Sama5Udphs.Value)
            {
                UsbHighSpeedDeviceControllerDriverDcdOptions = this.Add(new Sama5UsbHighSpeedDeviceControllerDriverDcdOptionsMenu());
            }

            if (Symbols.Sama5Uhphs.Value)
            {
                UsbHighSpeedHostControllerDriverHcdOptions = this.Add(new Sama5UsbHighSpeedHostControllerDriverHcdOptionsMenu());
            }

            if (Symbols.Sama5Adc.Value)
            {
                AdcConfiguration = this.Add(new Sama5AdcConfigurationMenu());

                TouchscreenConfiguration = this.Add(new Sama5TouchscreenConfigurationMenu());
            }

            if (Sama5HaveTc.Value)
            {
                TimerCounterConfiguration = this.Add(new Sama5TimerCounterConfigurationMenu());
            }

            if (Symbols.Sama5Pwm.Value)
            {
                PwmConfiguration = this.Add(new Sama5PwmConfigurationMenu());
            }

            if (Symbols.Sama5Wdt.Value)
            {
                WatchdogConfiguration = this.Add(new Sama5WatchdogConfigurationMenu());
            }

            ExternalMemoryConfiguration = this.Add(new Sama5ExternalMemoryConfigurationMenu());

            SelectedSama5BootConfiguration = this.Choice<Sama5BootConfiguration>(choice =>
            {
                choice.Prompt("SAMA5 Boot Configuration");
                choice.Default(Sama5BootConfiguration.Isram);
                choice.Help("The startup code needs to know if the code is running from internal SRAM,\nexternal SRAM, or CS0-3 in order to initialize properly.  Note that the\nboot device is not specified for cases where the code is copied into\ninternal SRAM; those cases are all covered by SAMA5_BOOT_ISRAM.");

                choice.Option(Sama5BootConfiguration.Isram, "SAMA5_BOOT_ISRAM", "Running from internal SRAM");

                choice.Option(Sama5BootConfiguration.Sdram, "SAMA5_BOOT_SDRAM", "Running from external SDRAM");

                if (Symbols.Sama5Ebics0Nor.Value)
                {
                    choice.Option(Sama5BootConfiguration.Cs0flash, "SAMA5_BOOT_CS0FLASH", "Running in external FLASH CS0");
                    if (choice.Is(Sama5BootConfiguration.Cs0flash))
                    {
                        Symbols.ArchHaveRamfuncs.Value = true;
                    }
                }

                if (Symbols.Sama5Ebics0Sram.Value || Symbols.Sama5Ebics0Psram.Value)
                {
                    choice.Option(Sama5BootConfiguration.Cs0sram, "SAMA5_BOOT_CS0SRAM", "Running in external FLASH CS0");
                }

                if (Symbols.Sama5Ebics1Nor.Value)
                {
                    choice.Option(Sama5BootConfiguration.Cs1flash, "SAMA5_BOOT_CS1FLASH", "Running in external FLASH CS1");
                }

                if (Symbols.Sama5Ebics1Sram.Value || Symbols.Sama5Ebics1Psram.Value)
                {
                    choice.Option(Sama5BootConfiguration.Cs1sram, "SAMA5_BOOT_CS1SRAM", "Running in external FLASH CS1");
                }

                if (Symbols.Sama5Ebics2Nor.Value)
                {
                    choice.Option(Sama5BootConfiguration.Cs2flash, "SAMA5_BOOT_CS2FLASH", "Running in external FLASH CS2");
                }

                if (Symbols.Sama5Ebics2Sram.Value || Symbols.Sama5Ebics2Psram.Value)
                {
                    choice.Option(Sama5BootConfiguration.Cs2sram, "SAMA5_BOOT_CS2SRAM", "Running in external FLASH CS2");
                }

                if (Symbols.Sama5Ebics3Nor.Value)
                {
                    choice.Option(Sama5BootConfiguration.Cs2flash, "SAMA5_BOOT_CS2FLASH", "Running in external FLASH CS3");
                }

                if (Symbols.Sama5Ebics3Sram.Value || Symbols.Sama5Ebics3Psram.Value)
                {
                    choice.Option(Sama5BootConfiguration.Cs3sram, "SAMA5_BOOT_CS3SRAM", "Running in external FLASH CS3");
                }
            });

            HeapConfiguration = this.Add(new Sama5HeapConfigurationMenu());

            Sama5Sdmmc = this.Config<bool>("SAMA5_SDMMC")
                .Prompt("enable SDMMC controller")
                .Default(() => Sama5HaveSdmmc.Value)
                .Help("Enable SD Card interface SDMMC. Selects SAMA5_SDMMC SAMA5_SDMMC_DMA SDIO_DMA SCHED_HPWORK SDIO_BLOCKSETUP");
            if (Symbols.Sama5Sdmmc.Value)
            {
                Symbols.SdioDma.Value = true;
                Symbols.SchedHpwork.Value = true;
                Symbols.Mmcsd.Value = true;
                Symbols.MmcsdSdio.Value = true;
                Symbols.SdioBlocksetup.Value = true;
                Symbols.ArchHaveSdio.Value = true;
                Symbols.Sama5SdmmcDma.Raw = "y";
            }

            if (Symbols.Sama5Sdmmc.Value)
            {
                SelectedSdmmcMaximumBusSpeed = this.Choice<SdmmcMaximumBusSpeed>(choice =>
                {
                    choice.Prompt("SDMMC maximum bus speed");
                    choice.Default(SdmmcMaximumBusSpeed.Value50mhz);

                    choice.Option(SdmmcMaximumBusSpeed.Value25mhz, "SAMA5_SDMMC_25MHZ", "SDMMC 25Mhz");

                    choice.Option(SdmmcMaximumBusSpeed.Value50mhz, "SAMA5_SDMMC_50MHZ", "SDMMC 50Mhz");
                });
            }
        }
    }
}

internal sealed class Sama5PeripheralSupportMenu : Menu
{
    public Config<bool> Sama5Aes { get; private set; } = null!;
    public Config<bool> Sama5d2Classd { get; private set; } = null!;
    public Config<bool> Sama5Tdes { get; private set; } = null!;
    public Config<bool> Sama5Aesb { get; private set; } = null!;
    public Config<bool> Sama5Dbgu { get; private set; } = null!;
    public Config<bool> Sama5Pit { get; private set; } = null!;
    public Config<bool> Sama5Wdt { get; private set; } = null!;
    public Config<bool> Sama5Rtc { get; private set; } = null!;
    public Config<bool> Sama5Icm { get; private set; } = null!;
    public Config<bool> Sama5Hsmc { get; private set; } = null!;
    public Config<bool> Sama5Smd { get; private set; } = null!;
    public Config<bool> Sama5Saic { get; private set; } = null!;
    public Config<bool> Sama5Rxlp { get; private set; } = null!;
    public Config<bool> Sama5Uart0 { get; private set; } = null!;
    public Config<bool> Sama5Uart1 { get; private set; } = null!;
    public Config<bool> Sama5Uart2 { get; private set; } = null!;
    public Config<bool> Sama5Uart3 { get; private set; } = null!;
    public Config<bool> Sama5Uart4 { get; private set; } = null!;
    public Config<bool> Sama5Usart0 { get; private set; } = null!;
    public Config<bool> Sama5Usart1 { get; private set; } = null!;
    public Config<bool> Sama5Usart2 { get; private set; } = null!;
    public Config<bool> Sama5Usart3 { get; private set; } = null!;
    public Config<bool> Sama5Usart4 { get; private set; } = null!;
    public Config<bool> Sama5Flexcom0 { get; private set; } = null!;
    public Config<bool> Sama5Flexcom1 { get; private set; } = null!;
    public Config<bool> Sama5Flexcom2 { get; private set; } = null!;
    public Config<bool> Sama5Flexcom3 { get; private set; } = null!;
    public Config<bool> Sama5Flexcom4 { get; private set; } = null!;
    public Config<bool> Sama5Twi0 { get; private set; } = null!;
    public Config<bool> Sama5Twi1 { get; private set; } = null!;
    public Config<bool> Sama5Twi2 { get; private set; } = null!;
    public Config<bool> Sama5Twi3 { get; private set; } = null!;
    public Config<bool> Sama5Sdmmc { get; private set; } = null!;
    public Config<bool> Sama5Hsmci0 { get; private set; } = null!;
    public Config<bool> Sama5Hsmci1 { get; private set; } = null!;
    public Config<bool> Sama5Hsmci2 { get; private set; } = null!;
    public Config<bool> Sama5Sbm { get; private set; } = null!;
    public Config<bool> Sama5Sfc { get; private set; } = null!;
    public Config<bool> Sama5Spi0 { get; private set; } = null!;
    public Config<bool> Sama5Spi1 { get; private set; } = null!;
    public Config<bool> Sama5Spi2 { get; private set; } = null!;
    public Config<bool> Sama5Qspi0 { get; private set; } = null!;
    public Config<bool> Sama5Qspi1 { get; private set; } = null!;
    public Config<bool> Sama5Tc0 { get; private set; } = null!;
    public Config<bool> Sama5Tc1 { get; private set; } = null!;
    public Config<bool> Sama5Tc2 { get; private set; } = null!;
    public Config<bool> Sama5Pwm { get; private set; } = null!;
    public Config<bool> Sama5Adc { get; private set; } = null!;
    public Config<bool> Sama5Dmac0 { get; private set; } = null!;
    public Config<bool> Sama5Dmac1 { get; private set; } = null!;
    public Config<bool> Sama5Xdmac0 { get; private set; } = null!;
    public Config<bool> Sama5Xdmac1 { get; private set; } = null!;
    public Config<bool> Sama5Uhphs { get; private set; } = null!;
    public Config<bool> Sama5Udphs { get; private set; } = null!;
    public Config<bool> Sama5Gmac { get; private set; } = null!;
    public Config<bool> Sama5Emaca { get; private set; } = null!;
    public Config<bool> Sama5Emacb { get; private set; } = null!;
    public Config<bool> Sama5Emac0 { get; private set; } = null!;
    public Config<bool> Sama5Emac1 { get; private set; } = null!;
    public Config<bool> Sama5Lcdc { get; private set; } = null!;
    public Config<bool> Sama5Isi { get; private set; } = null!;
    public Config<bool> Sama5Ssc0 { get; private set; } = null!;
    public Config<bool> Sama5Ssc1 { get; private set; } = null!;
    public Config<bool> Sama5Can0 { get; private set; } = null!;
    public Config<bool> Sama5Can1 { get; private set; } = null!;
    public Config<bool> Sama5Mcan0 { get; private set; } = null!;
    public Config<bool> Sama5Mcan1 { get; private set; } = null!;
    public Config<bool> Sama5Sha { get; private set; } = null!;
    public Config<bool> Sama5Trng { get; private set; } = null!;
    public Config<bool> Sama5Arm { get; private set; } = null!;
    public Config<bool> Sama5Fuse { get; private set; } = null!;
    public Config<bool> Sama5Mpddrc { get; private set; } = null!;
    public Config<bool> Sama5Vdec { get; private set; } = null!;

    internal Sama5PeripheralSupportMenu() : base("SAMA5 Peripheral Support")
    {
        Sama5Aes = this.Config<bool>("SAMA5_AES")
            .Prompt("Advanced Encryption Standard (AES)")
            .Default(false);

        if (Symbols.Sama5HaveClassd.Value)
        {
            Sama5d2Classd = this.Config<bool>("SAMA5D2_CLASSD")
                .Prompt("Class D Audio (CLASSD)")
                .Default(false);
        }

        Sama5Tdes = this.Config<bool>("SAMA5_TDES")
            .Prompt("Triple Data Encryption Standard (TDES)")
            .Default(false);

        if (Symbols.Sama5HaveAesb.Value)
        {
            Sama5Aesb = this.Config<bool>("SAMA5_AESB")
                .Prompt("Advanced Encryption Bridge (AESB)")
                .Default(false);
        }

        Sama5Dbgu = this.Config<bool>("SAMA5_DBGU")
            .Prompt("Debug Unit (DBGU)")
            .Default(false);
        if (Symbols.Sama5Dbgu.Value)
        {
            Symbols.OtherUartSerialdriver.Value = true;
        }

        Sama5Pit = this.Config<bool>("SAMA5_PIT")
            .Prompt("Periodic Interval Timer (PIT)")
            .Default(false);

        Sama5Wdt = this.Config<bool>("SAMA5_WDT")
            .Prompt("Watchdog timer (WDT)")
            .Default(false);
        if (Symbols.Sama5Wdt.Value)
        {
            Symbols.Watchdog.Value = true;
        }

        Sama5Rtc = this.Config<bool>("SAMA5_RTC")
            .Prompt("Real time clock calendar (RTC)")
            .Default(false);
        if (Symbols.Sama5Rtc.Value)
        {
            Symbols.Rtc.Value = true;
            Symbols.RtcDatetime.Value = true;
        }

        if (Symbols.Sama5HaveIcm.Value)
        {
            Sama5Icm = this.Config<bool>("SAMA5_ICM")
                .Prompt("Integrity Check Monitor (ICM)")
                .Default(false);
        }

        Sama5Hsmc = this.Config<bool>("SAMA5_HSMC")
            .Prompt("Static Memory Controller (HSMC)")
            .Default(false);

        Sama5Smd = this.Config<bool>("SAMA5_SMD")
            .Prompt("SMD Soft Modem (SMD)")
            .Default(false);

        if (Symbols.Sama5HaveSaic.Value)
        {
            Sama5Saic = this.Config<bool>("SAMA5_SAIC")
                .Prompt("Secure Advanced Interrupt Controller (SAIC)")
                .Default(false);
        }

        if (Symbols.Sama5HaveRxlp.Value)
        {
            Sama5Rxlp = this.Config<bool>("SAMA5_RXLP")
                .Prompt("Low power asynchronous receiver")
                .Default(true);
        }

        if (Symbols.Sama5HaveUart0.Value)
        {
            Sama5Uart0 = this.Config<bool>("SAMA5_UART0")
                .Prompt("UART 0")
                .Default(true);
            if (Symbols.Sama5Uart0.Value)
            {
                Symbols.Uart0Serialdriver.Value = true;
                Symbols.ArchHaveSerialTermios.Value = true;
            }
        }

        if (Symbols.Sama5HaveUart1.Value)
        {
            Sama5Uart1 = this.Config<bool>("SAMA5_UART1")
                .Prompt("UART 1")
                .Default(false);
            if (Symbols.Sama5Uart1.Value)
            {
                Symbols.Uart1Serialdriver.Value = true;
                Symbols.ArchHaveSerialTermios.Value = true;
            }
        }

        if (Symbols.Sama5HaveUart2.Value)
        {
            Sama5Uart2 = this.Config<bool>("SAMA5_UART2")
                .Prompt("UART 2")
                .Default(false);
            if (Symbols.Sama5Uart2.Value)
            {
                Symbols.Uart2Serialdriver.Value = true;
                Symbols.ArchHaveSerialTermios.Value = true;
            }
        }

        if (Symbols.Sama5HaveUart3.Value)
        {
            Sama5Uart3 = this.Config<bool>("SAMA5_UART3")
                .Prompt("UART 3")
                .Default(false);
            if (Symbols.Sama5Uart3.Value)
            {
                Symbols.Uart3Serialdriver.Value = true;
                Symbols.ArchHaveSerialTermios.Value = true;
            }
        }

        if (Symbols.Sama5HaveUart4.Value)
        {
            Sama5Uart4 = this.Config<bool>("SAMA5_UART4")
                .Prompt("UART 4")
                .Default(false);
            if (Symbols.Sama5Uart4.Value)
            {
                Symbols.Uart1Serialdriver.Value = true;
                Symbols.ArchHaveSerialTermios.Value = true;
            }
        }

        if (Symbols.Sama5HaveUsart0.Value)
        {
            Sama5Usart0 = this.Config<bool>("SAMA5_USART0")
                .Prompt("USART 0")
                .Default(false);
            if (Symbols.Sama5Usart0.Value)
            {
                Symbols.Usart0Serialdriver.Value = true;
                Symbols.ArchHaveSerialTermios.Value = true;
            }
        }

        if (Symbols.Sama5HaveUsart1.Value)
        {
            Sama5Usart1 = this.Config<bool>("SAMA5_USART1")
                .Prompt("USART 1")
                .Default(false);
            if (Symbols.Sama5Usart1.Value)
            {
                Symbols.Usart1Serialdriver.Value = true;
                Symbols.ArchHaveSerialTermios.Value = true;
            }
        }

        if (Symbols.Sama5HaveUsart2.Value)
        {
            Sama5Usart2 = this.Config<bool>("SAMA5_USART2")
                .Prompt("USART 2")
                .Default(false);
            if (Symbols.Sama5Usart2.Value)
            {
                Symbols.Usart2Serialdriver.Value = true;
                Symbols.ArchHaveSerialTermios.Value = true;
            }
        }

        if (Symbols.Sama5HaveUsart3.Value)
        {
            Sama5Usart3 = this.Config<bool>("SAMA5_USART3")
                .Prompt("USART 3")
                .Default(false);
            if (Symbols.Sama5Usart3.Value)
            {
                Symbols.Usart3Serialdriver.Value = true;
                Symbols.ArchHaveSerialTermios.Value = true;
            }
        }

        if (Symbols.Sama5HaveUsart4.Value)
        {
            Sama5Usart4 = this.Config<bool>("SAMA5_USART4")
                .Prompt("USART 4")
                .Default(false);
            if (Symbols.Sama5Usart4.Value)
            {
                Symbols.Usart4Serialdriver.Value = true;
                Symbols.ArchHaveSerialTermios.Value = true;
            }
        }

        if (Symbols.Sama5HaveFlexcom0.Value)
        {
            Sama5Flexcom0 = this.Config<bool>("SAMA5_FLEXCOM0")
                .Prompt("FLEXCOM 0")
                .Default(false);
            if (Symbols.Sama5Flexcom0.Value)
            {
                Symbols.Sama5Flexcom.Value = true;
            }
        }

        if (Symbols.Sama5HaveFlexcom1.Value)
        {
            Sama5Flexcom1 = this.Config<bool>("SAMA5_FLEXCOM1")
                .Prompt("FLEXCOM 1")
                .Default(false);
            if (Symbols.Sama5Flexcom1.Value)
            {
                Symbols.Sama5Flexcom.Value = true;
            }
        }

        if (Symbols.Sama5HaveFlexcom2.Value)
        {
            Sama5Flexcom2 = this.Config<bool>("SAMA5_FLEXCOM2")
                .Prompt("FLEXCOM 2")
                .Default(false);
            if (Symbols.Sama5Flexcom2.Value)
            {
                Symbols.Sama5Flexcom.Value = true;
            }
        }

        if (Symbols.Sama5HaveFlexcom3.Value)
        {
            Sama5Flexcom3 = this.Config<bool>("SAMA5_FLEXCOM3")
                .Prompt("FLEXCOM 3")
                .Default(false);
            if (Symbols.Sama5Flexcom3.Value)
            {
                Symbols.Sama5Flexcom.Value = true;
            }
        }

        if (Symbols.Sama5HaveFlexcom4.Value)
        {
            Sama5Flexcom4 = this.Config<bool>("SAMA5_FLEXCOM4")
                .Prompt("FLEXCOM 4")
                .Default(false);
            if (Symbols.Sama5Flexcom4.Value)
            {
                Symbols.Sama5Flexcom.Value = true;
            }
        }

        Sama5Twi0 = this.Config<bool>("SAMA5_TWI0")
            .Prompt("Two-Wire Interface 0 (TWI0)")
            .Default(false);

        Sama5Twi1 = this.Config<bool>("SAMA5_TWI1")
            .Prompt("Two-Wire Interface 1 (TWI1)")
            .Default(false);

        Sama5Twi2 = this.Config<bool>("SAMA5_TWI2")
            .Prompt("Two-Wire Interface 2 (TWI2)")
            .Default(false);

        if (Symbols.Sama5HaveTwi3.Value)
        {
            Sama5Twi3 = this.Config<bool>("SAMA5_TWI3")
                .Prompt("Two-Wire Interface 3 (TWI3)")
                .Default(false);
        }

        if (Symbols.Sama5HaveSdmmc.Value)
        {
            Sama5Sdmmc = this.Config<bool>("SAMA5_SDMMC")
                .Prompt("Secure Digital Multimedia Card Interface (SDMMC)")
                .Default(false);
            if (Symbols.Sama5Sdmmc.Value)
            {
                Symbols.ArchHaveSdio.Value = true;
            }
        }

        Sama5Hsmci0 = this.Config<bool>("SAMA5_HSMCI0")
            .Prompt("High Speed Multimedia Card Interface 0 (HSMCI0)")
            .Default(false);
        if (Symbols.Sama5Hsmci0.Value)
        {
            Symbols.ArchHaveSdio.Value = true;
        }

        Sama5Hsmci1 = this.Config<bool>("SAMA5_HSMCI1")
            .Prompt("High Speed Multimedia Card Interface 1 (HSMCI1)")
            .Default(false);
        if (Symbols.Sama5Hsmci1.Value)
        {
            Symbols.ArchHaveSdio.Value = true;
        }

        if (Symbols.Sama5HaveHsmci2.Value)
        {
            Sama5Hsmci2 = this.Config<bool>("SAMA5_HSMCI2")
                .Prompt("High Speed Multimedia Card Interface 2 (HSMCI2)")
                .Default(false);
            if (Symbols.Sama5Hsmci2.Value)
            {
                Symbols.ArchHaveSdio.Value = true;
            }
        }

        if (Symbols.Sama5HaveSbm.Value)
        {
            Sama5Sbm = this.Config<bool>("SAMA5_SBM")
                .Prompt("Secure Box Module (SBM)")
                .Default(false);
        }

        if (Symbols.Sama5HaveSfc.Value)
        {
            Sama5Sfc = this.Config<bool>("SAMA5_SFC")
                .Prompt("Secure Fuse Controller (SFC)")
                .Default(false);
        }

        Sama5Spi0 = this.Config<bool>("SAMA5_SPI0")
            .Prompt("Serial Peripheral Interface 0 (SPI0)")
            .Default(false);

        Sama5Spi1 = this.Config<bool>("SAMA5_SPI1")
            .Prompt("Serial Peripheral Interface 1 (SPI1)")
            .Default(false);

        if (Symbols.Sama5HaveSpi2.Value)
        {
            Sama5Spi2 = this.Config<bool>("SAMA5_SPI2")
                .Prompt("Serial Peripheral Interface 2 (SPI2)")
                .Default(false);
        }

        if (Symbols.Sama5HaveQspi0.Value)
        {
            Sama5Qspi0 = this.Config<bool>("SAMA5_QSPI0")
                .Prompt("Quad SPI interface 0 (QSPI0)")
                .Default(false);
        }

        if (Symbols.Sama5HaveQspi1.Value)
        {
            Sama5Qspi1 = this.Config<bool>("SAMA5_QSPI1")
                .Prompt("Quad SPI interface 1 (QSPI1)")
                .Default(false);
        }

        Sama5Tc0 = this.Config<bool>("SAMA5_TC0")
            .Prompt("Timer Counter 0 (ch. 0, 1, 2) (TC0)")
            .Default(false);
        if (Symbols.Sama5Tc0.Value)
        {
            Symbols.Sama5HaveTc.Value = true;
        }

        if (Symbols.Sama5HaveTc1.Value)
        {
            Sama5Tc1 = this.Config<bool>("SAMA5_TC1")
                .Prompt("Timer Counter 1 (ch. 3, 4, 5) (TC1)")
                .Default(false);
            if (Symbols.Sama5Tc1.Value)
            {
                Symbols.Sama5HaveTc.Value = true;
            }
        }

        if (Symbols.Sama5HaveTc2.Value)
        {
            Sama5Tc2 = this.Config<bool>("SAMA5_TC2")
                .Prompt("Timer Counter 2 (ch. 6, 7, 8) (TC2)")
                .Default(false);
            if (Symbols.Sama5Tc2.Value)
            {
                Symbols.Sama5HaveTc.Value = true;
            }
        }

        Sama5Pwm = this.Config<bool>("SAMA5_PWM")
            .Prompt("Pulse Width Modulation Controller (PWM)")
            .Default(false);
        if (Symbols.Sama5Pwm.Value)
        {
            Symbols.Pwm.Value = true;
        }

        Sama5Adc = this.Config<bool>("SAMA5_ADC")
            .Prompt("Touch Screen / ADC Controller (ADC)")
            .Default(false);
        if (Symbols.Sama5Adc.Value)
        {
            Symbols.Analog.Value = true;
            Symbols.Adc.Value = true;
        }

        if (Symbols.Sama5HaveDma.Value)
        {
            Sama5Dmac0 = this.Config<bool>("SAMA5_DMAC0")
                .Prompt("DMA Controller 0 (DMAC0)")
                .Default(false);
            if (Symbols.Sama5Dmac0.Value)
            {
                Symbols.ArchDma.Value = true;
            }
        }

        if (Symbols.Sama5HaveDma.Value)
        {
            Sama5Dmac1 = this.Config<bool>("SAMA5_DMAC1")
                .Prompt("DMA Controller 1 (DMAC1)")
                .Default(false);
            if (Symbols.Sama5Dmac1.Value)
            {
                Symbols.ArchDma.Value = true;
            }
        }

        if (Symbols.Sama5HaveXdma.Value)
        {
            Sama5Xdmac0 = this.Config<bool>("SAMA5_XDMAC0")
                .Prompt("XDMA Controller (XDMAC0, always secure)")
                .Default(false);
            if (Symbols.Sama5Xdmac0.Value)
            {
                Symbols.ArchDma.Value = true;
            }
        }

        if (Symbols.Sama5HaveXdma.Value)
        {
            Sama5Xdmac1 = this.Config<bool>("SAMA5_XDMAC1")
                .Prompt("XDMA Controller (XDMAC1, never secure)")
                .Default(false);
            if (Symbols.Sama5Xdmac1.Value)
            {
                Symbols.ArchDma.Value = true;
            }
        }

        Sama5Uhphs = this.Config<bool>("SAMA5_UHPHS")
            .Prompt("USB Host High Speed (UHPHS)")
            .Default(false);

        Sama5Udphs = this.Config<bool>("SAMA5_UDPHS")
            .Prompt("USB Device High Speed (UDPHS)")
            .Default(false);

        if (Symbols.Sama5HaveGmac.Value)
        {
            Sama5Gmac = this.Config<bool>("SAMA5_GMAC")
                .Prompt("Gigabit Ethernet MAC (GMAC)")
                .Default(false);
            if (Symbols.Sama5Gmac.Value)
            {
                Symbols.Netdevices.Value = true;
                Symbols.ArchHavePhy.Value = true;
            }
        }

        if (Symbols.Sama5HaveEmaca.Value)
        {
            Sama5Emaca = this.Config<bool>("SAMA5_EMACA")
                .Prompt("10/100MBps Ethernet MAC (EMAC)")
                .Default(false);
            if (Symbols.Sama5Emaca.Value)
            {
                Symbols.Netdevices.Value = true;
                Symbols.ArchHavePhy.Value = true;
            }
        }

        Sama5Emacb = this.Config<bool>("SAMA5_EMACB")
            .Default(false);

        if (Symbols.Sama5HaveEmacb.Value)
        {
            Sama5Emac0 = this.Config<bool>("SAMA5_EMAC0")
                .Prompt("10/100MBps Ethernet MAC (EMAC0)")
                .Default(false);
            if (Symbols.Sama5Emac0.Value)
            {
                Symbols.Sama5Emacb.Value = true;
                Symbols.Netdevices.Value = true;
                Symbols.ArchHavePhy.Value = true;
            }
        }

        if (Symbols.Sama5HaveEmacb.Value && Symbols.Sama5HaveEmac1.Value)
        {
            Sama5Emac1 = this.Config<bool>("SAMA5_EMAC1")
                .Prompt("10/100MBps Ethernet MAC (EMAC1)")
                .Default(false);
            if (Symbols.Sama5Emac1.Value)
            {
                Symbols.Sama5Emacb.Value = true;
                Symbols.Netdevices.Value = true;
                Symbols.ArchHavePhy.Value = true;
            }
        }

        if (Symbols.Sama5HaveLcdc.Value)
        {
            Sama5Lcdc = this.Config<bool>("SAMA5_LCDC")
                .Prompt("LCD Controller (LCDC)")
                .Default(false);
        }

        Sama5Isi = this.Config<bool>("SAMA5_ISI")
            .Prompt("Image Sensor Interface (ISI)")
            .Default(false);

        if (Sama5Dmac0.Value || Sama5Xdmac0.Value || Sama5Xdmac1.Value)
        {
            Sama5Ssc0 = this.Config<bool>("SAMA5_SSC0")
                .Prompt("Synchronous Serial Controller 0 (SSC0)")
                .Default(false);
            if (Symbols.Sama5Ssc0.Value)
            {
                Symbols.I2s.Value = true;
                Symbols.Audio.Value = true;
            }
        }

        if (Sama5Dmac1.Value || Sama5Xdmac0.Value || Sama5Xdmac1.Value)
        {
            Sama5Ssc1 = this.Config<bool>("SAMA5_SSC1")
                .Prompt("Synchronous Serial Controller 1 (SSC1)")
                .Default(false);
            if (Symbols.Sama5Ssc1.Value)
            {
                Symbols.I2s.Value = true;
                Symbols.Audio.Value = true;
            }
        }

        if (Symbols.Sama5HaveCan0.Value)
        {
            Sama5Can0 = this.Config<bool>("SAMA5_CAN0")
                .Prompt("CAN controller 0 (CAN0)")
                .Default(false);
            if (Symbols.Sama5Can0.Value)
            {
                Symbols.Can.Value = true;
            }
        }

        if (Symbols.Sama5HaveCan1.Value)
        {
            Sama5Can1 = this.Config<bool>("SAMA5_CAN1")
                .Prompt("CAN controller 1 (CAN1)")
                .Default(false);
            if (Symbols.Sama5Can1.Value)
            {
                Symbols.Can.Value = true;
            }
        }

        if (Symbols.Sama5HaveMcan0.Value)
        {
            Sama5Mcan0 = this.Config<bool>("SAMA5_MCAN0")
                .Prompt("MCAN controller 0 (MCAN0)")
                .Default(false);
            if (Symbols.Sama5Mcan0.Value)
            {
                Symbols.Can.Value = true;
                Symbols.ArchHaveCanErrors.Value = true;
                Symbols.CanTxready.Value = true;
                Symbols.Sama5Mcan.Value = true;
            }
        }

        if (Symbols.Sama5HaveMcan1.Value)
        {
            Sama5Mcan1 = this.Config<bool>("SAMA5_MCAN1")
                .Prompt("MCAN controller 1 (MCAN1)")
                .Default(false);
            if (Symbols.Sama5Mcan1.Value)
            {
                Symbols.Can.Value = true;
                Symbols.ArchHaveCanErrors.Value = true;
                Symbols.CanTxready.Value = true;
                Symbols.Sama5Mcan.Value = true;
            }
        }

        Sama5Sha = this.Config<bool>("SAMA5_SHA")
            .Prompt("Secure Hash Algorithm (SHA)")
            .Default(false);

        Sama5Trng = this.Config<bool>("SAMA5_TRNG")
            .Prompt("True Random Number Generator (TRNG)")
            .Default(false);
        if (Symbols.Sama5Trng.Value)
        {
            Symbols.ArchHaveRng.Value = true;
        }

        Sama5Arm = this.Config<bool>("SAMA5_ARM")
            .Prompt("Performance Monitor Unit (ARM)")
            .Default(false);

        if (Symbols.Sama5HaveFuse.Raw)
        {
            Sama5Fuse = this.Config<bool>("SAMA5_FUSE")
                .Prompt("Fuse Controller (FUSE)")
                .Default(false);
        }

        Sama5Mpddrc = this.Config<bool>("SAMA5_MPDDRC")
            .Prompt("MPDDR controller (MPDDRC)")
            .Default(false);

        if (Symbols.Sama5HaveVdec.Value)
        {
            Sama5Vdec = this.Config<bool>("SAMA5_VDEC")
                .Prompt("Video decoder (VDEC)")
                .Default(false);
        }
    }
}

internal sealed class Sama5FlexcomConfigurationMenu : Menu
{
    public enum Flexcom0Configuration { Usart, Spi, Twi }
    public enum Flexcom1Configuration { Usart, Spi, Twi }
    public enum Flexcom2Configuration { Usart, Spi, Twi }
    public enum Flexcom3Configuration { Usart, Spi, Twi }
    public enum Flexcom4Configuration { Usart, Spi, Twi }
    public Choice<Flexcom0Configuration> SelectedFlexcom0Configuration { get; private set; } = null!;
    public Choice<Flexcom1Configuration> SelectedFlexcom1Configuration { get; private set; } = null!;
    public Choice<Flexcom2Configuration> SelectedFlexcom2Configuration { get; private set; } = null!;
    public Choice<Flexcom3Configuration> SelectedFlexcom3Configuration { get; private set; } = null!;
    public Choice<Flexcom4Configuration> SelectedFlexcom4Configuration { get; private set; } = null!;

    internal Sama5FlexcomConfigurationMenu() : base("Flexcom Configuration")
    {
        if (Symbols.Sama5Flexcom0.Value)
        {
            SelectedFlexcom0Configuration = this.Choice<Flexcom0Configuration>(choice =>
            {
                choice.Prompt("FLEXCOM0 Configuration");
                choice.Default(Flexcom0Configuration.Usart);

                choice.Option(Flexcom0Configuration.Usart, "SAMA5_FLEXCOM0_USART", "USART");
                if (choice.Is(Flexcom0Configuration.Usart))
                {
                    Symbols.Sama5FlexcomUsart.Value = true;
                    Symbols.Usart0Serialdriver.Value = true;
                    Symbols.ArchHaveSerialTermios.Value = true;
                }

                choice.Option(Flexcom0Configuration.Spi, "SAMA5_FLEXCOM0_SPI", "SPI");
                if (choice.Is(Flexcom0Configuration.Spi))
                {
                    Symbols.Sama5FlexcomSpi.Value = true;
                }

                choice.Option(Flexcom0Configuration.Twi, "SAMA5_FLEXCOM0_TWI", "TWI");
                if (choice.Is(Flexcom0Configuration.Twi))
                {
                    Symbols.Sama5FlexcomTwi.Value = true;
                    Symbols.Sama5FlexcomTwi0.Value = true;
                }
            });
        }

        if (Symbols.Sama5Flexcom1.Value)
        {
            SelectedFlexcom1Configuration = this.Choice<Flexcom1Configuration>(choice =>
            {
                choice.Prompt("FLEXCOM1 Configuration");
                choice.Default(Flexcom1Configuration.Usart);

                choice.Option(Flexcom1Configuration.Usart, "SAMA5_FLEXCOM1_USART", "USART");
                if (choice.Is(Flexcom1Configuration.Usart))
                {
                    Symbols.Sama5FlexcomUsart.Value = true;
                    Symbols.Usart1Serialdriver.Value = true;
                    Symbols.ArchHaveSerialTermios.Value = true;
                }

                choice.Option(Flexcom1Configuration.Spi, "SAMA5_FLEXCOM1_SPI", "SPI");
                if (choice.Is(Flexcom1Configuration.Spi))
                {
                    Symbols.Sama5FlexcomSpi.Value = true;
                }

                choice.Option(Flexcom1Configuration.Twi, "SAMA5_FLEXCOM1_TWI", "TWI");
                if (choice.Is(Flexcom1Configuration.Twi))
                {
                    Symbols.Sama5FlexcomTwi.Value = true;
                    Symbols.Sama5FlexcomTwi1.Value = true;
                }
            });
        }

        if (Symbols.Sama5Flexcom2.Value)
        {
            SelectedFlexcom2Configuration = this.Choice<Flexcom2Configuration>(choice =>
            {
                choice.Prompt("FLEXCOM2 Configuration");
                choice.Default(Flexcom2Configuration.Usart);

                choice.Option(Flexcom2Configuration.Usart, "SAMA5_FLEXCOM2_USART", "USART");
                if (choice.Is(Flexcom2Configuration.Usart))
                {
                    Symbols.Sama5FlexcomUsart.Value = true;
                    Symbols.Usart2Serialdriver.Value = true;
                    Symbols.ArchHaveSerialTermios.Value = true;
                }

                choice.Option(Flexcom2Configuration.Spi, "SAMA5_FLEXCOM2_SPI", "SPI");
                if (choice.Is(Flexcom2Configuration.Spi))
                {
                    Symbols.Sama5FlexcomSpi.Value = true;
                }

                choice.Option(Flexcom2Configuration.Twi, "SAMA5_FLEXCOM2_TWI", "TWI");
                if (choice.Is(Flexcom2Configuration.Twi))
                {
                    Symbols.Sama5FlexcomTwi.Value = true;
                    Symbols.Sama5FlexcomTwi2.Value = true;
                }
            });
        }

        if (Symbols.Sama5Flexcom3.Value)
        {
            SelectedFlexcom3Configuration = this.Choice<Flexcom3Configuration>(choice =>
            {
                choice.Prompt("FLEXCOM3 Configuration");
                choice.Default(Flexcom3Configuration.Usart);

                choice.Option(Flexcom3Configuration.Usart, "SAMA5_FLEXCOM3_USART", "USART");
                if (choice.Is(Flexcom3Configuration.Usart))
                {
                    Symbols.Sama5FlexcomUsart.Value = true;
                    Symbols.Usart3Serialdriver.Value = true;
                    Symbols.ArchHaveSerialTermios.Value = true;
                }

                choice.Option(Flexcom3Configuration.Spi, "SAMA5_FLEXCOM3_SPI", "SPI");
                if (choice.Is(Flexcom3Configuration.Spi))
                {
                    Symbols.Sama5FlexcomSpi.Value = true;
                }

                choice.Option(Flexcom3Configuration.Twi, "SAMA5_FLEXCOM3_TWI", "TWI");
                if (choice.Is(Flexcom3Configuration.Twi))
                {
                    Symbols.Sama5FlexcomTwi.Value = true;
                    Symbols.Sama5FlexcomTwi3.Value = true;
                }
            });
        }

        if (Symbols.Sama5Flexcom4.Value)
        {
            SelectedFlexcom4Configuration = this.Choice<Flexcom4Configuration>(choice =>
            {
                choice.Prompt("FLEXCOM4 Configuration");
                choice.Default(Flexcom4Configuration.Usart);

                choice.Option(Flexcom4Configuration.Usart, "SAMA5_FLEXCOM4_USART", "USART");
                if (choice.Is(Flexcom4Configuration.Usart))
                {
                    Symbols.Sama5FlexcomUsart.Value = true;
                    Symbols.Usart4Serialdriver.Value = true;
                    Symbols.ArchHaveSerialTermios.Value = true;
                }

                choice.Option(Flexcom4Configuration.Spi, "SAMA5_FLEXCOM4_SPI", "SPI");
                if (choice.Is(Flexcom4Configuration.Spi))
                {
                    Symbols.Sama5FlexcomSpi.Value = true;
                }

                choice.Option(Flexcom4Configuration.Twi, "SAMA5_FLEXCOM4_TWI", "TWI");
                if (choice.Is(Flexcom4Configuration.Twi))
                {
                    Symbols.Sama5FlexcomTwi.Value = true;
                    Symbols.Sama5FlexcomTwi4.Value = true;
                }
            });
        }
    }
}

internal sealed class Sama5DbguConfigurationMenu : Menu
{
    public Config<bool> Sama5DbguConsole { get; private set; } = null!;
    public Config<int> Sama5DbguRxbufsize { get; private set; } = null!;
    public Config<int> Sama5DbguTxbufsize { get; private set; } = null!;
    public Config<bool> Sama5DbguNoconfig { get; private set; } = null!;
    public Config<int> Sama5DbguBaud { get; private set; } = null!;
    public Config<int> Sama5DbguParity { get; private set; } = null!;

    internal Sama5DbguConfigurationMenu() : base("DBGU Configuration")
    {
        Sama5DbguConsole = this.Config<bool>("SAMA5_DBGU_CONSOLE")
            .Prompt("DBGU serial console")
            .Help("Select to use the DBGU as the serial console.");

        Sama5DbguRxbufsize = this.Config<int>("SAMA5_DBGU_RXBUFSIZE")
            .Prompt("Receive buffer size")
            .Default(256)
            .Help("Characters are buffered as they are received. This specifies\nthe size of the receive buffer.");

        Sama5DbguTxbufsize = this.Config<int>("SAMA5_DBGU_TXBUFSIZE")
            .Prompt("Transmit buffer size")
            .Default(256)
            .Help("Characters are buffered before being sent.  This specifies\nthe size of the transmit buffer.");

        if (Symbols.Sama5BootSdram.Value && Sama5DbguConsole.Value)
        {
            Sama5DbguNoconfig = this.Config<bool>("SAMA5_DBGU_NOCONFIG")
                .Prompt("Suppress DBGU configuration")
                .Default(false)
                .Help("The DBGU is often used by bootloaders to provide the bootloader\ninterface.  If the DBGU is also used as the NuttX console, then it\nwould be best to avoid reconfiguring the DBGU so that the user\nexperience is seamless going from the bootloader to the NuttX\nconsole.");
        }

        if (!Sama5DbguNoconfig.Value)
        {
            Sama5DbguBaud = this.Config<int>("SAMA5_DBGU_BAUD")
                .Prompt("BAUD rate")
                .Default(115200)
                .Help("The configured BAUD of the UART.");

            Sama5DbguParity = this.Config<int>("SAMA5_DBGU_PARITY")
                .Prompt("Parity setting")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("2"))
                .Help("0=no parity, 1=odd parity, 2=even parity");
        }
    }
}

internal sealed class Sama5ClassDPeripheralConfigurationMenu : Menu
{
    public enum ClassDPwmModulationType { Trailing, Uniform }
    public enum NonOverlappingValueNovrval { Value5ns, Value10ns, Value15ns, Value20ns }
    public enum DefaultDataSamplingFrequencyFrame { Value8k, Value16k, Value32k, Value48k, Value96k, Value22k05, Value44k1, Value88k2 }
    public enum EqualisationSelectionEqcfg { Flat, Bb12, Bb6, Bc12, Bc6, Mb3, Mb8, Mc3, Mc8, Tb12, Tb6, Tc12, Tc6 }
    public enum MonoModeSelectionMonomode { Mix, Sat, Left, Right }
    public Sama5ClassDDmaOptionsMenu ClassDDmaOptions { get; private set; } = null!;
    public Config<int> Sama5d2ClassdInflight { get; private set; } = null!;
    public Config<bool> Sama5d2ClassdPadClk { get; private set; } = null!;
    public Config<bool> Sama5d2ClassdLen { get; private set; } = null!;
    public Config<bool> Sama5d2ClassdRen { get; private set; } = null!;
    public Choice<ClassDPwmModulationType> SelectedClassDPwmModulationType { get; private set; } = null!;
    public Config<bool> Sama5d2ClassdNonOverlapMode { get; private set; } = null!;
    public Choice<NonOverlappingValueNovrval> SelectedNonOverlappingValueNovrval { get; private set; } = null!;
    public Config<bool> Sama5d2ClassdDeemp { get; private set; } = null!;
    public Config<bool> Sama5d2ClassdSwap { get; private set; } = null!;
    public Choice<DefaultDataSamplingFrequencyFrame> SelectedDefaultDataSamplingFrequencyFrame { get; private set; } = null!;
    public Choice<EqualisationSelectionEqcfg> SelectedEqualisationSelectionEqcfg { get; private set; } = null!;
    public Config<bool> Sama5d2ClassdMono { get; private set; } = null!;
    public Choice<MonoModeSelectionMonomode> SelectedMonoModeSelectionMonomode { get; private set; } = null!;
    public Config<bool> Sama5d2ClassdRegdebug { get; private set; } = null!;

    internal Sama5ClassDPeripheralConfigurationMenu() : base("Class D Peripheral Configuration")
    {
        ClassDDmaOptions = this.Add(new Sama5ClassDDmaOptionsMenu());

        Sama5d2ClassdInflight = this.Config<int>("SAMA5D2_CLASSD_INFLIGHT")
            .Prompt("SAMA5 Class D maximum in-flight audio buffers")
            .Default(2);

        Sama5d2ClassdPadClk = this.Config<bool>("SAMA5D2_CLASSD_PAD_CLK")
            .Prompt("Enable Audio Clock Output pin")
            .Default(false);

        Sama5d2ClassdLen = this.Config<bool>("SAMA5D2_CLASSD_LEN")
            .Prompt("Left Channel Enable (LEN)")
            .Default(true);

        Sama5d2ClassdRen = this.Config<bool>("SAMA5D2_CLASSD_REN")
            .Prompt("Right Channel Enable (REN)")
            .Default(true);

        SelectedClassDPwmModulationType = this.Choice<ClassDPwmModulationType>(choice =>
        {
            choice.Prompt("Class D PWM Modulation Type");
            choice.Default(ClassDPwmModulationType.Trailing);
            choice.Help("TRAILING EDGE: The signal is single-ended.\n        If bit NON_OVERLAP is cleared, the signal is sent to\n        CLASSD_L0 and CLASSD_R0.\n\n        If bit NON_OVERLAP is set, the signal is sent to\n        CLASSD_L0/L1 and CLASSD_R0/R1.\nUNIFORM: The signal is differential.\n        If bit NON_OVERLAP is cleared, the signal is sent to\n        CLASSD_L0/L2 and CLASSD_R0/R2.\n\n        If bit NON_OVERLAP is set, the signal is sent to\n        CLASSD_L0/L1/L2/L3 and CLASSD_R0/R1/R2/R3.");

            choice.Option(ClassDPwmModulationType.Trailing, "SAMA5D2_CLASSD_PWM_TRAILING", "Trailing");

            choice.Option(ClassDPwmModulationType.Uniform, "SAMA5D2_CLASSD_PWM_UNIFORM", "Uniform");
        });

        Sama5d2ClassdNonOverlapMode = this.Config<bool>("SAMA5D2_CLASSD_NON_OVERLAP_MODE")
            .Prompt("Non-overlapping Circuit Enable (NON_OVERLAP)")
            .Default(false);

        if (Sama5d2ClassdNonOverlapMode.Value)
        {
            SelectedNonOverlappingValueNovrval = this.Choice<NonOverlappingValueNovrval>(choice =>
            {
                choice.Prompt("Non-overlapping Value (NOVRVAL)");
                choice.Default(NonOverlappingValueNovrval.Value5ns);
                choice.Help("Non-overlapping time");

                choice.Option(NonOverlappingValueNovrval.Value5ns, "SAMA5D2_CLASSD_NON_OVERLAP_5NS", "5ns");

                choice.Option(NonOverlappingValueNovrval.Value10ns, "SAMA5D2_CLASSD_NON_OVERLAP_10NS", "10ns");

                choice.Option(NonOverlappingValueNovrval.Value15ns, "SAMA5D2_CLASSD_NON_OVERLAP_15NS", "15ns");

                choice.Option(NonOverlappingValueNovrval.Value20ns, "SAMA5D2_CLASSD_NON_OVERLAP_20NS", "20ns");
            });
        }

        Sama5d2ClassdDeemp = this.Config<bool>("SAMA5D2_CLASSD_DEEMP")
            .Prompt("Enable De-emphasis Filter (DEEMP)")
            .Default(false);

        Sama5d2ClassdSwap = this.Config<bool>("SAMA5D2_CLASSD_SWAP")
            .Prompt("Swap Left and Right Channels (SWAP)")
            .Default(false);

        SelectedDefaultDataSamplingFrequencyFrame = this.Choice<DefaultDataSamplingFrequencyFrame>(choice =>
        {
            choice.Prompt("Default Data Sampling Frequency (FRAME)");
            choice.Default(DefaultDataSamplingFrequencyFrame.Value8k);
            choice.Help("Incoming Data Sampling Frequency default");

            choice.Option(DefaultDataSamplingFrequencyFrame.Value8k, "SAMA5D2_CLASSD_FRAME_8K", "8kHz");

            choice.Option(DefaultDataSamplingFrequencyFrame.Value16k, "SAMA5D2_CLASSD_FRAME_16K", "16kHz");

            choice.Option(DefaultDataSamplingFrequencyFrame.Value32k, "SAMA5D2_CLASSD_FRAME_32K", "32kHz");

            choice.Option(DefaultDataSamplingFrequencyFrame.Value48k, "SAMA5D2_CLASSD_FRAME_48K", "48kHz");

            choice.Option(DefaultDataSamplingFrequencyFrame.Value96k, "SAMA5D2_CLASSD_FRAME_96K", "96kHz");

            choice.Option(DefaultDataSamplingFrequencyFrame.Value22k05, "SAMA5D2_CLASSD_FRAME_22K05", "22.05kHz");

            choice.Option(DefaultDataSamplingFrequencyFrame.Value44k1, "SAMA5D2_CLASSD_FRAME_44K1", "44.1kHz");

            choice.Option(DefaultDataSamplingFrequencyFrame.Value88k2, "SAMA5D2_CLASSD_FRAME_88K2", "88.2kHz");
        });

        SelectedEqualisationSelectionEqcfg = this.Choice<EqualisationSelectionEqcfg>(choice =>
        {
            choice.Prompt("Equalisation Selection (EQCFG)");
            choice.Default(EqualisationSelectionEqcfg.Flat);
            choice.Help("Equalisation selection");

            choice.Option(EqualisationSelectionEqcfg.Flat, "SAMA5D2_CLASSD_EQ_FLAT", "Flat response");

            choice.Option(EqualisationSelectionEqcfg.Bb12, "SAMA5D2_CLASSD_EQ_BB12", "Bass Boost +12dB");

            choice.Option(EqualisationSelectionEqcfg.Bb6, "SAMA5D2_CLASSD_EQ_BB6", "Bass Boost +6dB");

            choice.Option(EqualisationSelectionEqcfg.Bc12, "SAMA5D2_CLASSD_EQ_BC12", "Bass Cut -12dB");

            choice.Option(EqualisationSelectionEqcfg.Bc6, "SAMA5D2_CLASSD_EQ_BC6", "Bass Cut -6dB");

            choice.Option(EqualisationSelectionEqcfg.Mb3, "SAMA5D2_CLASSD_EQ_MB3", "Medium Boost +3dB");

            choice.Option(EqualisationSelectionEqcfg.Mb8, "SAMA5D2_CLASSD_EQ_MB8", "Medium Boost +8dB");

            choice.Option(EqualisationSelectionEqcfg.Mc3, "SAMA5D2_CLASSD_EQ_MC3", "Medium Cut -3dB");

            choice.Option(EqualisationSelectionEqcfg.Mc8, "SAMA5D2_CLASSD_EQ_MC8", "Medium Cut -8dB");

            choice.Option(EqualisationSelectionEqcfg.Tb12, "SAMA5D2_CLASSD_EQ_TB12", "Treble Boost +12dB");

            choice.Option(EqualisationSelectionEqcfg.Tb6, "SAMA5D2_CLASSD_EQ_TB6", "Treble Boost +6dB");

            choice.Option(EqualisationSelectionEqcfg.Tc12, "SAMA5D2_CLASSD_EQ_TC12", "Treble Cut -12dB");

            choice.Option(EqualisationSelectionEqcfg.Tc6, "SAMA5D2_CLASSD_EQ_TC6", "Treble Cut -6dB");
        });

        Sama5d2ClassdMono = this.Config<bool>("SAMA5D2_CLASSD_MONO")
            .Prompt("Enable Mono Mode (MONO)")
            .Default(static () => RuleValue.From("0"))
            .Help("Disabled. The signal is sent stereo to the left and right channels.\nEnabled.  The same signal is sent on both left and right channels.\n                  The sent signal is defined by the MONOMODE field value.");

        if (Sama5d2ClassdMono.Value)
        {
            SelectedMonoModeSelectionMonomode = this.Choice<MonoModeSelectionMonomode>(choice =>
            {
                choice.Prompt("Mono Mode Selection (MONOMODE)");
                choice.Default(MonoModeSelectionMonomode.Mix);
                choice.Help("Selects which signals are used in mono mode");

                choice.Option(MonoModeSelectionMonomode.Mix, "SAMA5D2_CLASSD_MONOMODE_MIX", "(L+R)/2 -> channels");

                choice.Option(MonoModeSelectionMonomode.Sat, "SAMA5D2_CLASSD_MONOMODE_SAT", "(L+R)   -> both channels, saturated on overrange");

                choice.Option(MonoModeSelectionMonomode.Left, "SAMA5D2_CLASSD_MONOMODE_LEFT", "L       -> both channels");

                choice.Option(MonoModeSelectionMonomode.Right, "SAMA5D2_CLASSD_MONOMODE_RIGHT", "R       -> both channels");
            });
        }

        Sama5d2ClassdRegdebug = this.Config<bool>("SAMA5D2_CLASSD_REGDEBUG")
            .Prompt("Enable Register Debug")
            .Default(static () => RuleValue.From("0"));
    }
}

internal sealed class Sama5LcdcConfigurationMenu : Menu
{
    public enum BaseLayerRotation { Rot0, Rot90, Rot180, Rot270 }
    public enum BaseLayerColorFormat { Rgb444, Argb4444, Rgba4444, Rgb565, Trgb1555, Rgb666, Rgb666p, Trgb1666, Trgbp, Rgb888, Rgb888p, Trgb1888, Argb8888, Rgba8888 }
    public enum Overlay1Rotation { Rot0, Rot90, Rot180, Rot270 }
    public enum Overlay1ColorFormat { Rgb444, Argb4444, Rgba4444, Rgb565, Trgb1555, Rgb666, Rgb666p, Trgb1666, Trgbp, Rgb888, Rgb888p, Trgb1888, Argb8888, Rgba8888 }
    public enum Overlay2Rotation { Rot0, Rot90, Rot180, Rot270 }
    public enum Overlay2LayerColorFormat { Rgb444, Argb4444, Rgba4444, Rgb565, Trgb1555, Rgb666, Rgb666p, Trgb1666, Trgbp, Rgb888, Rgb888p, Trgb1888, Argb8888, Rgba8888 }
    public enum HeoLayerRotation { Rot0, Rot90, Rot180, Rot270 }
    public enum HeoLayerColorFormat { Rgb444, Argb4444, Rgba4444, Rgb565, Trgb1555, Rgb666, Rgb666p, Trgb1666, Trgbp, Rgb888, Rgb888p, Trgb1888, Argb8888, Rgba8888 }
    public enum HardwareCursorRotation { Rot0, Rot90, Rot180, Rot270 }
    public enum HardwareCursorLayerColorFormat { Rgb444, Argb4444, Rgba4444, Rgb565, Trgb1555, Rgb666, Rgb666p, Trgb1666, Trgbp, Rgb888, Rgb888p, Trgb1888, Argb8888, Rgba8888 }
    public Config<bool> Sama5LcdcBacklight { get; private set; } = null!;
    public Config<Hex> Sama5LcdcDefbacklight { get; private set; } = null!;
    public Config<Hex> Sama5LcdcBackcolor { get; private set; } = null!;
    public Config<bool> Sama5LcdcCmap { get; private set; } = null!;
    public Config<bool> Sama5LcdcTransparency { get; private set; } = null!;
    public Config<Hex> Sama5LcdcFbVbase { get; private set; } = null!;
    public Config<Hex> Sama5LcdcFbPbase { get; private set; } = null!;
    public Config<int> Sama5LcdcFbSize { get; private set; } = null!;
    public Choice<BaseLayerRotation> SelectedBaseLayerRotation { get; private set; } = null!;
    public Choice<BaseLayerColorFormat> SelectedBaseLayerColorFormat { get; private set; } = null!;
    public Config<bool> Sama5LcdcOvr1 { get; private set; } = null!;
    public Config<int> Sama5LcdcOvr1Maxheight { get; private set; } = null!;
    public Config<int> Sama5LcdcOvr1Maxwidth { get; private set; } = null!;
    public Config<bool> Sama5LcdcOvr1Bottomup { get; private set; } = null!;
    public Config<bool> Sama5LcdcOvr1Rightleft { get; private set; } = null!;
    public Choice<Overlay1Rotation> SelectedOverlay1Rotation { get; private set; } = null!;
    public Choice<Overlay1ColorFormat> SelectedOverlay1ColorFormat { get; private set; } = null!;
    public Config<bool> Sama5LcdcOvr2 { get; private set; } = null!;
    public Config<int> Sama5LcdcOvr2Maxheight { get; private set; } = null!;
    public Config<int> Sama5LcdcOvr2Maxwidth { get; private set; } = null!;
    public Config<bool> Sama5LcdcOvr2Bottomup { get; private set; } = null!;
    public Config<bool> Sama5LcdcOvr2Rightleft { get; private set; } = null!;
    public Choice<Overlay2Rotation> SelectedOverlay2Rotation { get; private set; } = null!;
    public Choice<Overlay2LayerColorFormat> SelectedOverlay2LayerColorFormat { get; private set; } = null!;
    public Config<bool> Sama5LcdcHeo { get; private set; } = null!;
    public Config<int> Sama5LcdcHeoMaxheight { get; private set; } = null!;
    public Config<int> Sama5LcdcHeoMaxwidth { get; private set; } = null!;
    public Config<bool> Sama5LcdcHeoBottomup { get; private set; } = null!;
    public Config<bool> Sama5LcdcHeoRightleft { get; private set; } = null!;
    public Choice<HeoLayerRotation> SelectedHeoLayerRotation { get; private set; } = null!;
    public Choice<HeoLayerColorFormat> SelectedHeoLayerColorFormat { get; private set; } = null!;
    public Config<bool> Sama5LcdcHcr { get; private set; } = null!;
    public Config<int> Sama5LcdcHcrMaxheight { get; private set; } = null!;
    public Config<int> Sama5LcdcHcrMaxwidth { get; private set; } = null!;
    public Choice<HardwareCursorRotation> SelectedHardwareCursorRotation { get; private set; } = null!;
    public Choice<HardwareCursorLayerColorFormat> SelectedHardwareCursorLayerColorFormat { get; private set; } = null!;
    public Config<bool> Sama5LcdcRegdebug { get; private set; } = null!;

    internal Sama5LcdcConfigurationMenu() : base("LCDC Configuration")
    {
        Sama5LcdcBacklight = this.Config<bool>("SAMA5_LCDC_BACKLIGHT")
            .Prompt("Backlight support")
            .Default(true);

        Sama5LcdcDefbacklight = this.Config<Hex>("SAMA5_LCDC_DEFBACKLIGHT")
            .Prompt("Default backlight level")
            .Default(static () => RuleValue.From("0xf0"));

        Sama5LcdcBackcolor = this.Config<Hex>("SAMA5_LCDC_BACKCOLOR")
            .Prompt("Background color")
            .Default(static () => RuleValue.From("0x0"));

        Sama5LcdcCmap = this.Config<bool>("SAMA5_LCDC_CMAP")
            .Prompt("Color map support")
            .Default(false)
            .Help("Enables color map support");
        if (Symbols.Sama5LcdcCmap.Value)
        {
            Symbols.FbCmap.Value = true;
        }

        if (Sama5LcdcCmap.Value)
        {
            Sama5LcdcTransparency = this.Config<bool>("SAMA5_LCDC_TRANSPARENCY")
                .Prompt("Transparency color map support")
                .Default(false)
                .Help("Enables transparency color map support");
            if (Symbols.Sama5LcdcTransparency.Value)
            {
                Symbols.FbTransparency.Value = true;
            }
        }

        Sama5LcdcFbVbase = this.Config<Hex>("SAMA5_LCDC_FB_VBASE")
            .Prompt("Framebuffer memory start address (virtual)")
            .Help("If you are using the LCDC, then you must provide the virtual\naddress of the start of the framebuffer.  This address must be\naligned to a 1MB bounder (i.e., the last five \"digits\" of the\nhexadecimal address must be zero).");

        Sama5LcdcFbPbase = this.Config<Hex>("SAMA5_LCDC_FB_PBASE")
            .Prompt("Framebuffer memory start address (virtual)")
            .Help("If you are using the LCDC, then you must provide the physical\naddress of the start of the framebuffer.  This address must be\naligned to a 1MB bounder (i.e., the last five \"digits\" of the\nhexadecimal address must be zero).");

        Sama5LcdcFbSize = this.Config<int>("SAMA5_LCDC_FB_SIZE")
            .Prompt("Framebuffer memory size (bytes)")
            .Default(0);

        this.Comment("Base layer configuration");

        SelectedBaseLayerRotation = this.Choice<BaseLayerRotation>(choice =>
        {
            choice.Prompt("Base layer rotation");
            choice.Default(BaseLayerRotation.Rot0);

            choice.Option(BaseLayerRotation.Rot0, "SAMA5_LCDC_BASE_ROT0", "No rotation");

            choice.Option(BaseLayerRotation.Rot90, "SAMA5_LCDC_BASE_ROT90", "90 degrees");

            choice.Option(BaseLayerRotation.Rot180, "SAMA5_LCDC_BASE_ROT180", "180 degrees");

            choice.Option(BaseLayerRotation.Rot270, "SAMA5_LCDC_BASE_ROT270", "270 degrees");
        });

        SelectedBaseLayerColorFormat = this.Choice<BaseLayerColorFormat>(choice =>
        {
            choice.Prompt("Base layer color format");
            choice.Default(BaseLayerColorFormat.Rgb565);

            choice.Option(BaseLayerColorFormat.Rgb444, "SAMA5_LCDC_BASE_RGB444", "12 bpp RGB 444");

            choice.Option(BaseLayerColorFormat.Argb4444, "SAMA5_LCDC_BASE_ARGB4444", "16 bpp ARGB 4444");

            choice.Option(BaseLayerColorFormat.Rgba4444, "SAMA5_LCDC_BASE_RGBA4444", "16 bpp RGBA 4444");

            choice.Option(BaseLayerColorFormat.Rgb565, "SAMA5_LCDC_BASE_RGB565", "16 bpp RGB 565");

            choice.Option(BaseLayerColorFormat.Trgb1555, "SAMA5_LCDC_BASE_TRGB1555", "16 bpp TRGB 1555");

            choice.Option(BaseLayerColorFormat.Rgb666, "SAMA5_LCDC_BASE_RGB666", "18 bpp RGB 666");

            choice.Option(BaseLayerColorFormat.Rgb666p, "SAMA5_LCDC_BASE_RGB666P", "18 bpp RGB 666 packed");

            choice.Option(BaseLayerColorFormat.Trgb1666, "SAMA5_LCDC_BASE_TRGB1666", "19 bpp TRGB 1666");

            choice.Option(BaseLayerColorFormat.Trgbp, "SAMA5_LCDC_BASE_TRGBP", "19 bpp TRGB 1666 packed");

            choice.Option(BaseLayerColorFormat.Rgb888, "SAMA5_LCDC_BASE_RGB888", "24 bpp RGB 888");

            choice.Option(BaseLayerColorFormat.Rgb888p, "SAMA5_LCDC_BASE_RGB888P", "24 bpp RGB 888 packed");

            choice.Option(BaseLayerColorFormat.Trgb1888, "SAMA5_LCDC_BASE_TRGB1888", "25 bpp TRGB 1888");

            choice.Option(BaseLayerColorFormat.Argb8888, "SAMA5_LCDC_BASE_ARGB8888", "32 bpp ARGB 8888");

            choice.Option(BaseLayerColorFormat.Rgba8888, "SAMA5_LCDC_BASE_RGBA8888", "32 bpp RGBA 8888");
        });

        if (Symbols.Experimental.Value)
        {
            Sama5LcdcOvr1 = this.Config<bool>("SAMA5_LCDC_OVR1", isMenu: true)
                .Prompt("Enable overlay 1 window")
                .Default(false);
        }

        if (Sama5LcdcOvr1.Value)
        {
            Sama5LcdcOvr1Maxheight = this.Config<int>("SAMA5_LCDC_OVR1_MAXHEIGHT")
                .Prompt("Overlay 1 height (rows)")
                .Default(480);

            Sama5LcdcOvr1Maxwidth = this.Config<int>("SAMA5_LCDC_OVR1_MAXWIDTH")
                .Prompt("Overlay 1 width (pixels)")
                .Default(800);

            Sama5LcdcOvr1Bottomup = this.Config<bool>("SAMA5_LCDC_OVR1_BOTTOMUP")
                .Prompt("Raster bottom-up")
                .Default(false);

            Sama5LcdcOvr1Rightleft = this.Config<bool>("SAMA5_LCDC_OVR1_RIGHTLEFT")
                .Prompt("Raster right-to-left")
                .Default(false);

            SelectedOverlay1Rotation = this.Choice<Overlay1Rotation>(choice =>
            {
                choice.Prompt("Overlay 1 rotation");
                choice.Default(Overlay1Rotation.Rot0);

                choice.Option(Overlay1Rotation.Rot0, "SAMA5_LCDC_OVR1_ROT0", "No rotation");

                choice.Option(Overlay1Rotation.Rot90, "SAMA5_LCDC_OVR1_ROT90", "90 degrees");

                choice.Option(Overlay1Rotation.Rot180, "SAMA5_LCDC_OVR1_ROT180", "180 degrees");

                choice.Option(Overlay1Rotation.Rot270, "SAMA5_LCDC_OVR1_ROT270", "270 degrees");
            });

            SelectedOverlay1ColorFormat = this.Choice<Overlay1ColorFormat>(choice =>
            {
                choice.Prompt("Overlay 1 color format");
                choice.Default(Overlay1ColorFormat.Rgb565);

                choice.Option(Overlay1ColorFormat.Rgb444, "SAMA5_LCDC_OVR1_RGB444", "12 bpp RGB 444");

                choice.Option(Overlay1ColorFormat.Argb4444, "SAMA5_LCDC_OVR1_ARGB4444", "16 bpp ARGB 4444");

                choice.Option(Overlay1ColorFormat.Rgba4444, "SAMA5_LCDC_OVR1_RGBA4444", "16 bpp RGBA 4444");

                choice.Option(Overlay1ColorFormat.Rgb565, "SAMA5_LCDC_OVR1_RGB565", "16 bpp RGB 565");

                choice.Option(Overlay1ColorFormat.Trgb1555, "SAMA5_LCDC_OVR1_TRGB1555", "16 bpp TRGB 1555");

                choice.Option(Overlay1ColorFormat.Rgb666, "SAMA5_LCDC_OVR1_RGB666", "18 bpp RGB 666");

                choice.Option(Overlay1ColorFormat.Rgb666p, "SAMA5_LCDC_OVR1_RGB666P", "18 bpp RGB 666 packed");

                choice.Option(Overlay1ColorFormat.Trgb1666, "SAMA5_LCDC_OVR1_TRGB1666", "19 bpp TRGB 1666");

                choice.Option(Overlay1ColorFormat.Trgbp, "SAMA5_LCDC_OVR1_TRGBP", "19 bpp TRGB 1666 packed");

                choice.Option(Overlay1ColorFormat.Rgb888, "SAMA5_LCDC_OVR1_RGB888", "24 bpp RGB 888");

                choice.Option(Overlay1ColorFormat.Rgb888p, "SAMA5_LCDC_OVR1_RGB888P", "24 bpp RGB 888 packed");

                choice.Option(Overlay1ColorFormat.Trgb1888, "SAMA5_LCDC_OVR1_TRGB1888", "25 bpp TRGB 1888");

                choice.Option(Overlay1ColorFormat.Argb8888, "SAMA5_LCDC_OVR1_ARGB8888", "32 bpp ARGB 8888");

                choice.Option(Overlay1ColorFormat.Rgba8888, "SAMA5_LCDC_OVR1_RGBA8888", "32 bpp RGBA 8888");
            });
        }

        if (Symbols.Experimental.Value)
        {
            Sama5LcdcOvr2 = this.Config<bool>("SAMA5_LCDC_OVR2", isMenu: true)
                .Prompt("Enable overlay 2 window")
                .Default(false);
        }

        if (Sama5LcdcOvr2.Value)
        {
            Sama5LcdcOvr2Maxheight = this.Config<int>("SAMA5_LCDC_OVR2_MAXHEIGHT")
                .Prompt("Overlay 2 height (rows)")
                .Default(480);

            Sama5LcdcOvr2Maxwidth = this.Config<int>("SAMA5_LCDC_OVR2_MAXWIDTH")
                .Prompt("Overlay 2 width (pixels)")
                .Default(800);

            Sama5LcdcOvr2Bottomup = this.Config<bool>("SAMA5_LCDC_OVR2_BOTTOMUP")
                .Prompt("Raster bottom-up")
                .Default(false);

            Sama5LcdcOvr2Rightleft = this.Config<bool>("SAMA5_LCDC_OVR2_RIGHTLEFT")
                .Prompt("Raster right-to-left")
                .Default(false);

            SelectedOverlay2Rotation = this.Choice<Overlay2Rotation>(choice =>
            {
                choice.Prompt("Overlay 2 rotation");
                choice.Default(Overlay2Rotation.Rot0);

                choice.Option(Overlay2Rotation.Rot0, "SAMA5_LCDC_OVR2_ROT0", "No rotation");

                choice.Option(Overlay2Rotation.Rot90, "SAMA5_LCDC_OVR2_ROT90", "90 degrees");

                choice.Option(Overlay2Rotation.Rot180, "SAMA5_LCDC_OVR2_ROT180", "180 degrees");

                choice.Option(Overlay2Rotation.Rot270, "SAMA5_LCDC_OVR2_ROT270", "270 degrees");
            });

            SelectedOverlay2LayerColorFormat = this.Choice<Overlay2LayerColorFormat>(choice =>
            {
                choice.Prompt("Overlay 2 layer color format");
                choice.Default(Overlay2LayerColorFormat.Rgb565);

                choice.Option(Overlay2LayerColorFormat.Rgb444, "SAMA5_LCDC_OVR2_RGB444", "12 bpp RGB 444");

                choice.Option(Overlay2LayerColorFormat.Argb4444, "SAMA5_LCDC_OVR2_ARGB4444", "16 bpp ARGB 4444");

                choice.Option(Overlay2LayerColorFormat.Rgba4444, "SAMA5_LCDC_OVR2_RGBA4444", "16 bpp RGBA 4444");

                choice.Option(Overlay2LayerColorFormat.Rgb565, "SAMA5_LCDC_OVR2_RGB565", "16 bpp RGB 565");

                choice.Option(Overlay2LayerColorFormat.Trgb1555, "SAMA5_LCDC_OVR2_TRGB1555", "16 bpp TRGB 1555");

                choice.Option(Overlay2LayerColorFormat.Rgb666, "SAMA5_LCDC_OVR2_RGB666", "18 bpp RGB 666");

                choice.Option(Overlay2LayerColorFormat.Rgb666p, "SAMA5_LCDC_OVR2_RGB666P", "18 bpp RGB 666 packed");

                choice.Option(Overlay2LayerColorFormat.Trgb1666, "SAMA5_LCDC_OVR2_TRGB1666", "19 bpp TRGB 1666");

                choice.Option(Overlay2LayerColorFormat.Trgbp, "SAMA5_LCDC_OVR2_TRGBP", "19 bpp TRGB 1666 packed");

                choice.Option(Overlay2LayerColorFormat.Rgb888, "SAMA5_LCDC_OVR2_RGB888", "24 bpp RGB 888");

                choice.Option(Overlay2LayerColorFormat.Rgb888p, "SAMA5_LCDC_OVR2_RGB888P", "24 bpp RGB 888 packed");

                choice.Option(Overlay2LayerColorFormat.Trgb1888, "SAMA5_LCDC_OVR2_TRGB1888", "25 bpp TRGB 1888");

                choice.Option(Overlay2LayerColorFormat.Argb8888, "SAMA5_LCDC_OVR2_ARGB8888", "32 bpp ARGB 8888");

                choice.Option(Overlay2LayerColorFormat.Rgba8888, "SAMA5_LCDC_OVR2_RGBA8888", "32 bpp RGBA 8888");
            });
        }

        if (Symbols.Experimental.Value)
        {
            Sama5LcdcHeo = this.Config<bool>("SAMA5_LCDC_HEO")
                .Prompt("High end overlay (HEO) window")
                .Default(false);
        }

        if (Sama5LcdcHeo.Value)
        {
            Sama5LcdcHeoMaxheight = this.Config<int>("SAMA5_LCDC_HEO_MAXHEIGHT")
                .Prompt("HEO layer height (rows)")
                .Default(480);

            Sama5LcdcHeoMaxwidth = this.Config<int>("SAMA5_LCDC_HEO_MAXWIDTH")
                .Prompt("HEO layer width (pixels)")
                .Default(800);

            Sama5LcdcHeoBottomup = this.Config<bool>("SAMA5_LCDC_HEO_BOTTOMUP")
                .Prompt("Raster bottom-up")
                .Default(false);

            Sama5LcdcHeoRightleft = this.Config<bool>("SAMA5_LCDC_HEO_RIGHTLEFT")
                .Prompt("Raster right-to-left")
                .Default(false);

            SelectedHeoLayerRotation = this.Choice<HeoLayerRotation>(choice =>
            {
                choice.Prompt("HEO layer rotation");
                choice.Default(HeoLayerRotation.Rot0);

                choice.Option(HeoLayerRotation.Rot0, "SAMA5_LCDC_HEO_ROT0", "No rotation");

                choice.Option(HeoLayerRotation.Rot90, "SAMA5_LCDC_HEO_ROT90", "90 degrees");

                choice.Option(HeoLayerRotation.Rot180, "SAMA5_LCDC_HEO_ROT180", "180 degrees");

                choice.Option(HeoLayerRotation.Rot270, "SAMA5_LCDC_HEO_ROT270", "270 degrees");
            });

            SelectedHeoLayerColorFormat = this.Choice<HeoLayerColorFormat>(choice =>
            {
                choice.Prompt("HEO layer color format");
                choice.Default(HeoLayerColorFormat.Rgb565);

                choice.Option(HeoLayerColorFormat.Rgb444, "SAMA5_LCDC_HEO_RGB444", "12 bpp RGB 444");

                choice.Option(HeoLayerColorFormat.Argb4444, "SAMA5_LCDC_HEO_ARGB4444", "16 bpp ARGB 4444");

                choice.Option(HeoLayerColorFormat.Rgba4444, "SAMA5_LCDC_HEO_RGBA4444", "16 bpp RGBA 4444");

                choice.Option(HeoLayerColorFormat.Rgb565, "SAMA5_LCDC_HEO_RGB565", "16 bpp RGB 565");

                choice.Option(HeoLayerColorFormat.Trgb1555, "SAMA5_LCDC_HEO_TRGB1555", "16 bpp TRGB 1555");

                choice.Option(HeoLayerColorFormat.Rgb666, "SAMA5_LCDC_HEO_RGB666", "18 bpp RGB 666");

                choice.Option(HeoLayerColorFormat.Rgb666p, "SAMA5_LCDC_HEO_RGB666P", "18 bpp RGB 666 packed");

                choice.Option(HeoLayerColorFormat.Trgb1666, "SAMA5_LCDC_HEO_TRGB1666", "19 bpp TRGB 1666");

                choice.Option(HeoLayerColorFormat.Trgbp, "SAMA5_LCDC_HEO_TRGBP", "19 bpp TRGB 1666 packed");

                choice.Option(HeoLayerColorFormat.Rgb888, "SAMA5_LCDC_HEO_RGB888", "24 bpp RGB 888");

                choice.Option(HeoLayerColorFormat.Rgb888p, "SAMA5_LCDC_HEO_RGB888P", "24 bpp RGB 888 packed");

                choice.Option(HeoLayerColorFormat.Trgb1888, "SAMA5_LCDC_HEO_TRGB1888", "25 bpp TRGB 1888");

                choice.Option(HeoLayerColorFormat.Argb8888, "SAMA5_LCDC_HEO_ARGB8888", "32 bpp ARGB 8888");

                choice.Option(HeoLayerColorFormat.Rgba8888, "SAMA5_LCDC_HEO_RGBA8888", "32 bpp RGBA 8888");
            });
        }

        if (Symbols.Experimental.Value && Symbols.FbHwcursor.Value)
        {
            Sama5LcdcHcr = this.Config<bool>("SAMA5_LCDC_HCR")
                .Prompt("Enable hardware cursor (HCR)")
                .Default(false);
        }

        if (Sama5LcdcHcr.Value)
        {
            Sama5LcdcHcrMaxheight = this.Config<int>("SAMA5_LCDC_HCR_MAXHEIGHT")
                .Prompt("Hardware cursor height (rows)")
                .Default(32);

            Sama5LcdcHcrMaxwidth = this.Config<int>("SAMA5_LCDC_HCR_MAXWIDTH")
                .Prompt("Hardware cursor width (pixels)")
                .Default(32);

            SelectedHardwareCursorRotation = this.Choice<HardwareCursorRotation>(choice =>
            {
                choice.Prompt("Hardware cursor rotation");
                choice.Default(HardwareCursorRotation.Rot0);

                choice.Option(HardwareCursorRotation.Rot0, "SAMA5_LCDC_HCR_ROT0", "No rotation");

                choice.Option(HardwareCursorRotation.Rot90, "SAMA5_LCDC_HCR_ROT90", "90 degrees");

                choice.Option(HardwareCursorRotation.Rot180, "SAMA5_LCDC_HCR_ROT180", "180 degrees");

                choice.Option(HardwareCursorRotation.Rot270, "SAMA5_LCDC_HCR_ROT270", "270 degrees");
            });

            SelectedHardwareCursorLayerColorFormat = this.Choice<HardwareCursorLayerColorFormat>(choice =>
            {
                choice.Prompt("Hardware cursor layer color format");
                choice.Default(HardwareCursorLayerColorFormat.Rgb565);

                choice.Option(HardwareCursorLayerColorFormat.Rgb444, "SAMA5_LCDC_HCR_RGB444", "12 bpp RGB 444");

                choice.Option(HardwareCursorLayerColorFormat.Argb4444, "SAMA5_LCDC_HCR_ARGB4444", "16 bpp ARGB 4444");

                choice.Option(HardwareCursorLayerColorFormat.Rgba4444, "SAMA5_LCDC_HCR_RGBA4444", "16 bpp RGBA 4444");

                choice.Option(HardwareCursorLayerColorFormat.Rgb565, "SAMA5_LCDC_HCR_RGB565", "16 bpp RGB 565");

                choice.Option(HardwareCursorLayerColorFormat.Trgb1555, "SAMA5_LCDC_HCR_TRGB1555", "16 bpp TRGB 1555");

                choice.Option(HardwareCursorLayerColorFormat.Rgb666, "SAMA5_LCDC_HCR_RGB666", "18 bpp RGB 666");

                choice.Option(HardwareCursorLayerColorFormat.Rgb666p, "SAMA5_LCDC_HCR_RGB666P", "18 bpp RGB 666 packed");

                choice.Option(HardwareCursorLayerColorFormat.Trgb1666, "SAMA5_LCDC_HCR_TRGB1666", "19 bpp TRGB 1666");

                choice.Option(HardwareCursorLayerColorFormat.Trgbp, "SAMA5_LCDC_HCR_TRGBP", "19 bpp TRGB 1666 packed");

                choice.Option(HardwareCursorLayerColorFormat.Rgb888, "SAMA5_LCDC_HCR_RGB888", "24 bpp RGB 888");

                choice.Option(HardwareCursorLayerColorFormat.Rgb888p, "SAMA5_LCDC_HCR_RGB888P", "24 bpp RGB 888 packed");

                choice.Option(HardwareCursorLayerColorFormat.Trgb1888, "SAMA5_LCDC_HCR_TRGB1888", "25 bpp TRGB 1888");

                choice.Option(HardwareCursorLayerColorFormat.Argb8888, "SAMA5_LCDC_HCR_ARGB8888", "32 bpp ARGB 8888");

                choice.Option(HardwareCursorLayerColorFormat.Rgba8888, "SAMA5_LCDC_HCR_RGBA8888", "32 bpp RGBA 8888");
            });
        }

        if (Symbols.DebugLcdInfo.Value)
        {
            Sama5LcdcRegdebug = this.Config<bool>("SAMA5_LCDC_REGDEBUG")
                .Prompt("Register-Level Debug")
                .Default(false)
                .Help("Enable very low-level register access debug.  Depends on CONFIG_DEBUG_LCD_INFO.");
        }
    }
}

internal sealed class Sama5McanDeviceDriverOptionsMenu : Menu
{
    public enum McanClockSource { Slow, Main, Plla, Upll, Mck }
    public Choice<McanClockSource> SelectedMcanClockSource { get; private set; } = null!;
    public Config<int> Sama5McanClksrcPrescaler { get; private set; } = null!;
    public Sama5Mcan0DeviceDriverOptionsMenu Mcan0DeviceDriverOptions { get; private set; } = null!;
    public Sama5Mcan1DeviceDriverOptionsMenu Mcan1DeviceDriverOptions { get; private set; } = null!;
    public Config<bool> Sama5McanRegdebug { get; private set; } = null!;

    internal Sama5McanDeviceDriverOptionsMenu() : base("MCAN device driver options")
    {
        SelectedMcanClockSource = this.Choice<McanClockSource>(choice =>
        {
            choice.Prompt("MCAN clock source");
            choice.Default(McanClockSource.Upll);

            choice.Option(McanClockSource.Slow, "SAMA5_MCAN_CLKSRC_SLOW", "Slow clock");

            choice.Option(McanClockSource.Main, "SAMA5_MCAN_CLKSRC_MAIN", "Main clock");

            choice.Option(McanClockSource.Plla, "SAMA5_MCAN_CLKSRC_PLLA", "PLLA clock");

            choice.Option(McanClockSource.Upll, "SAMA5_MCAN_CLKSRC_UPLL", "UPLL clock");

            choice.Option(McanClockSource.Mck, "SAMA5_MCAN_CLKSRC_MCK", "Master clock");
        });

        Sama5McanClksrcPrescaler = this.Config<int>("SAMA5_MCAN_CLKSRC_PRESCALER")
            .Prompt("MCAN clock prescaler")
            .Default(6)
            .Range(static () => RuleValue.From("1"), static () => RuleValue.From("1024"))
            .Help("The frequency associated with time quanta is derived by dividing\ndown the input frequency. This setting provides prescaler/divider\nmust lie the range of 1 to 1024.");

        if (Symbols.Sama5Mcan0.Value)
        {
            Mcan0DeviceDriverOptions = this.Add(new Sama5Mcan0DeviceDriverOptionsMenu());
        }

        if (Symbols.Sama5Mcan1.Value)
        {
            Mcan1DeviceDriverOptions = this.Add(new Sama5Mcan1DeviceDriverOptionsMenu());
        }

        if (Symbols.DebugCanInfo.Value)
        {
            Sama5McanRegdebug = this.Config<bool>("SAMA5_MCAN_REGDEBUG")
                .Prompt("CAN Register level debug")
                .Default(false)
                .Help("Output detailed register-level CAN device debug information.\nRequires also CONFIG_DEBUG_CAN_INFO.");
        }
    }
}

internal sealed class Sama5GmacDeviceDriverOptionsMenu : Menu
{
    public enum GmacSpeed { Eth10mbps, Eth100mbps, Eth1000mbps }
    public Config<int> Sama5GmacNrxbuffers { get; private set; } = null!;
    public Config<int> Sama5GmacNtxbuffers { get; private set; } = null!;
    public Config<bool> Sama5GmacPreallocate { get; private set; } = null!;
    public Config<bool> Sama5GmacNbc { get; private set; } = null!;
    public Config<int> Sama5GmacPhyaddr { get; private set; } = null!;
    public Config<bool> Sama5GmacPhyinit { get; private set; } = null!;
    public Config<bool> Sama5GmacAutoneg { get; private set; } = null!;
    public Config<bool> Sama5GmacEthfd { get; private set; } = null!;
    public Choice<GmacSpeed> SelectedGmacSpeed { get; private set; } = null!;
    public Config<bool> Sama5GmacRegdebug { get; private set; } = null!;

    internal Sama5GmacDeviceDriverOptionsMenu() : base("GMAC device driver options")
    {
        Sama5GmacNrxbuffers = this.Config<int>("SAMA5_GMAC_NRXBUFFERS")
            .Prompt("Number of RX buffers")
            .Default(16)
            .Help("GMAC buffer memory is segmented into 128 byte units (not\nconfigurable).  This setting provides the number of such 128 byte\nunits used for reception.  This is also equal to the number of RX\ndescriptors that will be allocated  The selected value must be an\neven power of 2.");

        Sama5GmacNtxbuffers = this.Config<int>("SAMA5_GMAC_NTXBUFFERS")
            .Prompt("Number of TX buffers")
            .Default(8)
            .Help("GMAC buffer memory is segmented into full Ethernet packets (size\nNET_BUFSIZE bytes).  This setting provides the number of such packets\nthat can be in flight.  This is also equal to the number of TX\ndescriptors that will be allocated.");

        Sama5GmacPreallocate = this.Config<bool>("SAMA5_GMAC_PREALLOCATE")
            .Prompt("Preallocate buffers")
            .Default(false)
            .Help("Buffer an descriptor many may either be allocated from the memory\npool or pre-allocated to lie in .bss.  This options selected pre-\nallocated buffer memory.");

        Sama5GmacNbc = this.Config<bool>("SAMA5_GMAC_NBC")
            .Prompt("Disable Broadcast")
            .Default(false)
            .Help("Select to disable receipt of broadcast packets.");

        Sama5GmacPhyaddr = this.Config<int>("SAMA5_GMAC_PHYADDR")
            .Prompt("PHY address")
            .Default(1)
            .Help("The 5-bit address of the PHY on the board.  Default: 1");

        Sama5GmacPhyinit = this.Config<bool>("SAMA5_GMAC_PHYINIT")
            .Prompt("Board-specific PHY Initialization")
            .Default(false)
            .Help("Some boards require specialized initialization of the PHY before it can be used.\nThis may include such things as configuring GPIOs, resetting the PHY, etc.  If\nSAMA5_GMAC_PHYINIT is defined in the configuration then the board specific logic must\nprovide sam_phyinitialize();  The SAMA5 GMAC driver will call this function\none time before it first uses the PHY.");

        Sama5GmacAutoneg = this.Config<bool>("SAMA5_GMAC_AUTONEG")
            .Prompt("Use autonegotiation")
            .Default(true)
            .Help("Use PHY autonegotiation to determine speed and mode");

        if (!Sama5GmacAutoneg.Value)
        {
            Sama5GmacEthfd = this.Config<bool>("SAMA5_GMAC_ETHFD")
                .Prompt("Full duplex")
                .Default(false)
                .Help("If SAMA5_GMAC_AUTONEG is not defined, then this may be defined to\nselect full duplex mode. Default: half-duplex");

            SelectedGmacSpeed = this.Choice<GmacSpeed>(choice =>
            {
                choice.Prompt("GMAC Speed");
                choice.Default(GmacSpeed.Eth100mbps);
                choice.Help("If autonegotiation is not used, then you must select the fixed speed\nof the PHY");

                choice.Option(GmacSpeed.Eth10mbps, "SAMA5_GMAC_ETH10MBPS", "10 Mbps")
                    .Help("If SAMA5_GMAC_AUTONEG is not defined, then this may be defined to select 10 MBps\nspeed.  Default: 100 Mbps");

                choice.Option(GmacSpeed.Eth100mbps, "SAMA5_GMAC_ETH100MBPS", "100 Mbps")
                    .Help("If SAMA5_GMAC_AUTONEG is not defined, then this may be defined to select 100 MBps\nspeed.  Default: 100 Mbps");

                choice.Option(GmacSpeed.Eth1000mbps, "SAMA5_GMAC_ETH1000MBPS", "1000 Mbps")
                    .Help("If SAMA5_GMAC_AUTONEG is not defined, then this may be defined to select 1000 MBps\nspeed.  Default: 100 Mbps");
            });
        }

        if (Symbols.DebugNetInfo.Value)
        {
            Sama5GmacRegdebug = this.Config<bool>("SAMA5_GMAC_REGDEBUG")
                .Prompt("Register-Level Debug")
                .Default(false)
                .Help("Enable very low-level register access debug.  Depends on CONFIG_DEBUG_NET_INFO.");
        }
    }
}

internal sealed class Sama5EmacDeviceDriverOptionsMenu : Menu
{
    public Config<int> Sama5EmacNrxbuffers { get; private set; } = null!;
    public Config<int> Sama5EmacNtxbuffers { get; private set; } = null!;
    public Config<int> Sama5EmacPhyaddr { get; private set; } = null!;
    public Config<bool> Sama5EmacPhyinit { get; private set; } = null!;
    public Config<bool> Sama5EmacMii { get; private set; } = null!;
    public Config<bool> Sama5EmacRmii { get; private set; } = null!;
    public Config<bool> Sama5EmacAutoneg { get; private set; } = null!;
    public Config<bool> Sama5EmacEthfd { get; private set; } = null!;
    public Config<bool> Sama5EmacEth100mbps { get; private set; } = null!;
    public Config<int> Sama5EmacPhysr { get; private set; } = null!;
    public Config<bool> Sama5EmacPhysrAltconfig { get; private set; } = null!;
    public Config<Hex> Sama5EmacPhysrAltmode { get; private set; } = null!;
    public Config<Hex> Sama5EmacPhysr10hd { get; private set; } = null!;
    public Config<Hex> Sama5EmacPhysr100hd { get; private set; } = null!;
    public Config<Hex> Sama5EmacPhysr10fd { get; private set; } = null!;
    public Config<Hex> Sama5EmacPhysr100fd { get; private set; } = null!;
    public Config<Hex> Sama5EmacPhysrSpeed { get; private set; } = null!;
    public Config<Hex> Sama5EmacPhysr100mbps { get; private set; } = null!;
    public Config<Hex> Sama5EmacPhysrMode { get; private set; } = null!;
    public Config<Hex> Sama5EmacPhysrFullduplex { get; private set; } = null!;
    public Config<bool> Sama5EmacaPreallocate { get; private set; } = null!;
    public Config<bool> Sama5EmacaNbc { get; private set; } = null!;
    public Config<bool> Sama5EmacaRegdebug { get; private set; } = null!;

    internal Sama5EmacDeviceDriverOptionsMenu() : base("EMAC device driver options")
    {
        Sama5EmacNrxbuffers = this.Config<int>("SAMA5_EMAC_NRXBUFFERS")
            .Prompt("Number of RX buffers")
            .Default(16)
            .Help("EMAC buffer memory is segmented into 128 byte units (not\nconfigurable).  This setting provides the number of such 128 byte\nunits used for reception.  This is also equal to the number of RX\ndescriptors that will be allocated  The selected value must be an\neven power of 2.");

        Sama5EmacNtxbuffers = this.Config<int>("SAMA5_EMAC_NTXBUFFERS")
            .Prompt("Number of TX buffers")
            .Default(8)
            .Help("EMAC buffer memory is segmented into full Ethernet packets (size\nNET_BUFSIZE bytes).  This setting provides the number of such packets\nthat can be in flight.  This is also equal to the number of TX\ndescriptors that will be allocated.");

        Sama5EmacPhyaddr = this.Config<int>("SAMA5_EMAC_PHYADDR")
            .Prompt("PHY address")
            .Default(1)
            .Help("The 5-bit address of the PHY on the board.  Default: 1");

        Sama5EmacPhyinit = this.Config<bool>("SAMA5_EMAC_PHYINIT")
            .Prompt("Board-specific PHY Initialization")
            .Default(false)
            .Help("Some boards require specialized initialization of the PHY before it can be used.\nThis may include such things as configuring GPIOs, resetting the PHY, etc.  If\nSAMA5_EMAC_PHYINIT is defined in the configuration then the board specific logic must\nprovide sam_phyinitialize();  The SAMA5 EMAC driver will call this function\none time before it first uses the PHY.");

        Sama5EmacMii = this.Config<bool>("SAMA5_EMAC_MII")
            .Prompt("Use MII interface")
            .Default(false)
            .Help("Support Ethernet MII interface (vs RMII).");

        Sama5EmacRmii = this.Config<bool>("SAMA5_EMAC_RMII")
            .Default(() => !Sama5EmacMii.Value);

        Sama5EmacAutoneg = this.Config<bool>("SAMA5_EMAC_AUTONEG")
            .Prompt("Use autonegotiation")
            .Default(true)
            .Help("Use PHY autonegotiation to determine speed and mode");

        if (!Sama5EmacAutoneg.Value)
        {
            Sama5EmacEthfd = this.Config<bool>("SAMA5_EMAC_ETHFD")
                .Prompt("Full duplex")
                .Default(false)
                .Help("If SAMA5_EMAC_AUTONEG is not defined, then this may be defined to select full duplex\nmode. Default: half-duplex");
        }

        if (!Sama5EmacAutoneg.Value)
        {
            Sama5EmacEth100mbps = this.Config<bool>("SAMA5_EMAC_ETH100MBPS")
                .Prompt("100 Mbps")
                .Default(false)
                .Help("If SAMA5_EMAC_AUTONEG is not defined, then this may be defined to select 100 MBps\nspeed.  Default: 10 Mbps");
        }

        if (Sama5EmacAutoneg.Value)
        {
            Sama5EmacPhysr = this.Config<int>("SAMA5_EMAC_PHYSR")
                .Prompt("PHY Status Register Address (decimal)")
                .Help("This must be provided if SAMA5_EMAC_AUTONEG is defined.  The PHY status register\naddress may diff from PHY to PHY.  This configuration sets the address of\nthe PHY status register.");
        }

        if (Sama5EmacAutoneg.Value)
        {
            Sama5EmacPhysrAltconfig = this.Config<bool>("SAMA5_EMAC_PHYSR_ALTCONFIG")
                .Prompt("PHY Status Alternate Bit Layout")
                .Default(false)
                .Help("Different PHYs present speed and mode information in different ways.  Some\nwill present separate information for speed and mode (this is the default).\nThose PHYs, for example, may provide a 10/100 Mbps indication and a separate\nfull/half duplex indication. This options selects an alternative representation\nwhere speed and mode information are combined.  This might mean, for example,\nseparate bits for 10HD, 100HD, 10FD and 100FD.");
        }

        if (Sama5EmacAutoneg.Value)
        {
            if (Sama5EmacPhysrAltconfig.Value)
            {
                Sama5EmacPhysrAltmode = this.Config<Hex>("SAMA5_EMAC_PHYSR_ALTMODE")
                    .Prompt("PHY Mode Mask")
                    .Help("This must be provided if SAMA5_EMAC_AUTONEG is defined.  This provide bit mask\nfor isolating the speed and full/half duplex mode bits.");

                Sama5EmacPhysr10hd = this.Config<Hex>("SAMA5_EMAC_PHYSR_10HD")
                    .Prompt("10MBase-T Half Duplex Value")
                    .Help("This must be provided if SAMA5_EMAC_AUTONEG is defined.  This is the value\nunder the bit mask that represents the 10Mbps, half duplex setting.");

                Sama5EmacPhysr100hd = this.Config<Hex>("SAMA5_EMAC_PHYSR_100HD")
                    .Prompt("100Base-T Half Duplex Value")
                    .Help("This must be provided if SAMA5_EMAC_AUTONEG is defined.  This is the value\nunder the bit mask that represents the 100Mbps, half duplex setting.");

                Sama5EmacPhysr10fd = this.Config<Hex>("SAMA5_EMAC_PHYSR_10FD")
                    .Prompt("10Base-T Full Duplex Value")
                    .Help("This must be provided if SAMA5_EMAC_AUTONEG is defined.  This is the value\nunder the bit mask that represents the 10Mbps, full duplex setting.");

                Sama5EmacPhysr100fd = this.Config<Hex>("SAMA5_EMAC_PHYSR_100FD")
                    .Prompt("100Base-T Full Duplex Value")
                    .Help("This must be provided if SAMA5_EMAC_AUTONEG is defined.  This is the value\nunder the bit mask that represents the 100Mbps, full duplex setting.");
            }

            if (!Sama5EmacPhysrAltconfig.Value)
            {
                Sama5EmacPhysrSpeed = this.Config<Hex>("SAMA5_EMAC_PHYSR_SPEED")
                    .Prompt("PHY Speed Mask")
                    .Help("This must be provided if SAMA5_EMAC_AUTONEG is defined.  This provides bit mask\nfor isolating the 10 or 100MBps speed indication.");

                Sama5EmacPhysr100mbps = this.Config<Hex>("SAMA5_EMAC_PHYSR_100MBPS")
                    .Prompt("PHY 100Mbps Speed Value")
                    .Help("This must be provided if SAMA5_EMAC_AUTONEG is defined.  This provides the value\nof the speed bit(s) indicating 100MBps speed.");

                Sama5EmacPhysrMode = this.Config<Hex>("SAMA5_EMAC_PHYSR_MODE")
                    .Prompt("PHY Mode Mask")
                    .Help("This must be provided if SAMA5_EMAC_AUTONEG is defined.  This provide bit mask\nfor isolating the full or half duplex mode bits.");

                Sama5EmacPhysrFullduplex = this.Config<Hex>("SAMA5_EMAC_PHYSR_FULLDUPLEX")
                    .Prompt("PHY Full Duplex Mode Value")
                    .Help("This must be provided if SAMA5_EMAC_AUTONEG is defined.  This provides the\nvalue of the mode bits indicating full duplex mode.");
            }
        }

        Sama5EmacaPreallocate = this.Config<bool>("SAMA5_EMACA_PREALLOCATE")
            .Prompt("Preallocate buffers")
            .Default(false)
            .Help("Buffer an descriptor many may either be allocated from the memory\npool or pre-allocated to lie in .bss.  This options selected pre-\nallocated buffer memory.");

        Sama5EmacaNbc = this.Config<bool>("SAMA5_EMACA_NBC")
            .Prompt("Disable Broadcast")
            .Default(false)
            .Help("Select to disable receipt of broadcast packets.");

        if (Symbols.DebugNetFeatures.Raw)
        {
            Sama5EmacaRegdebug = this.Config<bool>("SAMA5_EMACA_REGDEBUG")
                .Prompt("Register-Level Debug")
                .Default(false)
                .Help("Enable very low-level register access debug.  Depends on CONFIG_DEBUG_NET_FEATURES.");
        }
    }
}

internal sealed class Sama5EmacDeviceDriverOptionsMenu2 : Menu
{
    public Sama5Emac0DeviceDriverOptionsMenu Emac0DeviceDriverOptions { get; private set; } = null!;
    public Sama5Emac1DeviceDriverOptionsMenu Emac1DeviceDriverOptions { get; private set; } = null!;
    public Config<bool> Sama5EmacbPreallocate { get; private set; } = null!;
    public Config<bool> Sama5EmacbNbc { get; private set; } = null!;
    public Config<bool> Sama5EmacbDebug { get; private set; } = null!;
    public Config<bool> Sama5EmacbRegdebug { get; private set; } = null!;

    internal Sama5EmacDeviceDriverOptionsMenu2() : base("EMAC device driver options")
    {
        if (Symbols.Sama5Emac0.Value)
        {
            Emac0DeviceDriverOptions = this.Add(new Sama5Emac0DeviceDriverOptionsMenu());
        }

        if (Symbols.Sama5Emac1.Value)
        {
            Emac1DeviceDriverOptions = this.Add(new Sama5Emac1DeviceDriverOptionsMenu());
        }

        Sama5EmacbPreallocate = this.Config<bool>("SAMA5_EMACB_PREALLOCATE")
            .Prompt("Preallocate buffers")
            .Default(false)
            .Help("Buffer an descriptor many may either be allocated from the memory\npool or pre-allocated to lie in .bss.  This options selected pre-\nallocated buffer memory.");

        Sama5EmacbNbc = this.Config<bool>("SAMA5_EMACB_NBC")
            .Prompt("Disable Broadcast")
            .Default(false)
            .Help("Select to disable receipt of broadcast packets.");

        if (Symbols.DebugFeatures.Value && !Symbols.DebugNet.Value)
        {
            Sama5EmacbDebug = this.Config<bool>("SAMA5_EMACB_DEBUG")
                .Prompt("Force EMAC0/1 DEBUG")
                .Default(false)
                .Help("This option will force debug output from EMAC driver even without\nnetwork debug output enabled.  This is not normally something\nthat would want to do but is convenient if you are debugging the\ndriver and do not want to get overloaded with other\nnetwork-related debug output.");
        }

        if (Symbols.DebugNetInfo.Value)
        {
            Sama5EmacbRegdebug = this.Config<bool>("SAMA5_EMACB_REGDEBUG")
                .Prompt("Register-Level Debug")
                .Default(false)
                .Help("Enable very low-level register access debug.  Depends on CONFIG_DEBUG_NET_INFO.");
        }
    }
}

internal sealed class Sama5CanDeviceDriverOptionsMenu : Menu
{
    public Config<int> Sama5Can0Baud { get; private set; } = null!;
    public Config<int> Sama5Can0Nrecvmb { get; private set; } = null!;
    public Config<Hex> Sama5Can0Addr0 { get; private set; } = null!;
    public Config<Hex> Sama5Can0Mask0 { get; private set; } = null!;
    public Config<Hex> Sama5Can0Addr1 { get; private set; } = null!;
    public Config<Hex> Sama5Can0Mask1 { get; private set; } = null!;
    public Config<Hex> Sama5Can0Addr2 { get; private set; } = null!;
    public Config<Hex> Sama5Can0Mask2 { get; private set; } = null!;
    public Config<int> Sama5Can1Baud { get; private set; } = null!;
    public Config<int> Sama5Can1Nrecvmb { get; private set; } = null!;
    public Config<Hex> Sama5Can1Addr0 { get; private set; } = null!;
    public Config<Hex> Sama5Can1Mask0 { get; private set; } = null!;
    public Config<Hex> Sama5Can1Addr1 { get; private set; } = null!;
    public Config<Hex> Sama5Can1Mask1 { get; private set; } = null!;
    public Config<Hex> Sama5Can1Addr2 { get; private set; } = null!;
    public Config<Hex> Sama5Can1Mask2 { get; private set; } = null!;
    public Config<bool> Sama5CanAutobaud { get; private set; } = null!;
    public Config<bool> Sama5CanRegdebug { get; private set; } = null!;

    internal Sama5CanDeviceDriverOptionsMenu() : base("CAN device driver options")
    {
        if (Symbols.Sama5Can0.Value)
        {
            if (Symbols.Sama5Can0.Value)
            {
                Sama5Can0Baud = this.Config<int>("SAMA5_CAN0_BAUD")
                    .Prompt("CAN0 BAUD")
                    .Default(250000)
                    .Help("CAN0 BAUD rate.  Required if SAMA5_CAN0 is defined.");
            }

            Sama5Can0Nrecvmb = this.Config<int>("SAMA5_CAN0_NRECVMB")
                .Prompt("Number of receive mailboxes")
                .Default(1)
                .Range(static () => RuleValue.From("1"), static () => RuleValue.From("3"))
                .Help("The SAMA5 CAN0 peripheral supports 8 mailboxes that can be used for\nsending and receiving messages.  Up the three of these can be set\naside statically for message reception.  The remainder can be\nconfigured dynamically to send CAN messages.  Multiple receive\nmailboxes might needed to either (1) receive bursts of messages, or\n(2) to support multiple groups of messages filtered on message ID.\n\nNOTE:  The maximum of 3 is a completely arbitrary design decision\nand can certainly be changed if you need more.");

            Sama5Can0Addr0 = this.Config<Hex>("SAMA5_CAN0_ADDR0")
                .Prompt("Mailbox 0 address")
                .Help("This setting defines the address for receive mailbox 0.  If CAN_EXTID\nis defined, this should be a 29-bit extended CAN address; otherwise\nit should be an 11-bit standard CAN address.");

            Sama5Can0Mask0 = this.Config<Hex>("SAMA5_CAN0_MASK0")
                .Prompt("Mailbox 0 address mask")
                .Default(static () => RuleValue.From("0x7fff"), when: static () => !Symbols.CanExtid.Value)
                .Default(static () => RuleValue.From("0x1fffffff"), when: static () => Symbols.CanExtid.Value)
                .Help("This setting defines the address mask for receive mailbox 0.  And\naddress matching SAMA5_CAN0_ADDR0 under this mask are accepted.  The\ndefault, all ones, forces an exact match.  A value of zero will accept\nany address.\n\nIf CAN_EXTID is defined, this should be a 29-bit extended CAN address\nmask; otherwise it should be an 11-bit standard CAN address.");

            Sama5Can0Addr1 = this.Config<Hex>("SAMA5_CAN0_ADDR1")
                .Prompt("Mailbox 1 address")
                .Help("This setting defines the address for receive mailbox 1.  If CAN_EXTID\nis defined, this should be a 29-bit extended CAN address; otherwise\nit should be an 11-bit standard CAN address.\n\nThis setting is ignored if SAMA5_CAN0_NRECVMB is less than 2.");

            Sama5Can0Mask1 = this.Config<Hex>("SAMA5_CAN0_MASK1")
                .Prompt("Mailbox 1 address mask")
                .Default(static () => RuleValue.From("0x7fff"), when: static () => !Symbols.CanExtid.Value)
                .Default(static () => RuleValue.From("0x1fffffff"), when: static () => Symbols.CanExtid.Value)
                .Help("This setting defines the address mask for receive mailbox 1.  And\naddress matching SAMA5_CAN0_ADDR1 under this mask are accepted.  The\ndefault, all ones, forces an exact match.  A value of zero will accept\nany address.\n\nIf CAN_EXTID is defined, this should be a 29-bit extended CAN address\nmask; otherwise it should be an 11-bit standard CAN address.\n\nThis setting is ignored if SAMA5_CAN0_NRECVMB is less than 2.");

            Sama5Can0Addr2 = this.Config<Hex>("SAMA5_CAN0_ADDR2")
                .Prompt("Mailbox 2 address")
                .Help("This setting defines the address for receive mailbox 2.  If CAN_EXTID\nis defined, this should be a 29-bit extended CAN address; otherwise\nit should be an 11-bit standard CAN address.\n\nThis setting is ignored if SAMA5_CAN0_NRECVMB is less than 3.");

            Sama5Can0Mask2 = this.Config<Hex>("SAMA5_CAN0_MASK2")
                .Prompt("Mailbox 1 address mask")
                .Default(static () => RuleValue.From("0x7fff"), when: static () => !Symbols.CanExtid.Value)
                .Default(static () => RuleValue.From("0x1fffffff"), when: static () => Symbols.CanExtid.Value)
                .Help("This setting defines the address mask for receive mailbox 2.  And\naddress matching SAMA5_CAN0_ADDR2 under this mask are accepted.  The\ndefault, all ones, forces an exact match.  A value of zero will accept\nany address.\n\nIf CAN_EXTID is defined, this should be a 29-bit extended CAN address\nmask; otherwise it should be an 11-bit standard CAN address.\n\nThis setting is ignored if SAMA5_CAN0_NRECVMB is less than 2.");
        }

        if (Symbols.Sama5Can1.Value)
        {
            if (Symbols.Sama5Can1.Value)
            {
                Sama5Can1Baud = this.Config<int>("SAMA5_CAN1_BAUD")
                    .Prompt("CAN1 BAUD")
                    .Default(250000)
                    .Help("CAN1 BAUD rate.  Required if SAMA5_CAN1 is defined.");
            }

            Sama5Can1Nrecvmb = this.Config<int>("SAMA5_CAN1_NRECVMB")
                .Prompt("Number of receive mailboxes")
                .Default(1)
                .Range(static () => RuleValue.From("1"), static () => RuleValue.From("3"))
                .Help("The SAMA5 CAN1 peripheral supports 8 mailboxes that can be used for\nsending and receiving messages.  Up the three of these can be set\naside statically for message reception.  The remainder can be\nconfigured dynamically to send CAN messages.  Multiple receive\nmailboxes might needed to either (1) receive bursts of messages, or\n(2) to support multiple groups of messages filtered on message ID.\n\nNOTE:  The maximum of 3 is a completely arbitrary design decision\nand can certainly be changed if you need more.");

            Sama5Can1Addr0 = this.Config<Hex>("SAMA5_CAN1_ADDR0")
                .Prompt("Mailbox 0 address")
                .Help("This setting defines the address for receive mailbox 0.  If CAN_EXTID\nis defined, this should be a 29-bit extended CAN address; otherwise\nit should be an 11-bit standard CAN address.");

            Sama5Can1Mask0 = this.Config<Hex>("SAMA5_CAN1_MASK0")
                .Prompt("Mailbox 0 address mask")
                .Default(static () => RuleValue.From("0x7fff"), when: static () => !Symbols.CanExtid.Value)
                .Default(static () => RuleValue.From("0x1fffffff"), when: static () => Symbols.CanExtid.Value)
                .Help("This setting defines the address mask for receive mailbox 0.  And\naddress matching SAMA5_CAN1_ADDR0 under this mask are accepted.  The\ndefault, all ones, forces an exact match.  A value of zero will accept\nany address.\n\nIf CAN_EXTID is defined, this should be a 29-bit extended CAN address\nmask; otherwise it should be an 11-bit standard CAN address.");

            Sama5Can1Addr1 = this.Config<Hex>("SAMA5_CAN1_ADDR1")
                .Prompt("Mailbox 1 address")
                .Help("This setting defines the address for receive mailbox 1.  If CAN_EXTID\nis defined, this should be a 29-bit extended CAN address; otherwise\nit should be an 11-bit standard CAN address.\n\nThis setting is ignored if SAMA5_CAN0_NRECVMB is less than 2.");

            Sama5Can1Mask1 = this.Config<Hex>("SAMA5_CAN1_MASK1")
                .Prompt("Mailbox 1 address mask")
                .Default(static () => RuleValue.From("0x7fff"), when: static () => !Symbols.CanExtid.Value)
                .Default(static () => RuleValue.From("0x1fffffff"), when: static () => Symbols.CanExtid.Value)
                .Help("This setting defines the address mask for receive mailbox 1.  And\naddress matching SAMA5_CAN1_ADDR1 under this mask are accepted.  The\ndefault, all ones, forces an exact match.  A value of zero will accept\nany address.\n\nIf CAN_EXTID is defined, this should be a 29-bit extended CAN address\nmask; otherwise it should be an 11-bit standard CAN address.\n\nThis setting is ignored if SAMA5_CAN1_NRECVMB is less than 2.");

            Sama5Can1Addr2 = this.Config<Hex>("SAMA5_CAN1_ADDR2")
                .Prompt("Mailbox 2 address")
                .Help("This setting defines the address for receive mailbox 2.  If CAN_EXTID\nis defined, this should be a 29-bit extended CAN address; otherwise\nit should be an 11-bit standard CAN address.\n\nThis setting is ignored if SAMA5_CAN1_NRECVMB is less than 3.");

            Sama5Can1Mask2 = this.Config<Hex>("SAMA5_CAN1_MASK2")
                .Prompt("Mailbox 2 address mask")
                .Default(static () => RuleValue.From("0x7fff"), when: static () => !Symbols.CanExtid.Value)
                .Default(static () => RuleValue.From("0x1fffffff"), when: static () => Symbols.CanExtid.Value)
                .Help("This setting defines the address mask for receive mailbox 2.  And\naddress matching SAMA5_CAN1_ADDR2 under this mask are accepted.  The\ndefault, all ones, forces an exact match.  A value of zero will accept\nany address.\n\nIf CAN_EXTID is defined, this should be a 29-bit extended CAN address\nmask; otherwise it should be an 11-bit standard CAN address.\n\nThis setting is ignored if SAMA5_CAN1_NRECVMB is less than 3.");
        }

        if (Symbols.Experimental.Value)
        {
            Sama5CanAutobaud = this.Config<bool>("SAMA5_CAN_AUTOBAUD")
                .Prompt("Enable auto-baud")
                .Default(false)
                .Help("Enable the SAMA5 auto-baud feature.  NOTE:  This feature is not yet\nfully implemented.");
        }

        if (Symbols.DebugCanInfo.Value)
        {
            Sama5CanRegdebug = this.Config<bool>("SAMA5_CAN_REGDEBUG")
                .Prompt("CAN Register level debug")
                .Default(false)
                .Help("Output detailed register-level CAN device debug information.\nRequires also CONFIG_DEBUG_CAN_INFO.");
        }
    }
}

internal sealed class Sama5SpiDeviceDriverOptionsMenu : Menu
{
    public enum Spi0XdmacChannelSelection { Xdmac0, Xdmac1 }
    public enum Spi1XdmacChannelSelection { Xdmac0, Xdmac1 }
    public Config<bool> Sama5SpiDma { get; private set; } = null!;
    public Config<bool> Sama5SpiXdma { get; private set; } = null!;
    public Choice<Spi0XdmacChannelSelection> SelectedSpi0XdmacChannelSelection { get; private set; } = null!;
    public Choice<Spi1XdmacChannelSelection> SelectedSpi1XdmacChannelSelection { get; private set; } = null!;
    public Config<int> Sama5SpiDmathreshold { get; private set; } = null!;
    public Config<bool> Sama5SpiDmadebug { get; private set; } = null!;
    public Config<bool> Sama5SpiRegdebug { get; private set; } = null!;

    internal Sama5SpiDeviceDriverOptionsMenu() : base("SPI device driver options")
    {
        if (Symbols.Sama5Dmac0.Value && Symbols.Sama5Spi0.Value || Symbols.Sama5Dmac1.Value && Symbols.Sama5Spi1.Value)
        {
            Sama5SpiDma = this.Config<bool>("SAMA5_SPI_DMA")
                .Prompt("SPI DMA")
                .Default(false)
                .Help("Use DMA to improve SPI transfer performance.");
        }

        if (Symbols.Sama5Xdmac0.Value || Symbols.Sama5Xdmac1.Value)
        {
            Sama5SpiXdma = this.Config<bool>("SAMA5_SPI_XDMA")
                .Prompt("SPI XDMA")
                .Default(false)
                .Help("Use XDMA to improve SPI transfer performance.");
        }

        if (Sama5SpiXdma.Value && Symbols.Sama5Spi0.Value)
        {
            SelectedSpi0XdmacChannelSelection = this.Choice<Spi0XdmacChannelSelection>(choice =>
            {
                choice.Prompt("SPI0 XDMAC channel selection");
                choice.Default(Spi0XdmacChannelSelection.Xdmac0);

                choice.Option(Spi0XdmacChannelSelection.Xdmac0, "SAMA5_SPI0_XDMAC0", "XDMAC0");

                choice.Option(Spi0XdmacChannelSelection.Xdmac1, "SAMA5_SPI0_XDMAC1", "XDMAC1");
            });
        }

        if (Sama5SpiXdma.Value && Symbols.Sama5Spi1.Value)
        {
            SelectedSpi1XdmacChannelSelection = this.Choice<Spi1XdmacChannelSelection>(choice =>
            {
                choice.Prompt("SPI1 XDMAC channel selection");
                choice.Default(Spi1XdmacChannelSelection.Xdmac0);

                choice.Option(Spi1XdmacChannelSelection.Xdmac0, "SAMA5_SPI1_XDMAC0", "XDMAC0");

                choice.Option(Spi1XdmacChannelSelection.Xdmac1, "SAMA5_SPI1_XDMAC1", "XDMAC1");
            });
        }

        if (Sama5SpiDma.Value || Sama5SpiXdma.Value)
        {
            Sama5SpiDmathreshold = this.Config<int>("SAMA5_SPI_DMATHRESHOLD")
                .Prompt("SPI DMA threshold")
                .Default(4)
                .Help("When SPI DMA is enabled, small DMA transfers will still be performed\nby polling logic.  But we need a threshold value to determine what\nis small.  That value is provided by SAMA5_SPI_DMATHRESHOLD.");
        }

        if ((Sama5SpiDma.Value || Sama5SpiXdma.Value) && Symbols.DebugFeatures.Value && Symbols.DebugDma.Value)
        {
            Sama5SpiDmadebug = this.Config<bool>("SAMA5_SPI_DMADEBUG")
                .Prompt("SPI DMA transfer debug")
                .Default(false)
                .Help("Enable special debug instrumentation analyze SPI DMA data transfers.\nThis logic is as non-invasive as possible:  It samples DMA\nregisters at key points in the data transfer and then dumps all of\nthe registers at the end of the transfer.");
        }

        if (Symbols.DebugSpiInfo.Value)
        {
            Sama5SpiRegdebug = this.Config<bool>("SAMA5_SPI_REGDEBUG")
                .Prompt("SPI Register level debug")
                .Default(false)
                .Help("Output detailed register-level SPI device debug information.\nRequires also CONFIG_DEBUG_SPI_INFO.");
        }
    }
}

internal sealed class Sama5FlexcomSpiDeviceDriverOptionsMenu : Menu
{
    public Config<bool> Sama5FlexcomSpiDma { get; private set; } = null!;
    public Config<int> Sama5FlexcomSpiDmacNumber { get; private set; } = null!;
    public Config<int> Sama5FlexcomSpiDmathreshold { get; private set; } = null!;
    public Config<bool> Sama5FlexcomSpiDmadebug { get; private set; } = null!;

    internal Sama5FlexcomSpiDeviceDriverOptionsMenu() : base("Flexcom SPI device driver options")
    {
        if (Symbols.Sama5Xdmac0.Value && Symbols.Sama5FlexcomSpi.Value || Symbols.Sama5Xdmac1.Value && Symbols.Sama5FlexcomSpi.Value)
        {
            Sama5FlexcomSpiDma = this.Config<bool>("SAMA5_FLEXCOM_SPI_DMA")
                .Prompt("Flexcom SPI DMA")
                .Default(false)
                .Help("Use DMA to improve SPI transfer performance.");
        }

        if (Sama5FlexcomSpiDma.Value)
        {
            Sama5FlexcomSpiDmacNumber = this.Config<int>("SAMA5_FLEXCOM_SPI_DMAC_NUMBER")
                .Prompt("Flexcom SPI DMA Controller number")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("Select which xdma controller to use for Flexcom SPI DMA.");
        }

        if (Sama5FlexcomSpiDma.Value)
        {
            Sama5FlexcomSpiDmathreshold = this.Config<int>("SAMA5_FLEXCOM_SPI_DMATHRESHOLD")
                .Prompt("FLEXCOM SPI DMA threshold")
                .Default(4)
                .Help("When SPI DMA is enabled, small DMA transfers will still be performed\nby polling logic.  But we need a threshold value to determine what\nis small.  That value is provided by SAMA5_SPI_DMATHRESHOLD.");
        }

        if (Symbols.Sama5SpiDma.Value && Symbols.DebugFeatures.Value && Symbols.DebugDma.Value)
        {
            Sama5FlexcomSpiDmadebug = this.Config<bool>("SAMA5_FLEXCOM_SPI_DMADEBUG")
                .Prompt("FLEXCOM SPI DMA transfer debug")
                .Default(false)
                .Help("Enable special debug instrumentation analyze SPI DMA data transfers.\nThis logic is as non-invasive as possible:  It samples DMA\nregisters at key points in the data transfer and then dumps all of\nthe registers at the end of the transfer.");
        }
    }
}

internal sealed class Sama5QspiDeviceDriverConfigurationMenu : Menu
{
    public Config<int> Sama5QspiDlybs { get; private set; } = null!;
    public Config<int> Sama5QspiDlybct { get; private set; } = null!;
    public Config<bool> Sama5QspiDma { get; private set; } = null!;
    public Config<int> Sama5QspiDmathreshold { get; private set; } = null!;
    public Config<bool> Sama5QspiDmadebug { get; private set; } = null!;
    public Config<bool> Sama5QspiRegdebug { get; private set; } = null!;

    internal Sama5QspiDeviceDriverConfigurationMenu() : base("QSPI Device Driver Configuration")
    {
        Sama5QspiDlybs = this.Config<int>("SAMA5_QSPI_DLYBS")
            .Prompt("Delay Before QSCK (nsec)")
            .Default(0);

        Sama5QspiDlybct = this.Config<int>("SAMA5_QSPI_DLYBCT")
            .Prompt("Delay Between Consecutive Transfers (nsec)")
            .Default(0);

        if (Symbols.Sama5Xdmac0.Value || Symbols.Sama5Xdmac1.Value)
        {
            Sama5QspiDma = this.Config<bool>("SAMA5_QSPI_DMA")
                .Prompt("QSPI DMA")
                .Default(false)
                .Help("Use XDMA to improve SPI transfer performance.");
        }

        if (Sama5QspiDma.Value)
        {
            Sama5QspiDmathreshold = this.Config<int>("SAMA5_QSPI_DMATHRESHOLD")
                .Prompt("QSPI DMA threshold")
                .Default(4)
                .Help("When QSPI (X)DMA is enabled, small DMA transfers will still be performed\nby polling logic.  But we need a threshold value to determine what\nis small.  That value is provided by SAMA5_QSPI_DMATHRESHOLD.");
        }

        if (Sama5QspiDma.Value && Symbols.DebugFeatures.Value && Symbols.DebugDma.Value)
        {
            Sama5QspiDmadebug = this.Config<bool>("SAMA5_QSPI_DMADEBUG")
                .Prompt("QSPI DMA transfer debug")
                .Default(false)
                .Help("Enable special debug instrumentation analyze QSPI DMA data transfers.\nThis logic is as non-invasive as possible:  It samples DMA\nregisters at key points in the data transfer and then dumps all of\nthe registers at the end of the transfer.");
        }

        if (Symbols.DebugSpiInfo.Value)
        {
            Sama5QspiRegdebug = this.Config<bool>("SAMA5_QSPI_REGDEBUG")
                .Prompt("QSPI Register level debug")
                .Default(false)
                .Help("Output detailed register-level QSPI device debug information.\nRequires also CONFIG_DEBUG_SPI_INFO.");
        }
    }
}

internal sealed class Sama5TwiDeviceDriverOptionsMenu : Menu
{
    public Config<int> Sama5Twi0Frequency { get; private set; } = null!;
    public Config<int> Sama5Twi1Frequency { get; private set; } = null!;
    public Config<int> Sama5Twi2Frequency { get; private set; } = null!;
    public Config<int> Sama5Twi3Frequency { get; private set; } = null!;
    public Config<int> Sama5TwiFc0Frequency { get; private set; } = null!;
    public Config<int> Sama5TwiFc1Frequency { get; private set; } = null!;
    public Config<int> Sama5TwiFc2Frequency { get; private set; } = null!;
    public Config<int> Sama5TwiFc3Frequency { get; private set; } = null!;
    public Config<int> Sama5TwiFc4Frequency { get; private set; } = null!;
    public Config<bool> Sama5TwiRegdebug { get; private set; } = null!;

    internal Sama5TwiDeviceDriverOptionsMenu() : base("TWI device driver options")
    {
        if (Symbols.Sama5Twi0.Value)
        {
            Sama5Twi0Frequency = this.Config<int>("SAMA5_TWI0_FREQUENCY")
                .Prompt("TWI0 Frequency")
                .Default(100000);
        }

        if (Symbols.Sama5Twi1.Value)
        {
            Sama5Twi1Frequency = this.Config<int>("SAMA5_TWI1_FREQUENCY")
                .Prompt("TWI1 Frequency")
                .Default(100000);
        }

        if (Symbols.Sama5Twi2.Value)
        {
            Sama5Twi2Frequency = this.Config<int>("SAMA5_TWI2_FREQUENCY")
                .Prompt("TWI2 Frequency")
                .Default(100000);
        }

        if (Symbols.Sama5Twi3.Value)
        {
            Sama5Twi3Frequency = this.Config<int>("SAMA5_TWI3_FREQUENCY")
                .Prompt("TWI3 Frequency")
                .Default(100000);
        }

        if (Symbols.Sama5FlexcomTwi0.Value)
        {
            Sama5TwiFc0Frequency = this.Config<int>("SAMA5_TWI_FC0_FREQUENCY")
                .Prompt("TWI4 (flexcom-0) Frequency")
                .Default(100000);
        }

        if (Symbols.Sama5FlexcomTwi1.Value)
        {
            Sama5TwiFc1Frequency = this.Config<int>("SAMA5_TWI_FC1_FREQUENCY")
                .Prompt("TWI5 (flexcom-1) Frequency")
                .Default(100000);
        }

        if (Symbols.Sama5FlexcomTwi2.Value)
        {
            Sama5TwiFc2Frequency = this.Config<int>("SAMA5_TWI_FC2_FREQUENCY")
                .Prompt("TWI6 (flexcom-2) Frequency")
                .Default(100000);
        }

        if (Symbols.Sama5FlexcomTwi3.Value)
        {
            Sama5TwiFc3Frequency = this.Config<int>("SAMA5_TWI_FC3_FREQUENCY")
                .Prompt("TWI7 (flexcom-3) Frequency")
                .Default(100000);
        }

        if (Symbols.Sama5FlexcomTwi4.Value)
        {
            Sama5TwiFc4Frequency = this.Config<int>("SAMA5_TWI_FC4_FREQUENCY")
                .Prompt("TWI8 (flexcom-4) Frequency")
                .Default(100000);
        }

        if (Symbols.DebugI2cInfo.Value)
        {
            Sama5TwiRegdebug = this.Config<bool>("SAMA5_TWI_REGDEBUG")
                .Prompt("TWI register level debug")
                .Default(false)
                .Help("Output detailed register-level TWI device debug information.\nVery invasive! Requires also CONFIG_DEBUG_I2C_INFO.");
        }
    }
}

internal sealed class Sama5SscConfigurationMenu : Menu
{
    public enum ReceiverClockSource { Rkinput, Txclk, Mckdiv }
    public enum ReceiverOutputClock { None, Cont, Xfr }
    public enum TransmitterClockSource { Tkinput, Rxclk, Mckdiv }
    public enum TransmitterOutputClock { None, Cont, Xfr }
    public enum ReceiverClockSource2 { Rkinput, Txclk, Mckdiv }
    public enum ReceiverOutputClock2 { None, Cont, Xfr }
    public enum TransmitterClockSource2 { Tkinput, Rxclk, Mckdiv }
    public enum TransmitterOutputClock2 { None, Cont, Xfr }
    public Config<int> Sama5SscMaxinflight { get; private set; } = null!;
    public Config<int> Sama5Ssc0Datalen { get; private set; } = null!;
    public Config<bool> Sama5Ssc0Rx { get; private set; } = null!;
    public Choice<ReceiverClockSource> SelectedReceiverClockSource { get; private set; } = null!;
    public Choice<ReceiverOutputClock> SelectedReceiverOutputClock { get; private set; } = null!;
    public Config<int> Sama5Ssc0RxFslen { get; private set; } = null!;
    public Config<int> Sama5Ssc0RxSttdly { get; private set; } = null!;
    public Config<bool> Sama5Ssc0Tx { get; private set; } = null!;
    public Choice<TransmitterClockSource> SelectedTransmitterClockSource { get; private set; } = null!;
    public Choice<TransmitterOutputClock> SelectedTransmitterOutputClock { get; private set; } = null!;
    public Config<int> Sama5Ssc0TxFslen { get; private set; } = null!;
    public Config<int> Sama5Ssc0TxSttdly { get; private set; } = null!;
    public Config<int> Sama5Ssc0MckdivSamplerate { get; private set; } = null!;
    public Config<bool> Sama5Ssc0Loopback { get; private set; } = null!;
    public Config<int> Sama5Ssc1Datalen { get; private set; } = null!;
    public Config<bool> Sama5Ssc1Rx { get; private set; } = null!;
    public Choice<ReceiverClockSource2> SelectedReceiverClockSource2 { get; private set; } = null!;
    public Choice<ReceiverOutputClock2> SelectedReceiverOutputClock2 { get; private set; } = null!;
    public Config<int> Sama5Ssc1RxFslen { get; private set; } = null!;
    public Config<int> Sama5Ssc1RxSttdly { get; private set; } = null!;
    public Config<bool> Sama5Ssc1Tx { get; private set; } = null!;
    public Choice<TransmitterClockSource2> SelectedTransmitterClockSource2 { get; private set; } = null!;
    public Choice<TransmitterOutputClock2> SelectedTransmitterOutputClock2 { get; private set; } = null!;
    public Config<int> Sama5Ssc1TxFslen { get; private set; } = null!;
    public Config<int> Sama5Ssc1TxSttdly { get; private set; } = null!;
    public Config<int> Sama5Ssc1MckdivSamplerate { get; private set; } = null!;
    public Config<bool> Sama5Ssc1Loopback { get; private set; } = null!;
    public Config<bool> Sama5SscDmadebug { get; private set; } = null!;
    public Config<bool> Sama5SscRegdebug { get; private set; } = null!;
    public Config<bool> Sama5SscQdebug { get; private set; } = null!;
    public Config<bool> Sama5SscDumpbuffers { get; private set; } = null!;

    internal Sama5SscConfigurationMenu() : base("SSC Configuration")
    {
        Sama5SscMaxinflight = this.Config<int>("SAMA5_SSC_MAXINFLIGHT")
            .Prompt("SSC queue size")
            .Default(16)
            .Help("This is the total number of transfers, both RX and TX, that can be\nenqueue before the caller is required to wait.  This setting\ndetermines the number certain queue data structures that will be\npre-allocated.");

        if (Symbols.Sama5Ssc0.Value)
        {
            this.Comment("SSC0 Configuration");

            Sama5Ssc0Datalen = this.Config<int>("SAMA5_SSC0_DATALEN")
                .Prompt("Data width (bits)")
                .Default(16)
                .Help("Data width in bits.  This is a default value and may be change\nvia the I2S interface");

            Sama5Ssc0Rx = this.Config<bool>("SAMA5_SSC0_RX")
                .Prompt("Enable I2C receiver")
                .Default(false)
                .Help("Enable I2S receipt logic");

            if (Sama5Ssc0Rx.Value)
            {
                SelectedReceiverClockSource = this.Choice<ReceiverClockSource>(choice =>
                {
                    choice.Prompt("Receiver clock source");
                    choice.Default(ReceiverClockSource.Mckdiv);

                    choice.Option(ReceiverClockSource.Rkinput, "SAMA5_SSC0_RX_RKINPUT", "RK input")
                        .Help("The SSC receiver clock is an external clock provided on the RK input\npin.  Sample rate determined by the external clock frequency.");

                    choice.Option(ReceiverClockSource.Txclk, "SAMA5_SSC0_RX_TXCLK", "Transmitter Clock")
                        .Help("The SSC receiver clock is transmitter clock.  RX sample rate is the same\nas the TX sample rate.");

                    choice.Option(ReceiverClockSource.Mckdiv, "SAMA5_SSC0_RX_MCKDIV", "MCK/2")
                        .Help("The SSC receiver clock is the MCK/2 divided by a up to 4095.  Desired\nsample rate must be provided below.");
                });

                if (!SelectedReceiverClockSource.Is(ReceiverClockSource.Rkinput))
                {
                    SelectedReceiverOutputClock = this.Choice<ReceiverOutputClock>(choice =>
                    {
                        choice.Prompt("Receiver output clock");
                        choice.Default(ReceiverOutputClock.None);

                        choice.Option(ReceiverOutputClock.None, "SAMA5_SSC0_RX_RKOUTPUT_NONE", "None");

                        choice.Option(ReceiverOutputClock.Cont, "SAMA5_SSC0_RX_RKOUTPUT_CONT", "Continuous");

                        choice.Option(ReceiverOutputClock.Xfr, "SAMA5_SSC0_RX_RKOUTPUT_XFR", "Only during transfers");
                    });
                }

                Sama5Ssc0RxFslen = this.Config<int>("SAMA5_SSC0_RX_FSLEN")
                    .Prompt("Receive Frame Sync Length")
                    .Default(1)
                    .Range(static () => RuleValue.From("1"), static () => RuleValue.From("255"))
                    .Help("This setting determines the pulse length of the Receive Frame Sync\nsignal in units of receive clock periods.");

                Sama5Ssc0RxSttdly = this.Config<int>("SAMA5_SSC0_RX_STTDLY")
                    .Prompt("Receive Start Delay Length")
                    .Default(0)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("255"))
                    .Help("This setting determines the pulse length to the start of data in\nreceive clock periods.  It must be greater than or equal to the RX\nframe synch length.  Zero means no start delay.");
            }

            Sama5Ssc0Tx = this.Config<bool>("SAMA5_SSC0_TX")
                .Prompt("Enable I2S transmitter")
                .Default(false)
                .Help("Enable I2S transmission logic");

            if (Sama5Ssc0Tx.Value)
            {
                SelectedTransmitterClockSource = this.Choice<TransmitterClockSource>(choice =>
                {
                    choice.Prompt("Transmitter clock source");
                    choice.Default(TransmitterClockSource.Mckdiv);

                    choice.Option(TransmitterClockSource.Tkinput, "SAMA5_SSC0_TX_TKINPUT", "TK input")
                        .Help("The SSC transmitter clock is an external clock provided on the TK input\npin.  Sample rate determined by the external clock frequency.");

                    choice.Option(TransmitterClockSource.Rxclk, "SAMA5_SSC0_TX_RXCLK", "Receiver Clock")
                        .Help("The SSC transmitter clock is receiver clock.  TX sample rate is the same\nas the RX sample rate.");

                    choice.Option(TransmitterClockSource.Mckdiv, "SAMA5_SSC0_TX_MCKDIV", "MCK/2")
                        .Help("The SSC transmitter clock is the MCK/2 divided by a up to 4095.  Desired\nsample rate must be provided below.");
                });

                if (!SelectedTransmitterClockSource.Is(TransmitterClockSource.Tkinput))
                {
                    SelectedTransmitterOutputClock = this.Choice<TransmitterOutputClock>(choice =>
                    {
                        choice.Prompt("Transmitter output clock");
                        choice.Default(TransmitterOutputClock.None);

                        choice.Option(TransmitterOutputClock.None, "SAMA5_SSC0_TX_TKOUTPUT_NONE", "None");

                        choice.Option(TransmitterOutputClock.Cont, "SAMA5_SSC0_TX_TKOUTPUT_CONT", "Continuous");

                        choice.Option(TransmitterOutputClock.Xfr, "SAMA5_SSC0_TX_TKOUTPUT_XFR", "Only during transfers");
                    });
                }

                Sama5Ssc0TxFslen = this.Config<int>("SAMA5_SSC0_TX_FSLEN")
                    .Prompt("Transmit Frame Sync Length")
                    .Default(1)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("255"))
                    .Help("This setting define the length of the Transmit Frame Sync signal in\nunits of transmit clock periods.  A value of zero disables this\nfeature.  In that case the TD line is driven with the default value\nduring the Transmit Frame Sync signal.");

                Sama5Ssc0TxSttdly = this.Config<int>("SAMA5_SSC0_TX_STTDLY")
                    .Prompt("Transmit Start Delay Length")
                    .Default(0)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("255"))
                    .Help("This setting determines the pulse length to the start of data in\ntransmit clock periods.  It must be greater than or equal to the RX\nframe synch length.  Zero means no start delay.");
            }

            if (SelectedReceiverClockSource.Is(ReceiverClockSource.Mckdiv) || SelectedTransmitterClockSource.Is(TransmitterClockSource.Mckdiv))
            {
                Sama5Ssc0MckdivSamplerate = this.Config<int>("SAMA5_SSC0_MCKDIV_SAMPLERATE")
                    .Prompt("Sample rate")
                    .Default(48000)
                    .Help("If the either the receiver or transmitter clock is provided by MCK/2 divided\ndown, then the sample rate must be provided.  The bit rate will be the product\nof the sample rate and the data width.  The SSC driver will determine the best\ndivider to obtain that bit rate (up to 4095).  If the bit rate can be realized\nby dividing down the MCK/2, a compile time error will occur.");
            }

            if (Sama5Ssc0Tx.Value && Sama5Ssc0Rx.Value)
            {
                Sama5Ssc0Loopback = this.Config<bool>("SAMA5_SSC0_LOOPBACK")
                    .Prompt("Loopback mode")
                    .Default(false)
                    .Help("If both the receiver and transmitter are enabled, then the SSC can\nbe configured in loopback mode.  This setting selects SSC loopback\nand will cause the LOOP bit to be set in the SSC_RFMR register. In\nthis case, RD is connected to TD, RF is connected to TF and RK is\nconnected to TK.");
            }
        }

        if (Symbols.Sama5Ssc1.Value)
        {
            this.Comment("SSC1 Configuration");

            Sama5Ssc1Datalen = this.Config<int>("SAMA5_SSC1_DATALEN")
                .Prompt("Data width (bits)")
                .Default(16)
                .Help("Data width in bits.  This is a default value and may be change\nvia the I2S interface");

            Sama5Ssc1Rx = this.Config<bool>("SAMA5_SSC1_RX")
                .Prompt("Enable I2C receiver")
                .Default(false)
                .Help("Enable I2S receipt logic");

            if (Sama5Ssc1Rx.Value)
            {
                SelectedReceiverClockSource2 = this.Choice<ReceiverClockSource2>(choice =>
                {
                    choice.Prompt("Receiver clock source");
                    choice.Default(ReceiverClockSource2.Mckdiv);

                    choice.Option(ReceiverClockSource2.Rkinput, "SAMA5_SSC1_RX_RKINPUT", "RK input")
                        .Help("The SSC receiver clock is an external clock provided on the RK input\npin.  Sample rate determined by the external clock frequency.");

                    choice.Option(ReceiverClockSource2.Txclk, "SAMA5_SSC1_RX_TXCLK", "Transmitter Clock")
                        .Help("The SSC receiver clock is transmitter clock.  RX sample rate is the same\nas the TX sample rate.");

                    choice.Option(ReceiverClockSource2.Mckdiv, "SAMA5_SSC1_RX_MCKDIV", "MCK/2")
                        .Help("The SSC receiver clock is the MCK/2 divided by a up to 4095.  Desired\nsample rate must be provided below.");
                });

                if (!SelectedReceiverClockSource2.Is(ReceiverClockSource2.Rkinput))
                {
                    SelectedReceiverOutputClock2 = this.Choice<ReceiverOutputClock2>(choice =>
                    {
                        choice.Prompt("Receiver output clock");
                        choice.Default(ReceiverOutputClock2.None);

                        choice.Option(ReceiverOutputClock2.None, "SAMA5_SSC1_RX_RKOUTPUT_NONE", "None");

                        choice.Option(ReceiverOutputClock2.Cont, "SAMA5_SSC1_RX_RKOUTPUT_CONT", "Continuous");

                        choice.Option(ReceiverOutputClock2.Xfr, "SAMA5_SSC1_RX_RKOUTPUT_XFR", "Only during transfers");
                    });
                }

                Sama5Ssc1RxFslen = this.Config<int>("SAMA5_SSC1_RX_FSLEN")
                    .Prompt("Receive Frame Sync Length")
                    .Default(1)
                    .Range(static () => RuleValue.From("1"), static () => RuleValue.From("255"))
                    .Help("This setting determines the pulse length of the Receive Frame Sync\nsignal in units of receive clock periods.");

                Sama5Ssc1RxSttdly = this.Config<int>("SAMA5_SSC1_RX_STTDLY")
                    .Prompt("Receive Start Delay Length")
                    .Default(0)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("255"))
                    .Help("This setting determines the pulse length to the start of data of\nreceive clock periods.  It must be greater than or equal to the RX\nframe synch length.  Zero means no start delay.");
            }

            Sama5Ssc1Tx = this.Config<bool>("SAMA5_SSC1_TX")
                .Prompt("Enable I2S transmitter")
                .Default(false)
                .Help("Enable I2S transmission logic");

            if (Sama5Ssc1Tx.Value)
            {
                SelectedTransmitterClockSource2 = this.Choice<TransmitterClockSource2>(choice =>
                {
                    choice.Prompt("Transmitter clock source");
                    choice.Default(TransmitterClockSource2.Mckdiv);

                    choice.Option(TransmitterClockSource2.Tkinput, "SAMA5_SSC1_TX_TKINPUT", "TK input")
                        .Help("The SSC transmitter clock is an external clock provided on the TK input\npin.  Sample rate determined by the external clock frequency.");

                    choice.Option(TransmitterClockSource2.Rxclk, "SAMA5_SSC1_TX_RXCLK", "Receiver Clock")
                        .Help("The SSC transmitter clock is receiver clock.  TX sample rate is the same\nas the RX sample rate.");

                    choice.Option(TransmitterClockSource2.Mckdiv, "SAMA5_SSC1_TX_MCKDIV", "MCK/2")
                        .Help("The SSC transmitter clock is the MCK/2 divided by a up to 4095.  Desired\nsample rate must be provided below.");
                });

                if (!SelectedTransmitterClockSource2.Is(TransmitterClockSource2.Tkinput))
                {
                    SelectedTransmitterOutputClock2 = this.Choice<TransmitterOutputClock2>(choice =>
                    {
                        choice.Prompt("Transmitter output clock");
                        choice.Default(TransmitterOutputClock2.None);

                        choice.Option(TransmitterOutputClock2.None, "SAMA5_SSC1_TX_TKOUTPUT_NONE", "None");

                        choice.Option(TransmitterOutputClock2.Cont, "SAMA5_SSC1_TX_TKOUTPUT_CONT", "Continuous");

                        choice.Option(TransmitterOutputClock2.Xfr, "SAMA5_SSC1_TX_TKOUTPUT_XFR", "Only during transfers");
                    });
                }

                Sama5Ssc1TxFslen = this.Config<int>("SAMA5_SSC1_TX_FSLEN")
                    .Prompt("Receive Frame Sync Length")
                    .Default(1)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("255"))
                    .Help("This setting define the length of the Transmit Frame Sync signal in\nunits of transmit clock periods.  A value of zero disables this\nfeature.  In that case the TD line is driven with the default value\nduring the Transmit Frame Sync signal.");

                Sama5Ssc1TxSttdly = this.Config<int>("SAMA5_SSC1_TX_STTDLY")
                    .Prompt("Transmit Start Delay Length")
                    .Default(0)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("255"))
                    .Help("This setting determines the pulse length to the start of data in\ntransmit clock periods.  It must be greater than or equal to the RX\nframe synch length.  Zero means no start delay.");
            }

            if (SelectedReceiverClockSource2.Is(ReceiverClockSource2.Mckdiv) || SelectedTransmitterClockSource2.Is(TransmitterClockSource2.Mckdiv))
            {
                Sama5Ssc1MckdivSamplerate = this.Config<int>("SAMA5_SSC1_MCKDIV_SAMPLERATE")
                    .Prompt("Sample rate")
                    .Default(48000)
                    .Help("If the either the receiver or transmitter clock is provided by MCK/2 divided\ndown, then the sample rate must be provided.  The bit rate will be the product\nof the sample rate and the data width.  The SSC driver will determine the best\ndivider to obtain that bit rate (up to 4095).  If the bit rate can be realized\nby dividing down the MCK/2, a compile time error will occur.");
            }

            if (Sama5Ssc1Tx.Value && Sama5Ssc1Rx.Value)
            {
                Sama5Ssc1Loopback = this.Config<bool>("SAMA5_SSC1_LOOPBACK")
                    .Prompt("Loopback mode")
                    .Default(false)
                    .Help("If both the receiver and transmitter are enabled, then the SSC can\nbe configured in loopback mode.  This setting selects SSC loopback\nand will cause the LOOP bit to be set in the SSC_RFMR register. In\nthis case, RD is connected to TD, RF is connected to TF and RK is\nconnected to TK.");
            }
        }

        if (Symbols.DebugFeatures.Value && Symbols.DebugDma.Value)
        {
            Sama5SscDmadebug = this.Config<bool>("SAMA5_SSC_DMADEBUG")
                .Prompt("SSC DMA transfer debug")
                .Default(false)
                .Help("Enable special debug instrumentation analyze SSC DMA data transfers.\nThis logic is as non-invasive as possible:  It samples DMA\nregisters at key points in the data transfer and then dumps all of\nthe registers at the end of the transfer.");
        }

        if (Symbols.DebugI2sInfo.Value)
        {
            Sama5SscRegdebug = this.Config<bool>("SAMA5_SSC_REGDEBUG")
                .Prompt("SSC Register level debug")
                .Default(false)
                .Help("Output detailed register-level SSC device debug information.\nVery invasive! Requires also CONFIG_DEBUG_I2S_INFO.");
        }

        if (Symbols.DebugI2s.Value)
        {
            Sama5SscQdebug = this.Config<bool>("SAMA5_SSC_QDEBUG")
                .Prompt("SSC Queue debug")
                .Default(false)
                .Help("Enable instrumentation to debug audio buffer queue logic.");
        }

        if (Symbols.DebugI2s.Value)
        {
            Sama5SscDumpbuffers = this.Config<bool>("SAMA5_SSC_DUMPBUFFERS")
                .Prompt("Dump Buffers")
                .Default(false)
                .Help("Enable instrumentation to dump TX and RX buffers.");
        }
    }
}

internal sealed class Sama5HsmciDeviceDriverOptionsMenu : Menu
{
    public enum Hsmci0XdmacSelection { Xdmac0, Xdmac1 }
    public enum Hsmci1XdmacSelection { Xdmac0, Xdmac1 }
    public Choice<Hsmci0XdmacSelection> SelectedHsmci0XdmacSelection { get; private set; } = null!;
    public Choice<Hsmci1XdmacSelection> SelectedHsmci1XdmacSelection { get; private set; } = null!;
    public Config<bool> Sama5HsmciDma { get; private set; } = null!;
    public Config<bool> Sama5HsmciRdproof { get; private set; } = null!;
    public Config<bool> Sama5HsmciWrproof { get; private set; } = null!;
    public Config<bool> Sama5HsmciXfrdebug { get; private set; } = null!;
    public Config<bool> Sama5HsmciCmddebug { get; private set; } = null!;
    public Config<bool> Sama5HsmciRegdebug { get; private set; } = null!;

    internal Sama5HsmciDeviceDriverOptionsMenu() : base("HSMCI device driver options")
    {
        if (Symbols.Sama5Xdmac0.Value || Symbols.Sama5Xdmac1.Value)
        {
            if (Symbols.Sama5Hsmci0.Value)
            {
                SelectedHsmci0XdmacSelection = this.Choice<Hsmci0XdmacSelection>(choice =>
                {
                    choice.Prompt("HSMCI0 XDMAC Selection");
                    choice.Default(Hsmci0XdmacSelection.Xdmac0, when: static () => Symbols.Sama5Xdmac0.Value);
                    choice.Default(Hsmci0XdmacSelection.Xdmac1, when: static () => !Symbols.Sama5Xdmac0.Value && Symbols.Sama5Xdmac1.Value);

                    if (Symbols.Sama5Xdmac0.Value)
                    {
                        choice.Option(Hsmci0XdmacSelection.Xdmac0, "SAMA5_HSMCI0_XDMAC0", "XDMAC0 (always secure)");
                    }

                    if (Symbols.Sama5Xdmac1.Value)
                    {
                        choice.Option(Hsmci0XdmacSelection.Xdmac1, "SAMA5_HSMCI0_XDMAC1", "XDMAC1 (never secure)");
                    }
                });
            }

            if (Symbols.Sama5Hsmci1.Value)
            {
                SelectedHsmci1XdmacSelection = this.Choice<Hsmci1XdmacSelection>(choice =>
                {
                    choice.Prompt("HSMCI1 XDMAC Selection");
                    choice.Default(Hsmci1XdmacSelection.Xdmac0, when: static () => Symbols.Sama5Xdmac0.Value);
                    choice.Default(Hsmci1XdmacSelection.Xdmac1, when: static () => !Symbols.Sama5Xdmac0.Value && Symbols.Sama5Xdmac1.Value);

                    if (Symbols.Sama5Xdmac0.Value)
                    {
                        choice.Option(Hsmci1XdmacSelection.Xdmac0, "SAMA5_HSMCI1_XDMAC0", "XDMAC0 (always secure)");
                    }

                    if (Symbols.Sama5Xdmac1.Value)
                    {
                        choice.Option(Hsmci1XdmacSelection.Xdmac1, "SAMA5_HSMCI1_XDMAC1", "XDMAC1 (never secure)");
                    }
                });
            }
        }

        Sama5HsmciDma = this.Config<bool>("SAMA5_HSMCI_DMA")
            .Prompt("Support DMA data transfers")
            .Default(true)
            .Help("Support DMA data transfers.\nEnable SD card DMA data transfers.  This is marginally optional.\nFor most usages, SD accesses will cause data overruns if used without\nDMA.");
        if (Symbols.Sama5HsmciDma.Value)
        {
            Symbols.SdioDma.Value = true;
        }

        Sama5HsmciRdproof = this.Config<bool>("SAMA5_HSMCI_RDPROOF")
            .Prompt("Read Proof Enable")
            .Default(false)
            .Help("Enabling Read Proof allows to stop the HSMCI Clock during read\naccess if the internal FIFO is full. This will guarantee data\nintegrity, not bandwidth.");

        Sama5HsmciWrproof = this.Config<bool>("SAMA5_HSMCI_WRPROOF")
            .Prompt("Write Proof Enable")
            .Default(false)
            .Help("Enabling Write Proof allows to stop the HSMCI Clock during write\naccess if the internal FIFO is full. This will guarantee data\nintegrity, not bandwidth.");

        if (Symbols.DebugFsInfo.Value)
        {
            Sama5HsmciXfrdebug = this.Config<bool>("SAMA5_HSMCI_XFRDEBUG")
                .Prompt("HSMCI transfer debug")
                .Default(false)
                .Help("Enable special debug instrumentation analyze HSMCI data transfers.\nThis logic is as non-invasive as possible:  It samples HSMCI\nregisters at key points in the data transfer and then dumps all of\nthe registers at the end of the transfer.  If DEBUG_DMA is also\nenabled, then DMA register will be collected as well.  Requires also\nDEBUG_FS and CONFIG_DEBUG_INFO.");
        }

        if (Symbols.DebugFsInfo.Value)
        {
            Sama5HsmciCmddebug = this.Config<bool>("SAMA5_HSMCI_CMDDEBUG")
                .Prompt("HSMCI command debug")
                .Default(false)
                .Help("Enable special debug instrumentation analyze HSMCI commands. This\nlogic is as non-invasive as possible:  It samples HSMCI registers at\nkey points in the data transfer and then dumps all of the registers\nat the end of the transfer.  If DEBUG_DMA is also enabled, then DMA\nregister will be collected as well.  Requires also DEBUG_FS and\nCONFIG_DEBUG_INFO.");
        }

        if (Symbols.DebugMemcardInfo.Value)
        {
            Sama5HsmciRegdebug = this.Config<bool>("SAMA5_HSMCI_REGDEBUG")
                .Prompt("HSMCI Register level debug")
                .Default(false)
                .Help("Output detailed register-level HSCMI device debug information.\nVery invasive! Requires also CONFIG_DEBUG_MEMCARD_INFO.");
        }
    }
}

internal sealed class Sama5UsbHighSpeedDeviceControllerDriverDcdOptionsMenu : Menu
{
    public Config<bool> Sama5UdphsScattergather { get; private set; } = null!;
    public Config<int> Sama5UdphsNdtds { get; private set; } = null!;
    public Config<bool> Sama5UdphsPreallocate { get; private set; } = null!;
    public Config<bool> Sama5UdphsRegdebug { get; private set; } = null!;

    internal Sama5UsbHighSpeedDeviceControllerDriverDcdOptionsMenu() : base("USB High Speed Device Controller driver (DCD) options")
    {
        if (Symbols.Experimental.Value)
        {
            Sama5UdphsScattergather = this.Config<bool>("SAMA5_UDPHS_SCATTERGATHER")
                .Default(false)
                .Help("Scatter gather DMA is not yet supported");
        }

        Sama5UdphsNdtds = this.Config<int>("SAMA5_UDPHS_NDTDS")
            .Prompt("Number of UDPHS DMA transfer descriptors")
            .Default(8)
            .Help("DMA transfer descriptors are allocated in a pool at boot time.  This\nsetting provides the number of DMA transfer descriptors to be\nallocated.");

        Sama5UdphsPreallocate = this.Config<bool>("SAMA5_UDPHS_PREALLOCATE")
            .Prompt("Pre-allocate DMA transfer descriptors")
            .Default(true)
            .Help("If this option is selected then DMA transfer descriptors will be\npre-allocated in .bss.  Otherwise, the descriptors will be allocated\nat start-up time with kmm_malloc().  This might be important if a larger\nmemory pool is available after startup.");

        if (Symbols.DebugUsbInfo.Value)
        {
            Sama5UdphsRegdebug = this.Config<bool>("SAMA5_UDPHS_REGDEBUG")
                .Prompt("Enable low-level UDPHS register debug")
                .Default(false);
        }
    }
}

internal sealed class Sama5UsbHighSpeedHostControllerDriverHcdOptionsMenu : Menu
{
    public Config<bool> Sama5Ohci { get; private set; } = null!;
    public Config<int> Sama5OhciNeds { get; private set; } = null!;
    public Config<int> Sama5OhciNtds { get; private set; } = null!;
    public Config<int> Sama5OhciTdbuffers { get; private set; } = null!;
    public Config<int> Sama5OhciTdbufsize { get; private set; } = null!;
    public Config<bool> Sama5OhciRegdebug { get; private set; } = null!;
    public Config<bool> Sama5Ehci { get; private set; } = null!;
    public Config<int> Sama5EhciNqhs { get; private set; } = null!;
    public Config<int> Sama5EhciNqtds { get; private set; } = null!;
    public Config<int> Sama5EhciBufsize { get; private set; } = null!;
    public Config<bool> Sama5EhciPreallocate { get; private set; } = null!;
    public Config<bool> Sama5EhciRegdebug { get; private set; } = null!;
    public Config<bool> Sama5UhphsRhport1 { get; private set; } = null!;
    public Config<bool> Sama5UhphsRhport2 { get; private set; } = null!;
    public Config<bool> Sama5UhphsRhport3 { get; private set; } = null!;

    internal Sama5UsbHighSpeedHostControllerDriverHcdOptionsMenu() : base("USB High Speed Host Controller driver (HCD) options")
    {
        Sama5Ohci = this.Config<bool>("SAMA5_OHCI")
            .Prompt("Full/low speed OHCI support")
            .Default(false)
            .Help("Build support for the SAMA5 USB full speed Open Host Controller\nInterface (OHCI).");
        if (Symbols.Sama5Ohci.Value)
        {
            Symbols.Usbhost.Value = true;
            Symbols.UsbhostHaveAsynch.Value = true;
            Symbols.UsbhostWaiter.Value = true;
        }

        if (Sama5Ohci.Value)
        {
            Sama5OhciNeds = this.Config<int>("SAMA5_OHCI_NEDS")
                .Prompt("Number of endpoint descriptors")
                .Default(6);

            Sama5OhciNtds = this.Config<int>("SAMA5_OHCI_NTDS")
                .Prompt("Number of transfer descriptors")
                .Default(9);

            Sama5OhciTdbuffers = this.Config<int>("SAMA5_OHCI_TDBUFFERS")
                .Prompt("Number of transfer descriptor buffers")
                .Default(6);

            Sama5OhciTdbufsize = this.Config<int>("SAMA5_OHCI_TDBUFSIZE")
                .Prompt("Size of one transfer descriptor buffer")
                .Default(128)
                .Help("The size of one transfer descriptor (TD) buffer in bytes.  The TD\nbuffer size must be an even number of 32-bit words");

            if (Symbols.DebugUsbInfo.Value)
            {
                Sama5OhciRegdebug = this.Config<bool>("SAMA5_OHCI_REGDEBUG")
                    .Prompt("Enable low-level OHCI register debug")
                    .Default(false);
            }
        }

        Sama5Ehci = this.Config<bool>("SAMA5_EHCI")
            .Prompt("High speed EHCI support")
            .Default(false)
            .Help("Build support for the SAMA5 USB high speed Enhanced Host Controller\nInterface (EHCI).  If low/full speed is needed too, then you must\nalso enable the OHCI controller.");
        if (Symbols.Sama5Ehci.Value)
        {
            Symbols.Usbhost.Value = true;
            Symbols.UsbhostHaveAsynch.Value = true;
            Symbols.UsbhostWaiter.Value = true;
        }

        if (Sama5Ehci.Value)
        {
            Sama5EhciNqhs = this.Config<int>("SAMA5_EHCI_NQHS")
                .Prompt("Number of Queue Head (QH) structures")
                .Default(4)
                .Help("Configurable number of Queue Head (QH) structures.  The default is\none per Root hub port plus one for EP0 (4).");

            Sama5EhciNqtds = this.Config<int>("SAMA5_EHCI_NQTDS")
                .Prompt("Number of Queue Element Transfer Descriptor (qTDs)")
                .Default(6)
                .Help("Configurable number of Queue Element Transfer Descriptor (qTDs).\nThe default is one per root hub plus three from EP0 (6).");

            Sama5EhciBufsize = this.Config<int>("SAMA5_EHCI_BUFSIZE")
                .Prompt("Size of one request/descriptor buffer")
                .Default(128)
                .Help("The size of one request/descriptor buffer in bytes.  The TD buffe\nsize must be an even number of 32-bit words and must be large enough\nto hangle the largest transfer via a SETUP request.");

            Sama5EhciPreallocate = this.Config<bool>("SAMA5_EHCI_PREALLOCATE")
                .Prompt("Preallocate descriptor pool")
                .Default(true)
                .Help("Select this option to pre-allocate EHCI queue and descriptor\nstructure pools in .bss.  Otherwise, these pools will be\ndynamically allocated using kmm_memalign().");

            if (Symbols.DebugUsbInfo.Value)
            {
                Sama5EhciRegdebug = this.Config<bool>("SAMA5_EHCI_REGDEBUG")
                    .Prompt("Enable low-level EHCI register debug")
                    .Default(false);
            }
        }

        if (Sama5Ohci.Value || Sama5Ehci.Value)
        {
            if ((RuleValue)(!Symbols.Sama5Udphs.Value) | Symbols.Sama5UsbDrp.Raw)
            {
                Sama5UhphsRhport1 = this.Config<bool>("SAMA5_UHPHS_RHPORT1")
                    .Prompt("Use Port A")
                    .Default(true);
            }

            Sama5UhphsRhport2 = this.Config<bool>("SAMA5_UHPHS_RHPORT2")
                .Prompt("Use Port B")
                .Default(true);

            Sama5UhphsRhport3 = this.Config<bool>("SAMA5_UHPHS_RHPORT3")
                .Prompt("Use Port C")
                .Default(true);
        }
    }
}

internal sealed class Sama5AdcConfigurationMenu : Menu
{
    public Config<bool> Sama5AdcHaveChan { get; private set; } = null!;
    public Sama5AdcChannelSelectionMenu AdcChannelSelection { get; private set; } = null!;
    public Config<bool> Sama5AdcDma { get; private set; } = null!;
    public Config<int> Sama5AdcDmasamples { get; private set; } = null!;
    public Config<bool> Sama5AdcAutocalib { get; private set; } = null!;
    public Config<bool> Sama5AdcSequencer { get; private set; } = null!;
    public Config<bool> Sama5AdcAnarch { get; private set; } = null!;
    public Sama5ChannelGainMenu ChannelGain { get; private set; } = null!;
    public Sama5ChannelOffsetsMenu ChannelOffsets { get; private set; } = null!;
    public Sama5ChannelDifferentialModeMenu ChannelDifferentialMode { get; private set; } = null!;
    public Config<int> Sama5AdcGain { get; private set; } = null!;
    public Config<bool> Sama5AdcOffset { get; private set; } = null!;
    public Config<bool> Sama5AdcDiffmode { get; private set; } = null!;
    public Sama5AdcTriggerSelectionMenu AdcTriggerSelection { get; private set; } = null!;
    public Config<bool> Sama5AdcRegdebug { get; private set; } = null!;

    internal Sama5AdcConfigurationMenu() : base("ADC configuration")
    {
        Sama5AdcHaveChan = this.Config<bool>("SAMA5_ADC_HAVE_CHAN")
            .Default(false);

        AdcChannelSelection = this.Add(new Sama5AdcChannelSelectionMenu());

        if (Sama5AdcHaveChan.Value)
        {
            if (Symbols.Sama5Dmac1.Value || Symbols.Sama5Xdmac0.Value || Symbols.Sama5Xdmac1.Value)
            {
                Sama5AdcDma = this.Config<bool>("SAMA5_ADC_DMA")
                    .Prompt("DMA Support")
                    .Default(false)
                    .Help("Enable DMA transfers of converted data.  This option is only\nuseful if you have numerous DMA channels enabled.  The end result\nis that there will be one DMA interrupt per conversion sequence vs.\none interrupt per conversion.");
            }

            if (Sama5AdcDma.Value)
            {
                Sama5AdcDmasamples = this.Config<int>("SAMA5_ADC_DMASAMPLES")
                    .Prompt("Number of DMA samples")
                    .Default(2)
                    .Help("If DMA is enabled, then this will specify the number of sample to\ncollect before the DMA completes.  This is actually the number of\ntriggers; the number of collected samples will be this value times\nthe number of channels that are enabled.  You should also enable the\nsequencer if you are DMAing multiple channels.\n\nA value of \"1\" would DMA one set of samples.  That is not advised.\nIn that case the processing and data transfer overhead would be\ngreater than if DMA were disabled.  A value of 2 or more should be\nselected.\n\nThe DMA logic uses ping-pong buffers, so the total buffering\nrequirement will be\n\n        2 Buffers * Number_of_ADC_Channels * SAMA5_ADC_DMASAMPLES * sizeof(uint16_t)\n\nSo, for example, if you had 8 ADC channels and 8 triggers per DMA\ntransfer, then the total DMA buffering requirement would be:\n\n        2 * 8 * 8 * 2 = 256 bytes.");
            }

            if (Symbols.ArchChipSama5d3.Value)
            {
                Sama5AdcAutocalib = this.Config<bool>("SAMA5_ADC_AUTOCALIB")
                    .Prompt("ADC auto-calibration")
                    .Default(false)
                    .Help("Perform ADC auto-calibration during the ADC initialization sequence");
            }

            Sama5AdcSequencer = this.Config<bool>("SAMA5_ADC_SEQUENCER")
                .Prompt("ADC sequencer")
                .Default(false)
                .Help("Enable the sequencer to perform ADC conversions.  Recommended if you\nenable several ADC channels.");

            Sama5AdcAnarch = this.Config<bool>("SAMA5_ADC_ANARCH")
                .Prompt("Analog changes")
                .Default(false)
                .Help("This option allows you to select different gain, offset, and single\nvs. differential modes for each channel, depending on ARCH.");

            if (Sama5AdcAnarch.Value)
            {
                if (Symbols.ArchChipSama5d.Raw)
                {
                    ChannelGain = this.Add(new Sama5ChannelGainMenu());
                }

                if (Symbols.ArchChipSama5d3.Value)
                {
                    ChannelOffsets = this.Add(new Sama5ChannelOffsetsMenu());
                }

                if (Symbols.ArchChipSama5d2.Value || Symbols.ArchChipSama5d3.Value)
                {
                    ChannelDifferentialMode = this.Add(new Sama5ChannelDifferentialModeMenu());
                }
            }

            if (!Sama5AdcAnarch.Value)
            {
                if (Symbols.ArchChipSama5d3.Value)
                {
                    Sama5AdcGain = this.Config<int>("SAMA5_ADC_GAIN")
                        .Prompt("Analog gain")
                        .Default(1)
                        .Range(static () => RuleValue.From("0"), static () => RuleValue.From("3"))
                        .Help("Valid gain settings are {0, 1, 2, 3} which may be interpreted as\neither {1, 1, 2, 4} if the channels are configured for single ended\nmode or as {0.5, 1, 2, 2} if the channels are configured for\ndifferential mode. Applies to all channels.");
                }

                if (Symbols.ArchChipSama5d3.Value)
                {
                    Sama5AdcOffset = this.Config<bool>("SAMA5_ADC_OFFSET")
                        .Prompt("Offset")
                        .Default(false)
                        .Help("Center the analog signal on Vrefin/2 before the gain scaling for\nall channels.");
                }

                Sama5AdcDiffmode = this.Config<bool>("SAMA5_ADC_DIFFMODE")
                    .Prompt("Differential mode")
                    .Default(false)
                    .Help("Selects differential (vs. single-ended mode) for all channels.");
            }

            AdcTriggerSelection = this.Add(new Sama5AdcTriggerSelectionMenu());
        }

        if (Symbols.DebugAnalogInfo.Value)
        {
            Sama5AdcRegdebug = this.Config<bool>("SAMA5_ADC_REGDEBUG")
                .Prompt("Enable register-level ADC/touchscreen debug")
                .Default(false)
                .Help("Enable very low register-level debug output.");
        }
    }
}

internal sealed class Sama5TouchscreenConfigurationMenu : Menu
{
    public enum TouchscreenInterface { Value4wire, Value4wirenpm, Value5wire }
    public Config<bool> Sama5Tsd { get; private set; } = null!;
    public Choice<TouchscreenInterface> SelectedTouchscreenInterface { get; private set; } = null!;
    public Config<bool> Sama5TsdSwapxy { get; private set; } = null!;
    public Config<int> Sama5TsdThreshx { get; private set; } = null!;
    public Config<int> Sama5TsdThreshy { get; private set; } = null!;
    public Config<int> SamaTsdRxp { get; private set; } = null!;
    public Config<int> Sama5TsdNpollwaiters { get; private set; } = null!;
    public Config<bool> Sama5TsdAutocalib { get; private set; } = null!;

    internal Sama5TouchscreenConfigurationMenu() : base("Touchscreen configuration")
    {
        Sama5Tsd = this.Config<bool>("SAMA5_TSD")
            .Prompt("Touchscreen support")
            .Default(false)
            .Help("Configure the ADC to support a touchscreen");
        if (Symbols.Sama5Tsd.Value)
        {
            Symbols.Input.Value = true;
        }

        if (Sama5Tsd.Value)
        {
            SelectedTouchscreenInterface = this.Choice<TouchscreenInterface>(choice =>
            {
                choice.Prompt("Touchscreen interface");
                choice.Default(TouchscreenInterface.Value4wire);
                choice.Help("Select the type of physical interface to the touchscreen");

                choice.Option(TouchscreenInterface.Value4wire, "SAMA5_TSD_4WIRE", "4-wire interface (with pressure)");

                choice.Option(TouchscreenInterface.Value4wirenpm, "SAMA5_TSD_4WIRENPM", "4-wire interface (without pressure)");

                choice.Option(TouchscreenInterface.Value5wire, "SAMA5_TSD_5WIRE", "5-wire interface");
            });

            Sama5TsdSwapxy = this.Config<bool>("SAMA5_TSD_SWAPXY")
                .Prompt("Swap X/Y")
                .Default(false)
                .Help("Reverse the meaning of X and Y to handle different LCD orientations.");

            Sama5TsdThreshx = this.Config<int>("SAMA5_TSD_THRESHX")
                .Prompt("X threshold")
                .Default(12)
                .Help("New touch positions will only be reported when the X or Y data\nchanges by these thresholds. This trades reduces data rate for some\nloss in dragging accuracy.  For 12-bit values so the raw ranges are\n0-4095. So for example, if your display is 320x240, then THRESHX=13\nand THRESHY=17 would correspond to one pixel.  Default: 12");

            Sama5TsdThreshy = this.Config<int>("SAMA5_TSD_THRESHY")
                .Prompt("Y threshold")
                .Default(12)
                .Help("New touch positions will only be reported when the X or Y data\nchanges by these thresholds. This trades reduces data rate for some\nloss in dragging accuracy.  For 12-bit values so the raw ranges are\n0-4095. So for example, if your display is 320x240, then THRESHX=13\nand THRESHY=17 would correspond to one pixel.  Default: 12");

            if (SelectedTouchscreenInterface.Is(TouchscreenInterface.Value4wire))
            {
                SamaTsdRxp = this.Config<int>("SAMA_TSD_RXP")
                    .Prompt("X-panel resistance")
                    .Default(6)
                    .Help("The method to measure the pressure (Rp) applied to the touchscreen is\nbased on the known resistance of the X-Panel resistance (Rxp).");
            }

            Sama5TsdNpollwaiters = this.Config<int>("SAMA5_TSD_NPOLLWAITERS")
                .Prompt("Number poll waiters")
                .Default(4)
                .Help("Maximum number of threads that can be waiting on poll()");

            Sama5TsdAutocalib = this.Config<bool>("SAMA5_TSD_AUTOCALIB")
                .Prompt("TSD auto-calibration")
                .Default(true)
                .Help("Perform TSD auto-calibration during the TSD initialization sequence");
        }
    }
}

internal sealed class Sama5TimerCounterConfigurationMenu : Menu
{
    public Config<bool> Sama5Tc0Clk0 { get; private set; } = null!;
    public Config<bool> Sama5Tc0Tioa0 { get; private set; } = null!;
    public Config<bool> Sama5Tc0Tiob0 { get; private set; } = null!;
    public Config<bool> Sama5Tc0Clk1 { get; private set; } = null!;
    public Config<bool> Sama5Tc0Tioa1 { get; private set; } = null!;
    public Config<bool> Sama5Tc0Tiob1 { get; private set; } = null!;
    public Config<bool> Sama5Tc0Clk2 { get; private set; } = null!;
    public Config<bool> Sama5Tc0Tioa2 { get; private set; } = null!;
    public Config<bool> Sama5Tc0Tiob2 { get; private set; } = null!;
    public Config<bool> Sama5Tc1Clk3 { get; private set; } = null!;
    public Config<bool> Sama5Tc1Tioa3 { get; private set; } = null!;
    public Config<bool> Sama5Tc1Tiob3 { get; private set; } = null!;
    public Config<bool> Sama5Tc1Clk4 { get; private set; } = null!;
    public Config<bool> Sama5Tc1Tioa4 { get; private set; } = null!;
    public Config<bool> Sama5Tc1Tiob4 { get; private set; } = null!;
    public Config<bool> Sama5Tc1Clk5 { get; private set; } = null!;
    public Config<bool> Sama5Tc1Tioa5 { get; private set; } = null!;
    public Config<bool> Sama5Tc1Tiob5 { get; private set; } = null!;
    public Config<bool> Sama5Tc2Clk6 { get; private set; } = null!;
    public Config<bool> Sama5Tc2Tioa6 { get; private set; } = null!;
    public Config<bool> Sama5Tc2Tiob6 { get; private set; } = null!;
    public Config<bool> Sama5Tc2Clk7 { get; private set; } = null!;
    public Config<bool> Sama5Tc2Tioa7 { get; private set; } = null!;
    public Config<bool> Sama5Tc2Tiob7 { get; private set; } = null!;
    public Config<bool> Sama5Tc2Clk8 { get; private set; } = null!;
    public Config<bool> Sama5Tc2Tioa8 { get; private set; } = null!;
    public Config<bool> Sama5Tc2Tiob8 { get; private set; } = null!;
    public Config<bool> Sama5Oneshot { get; private set; } = null!;
    public Config<bool> Sama5Freerun { get; private set; } = null!;
    public Config<int> Sama5TicklessOneshot { get; private set; } = null!;
    public Config<int> Sama5TicklessFreerun { get; private set; } = null!;
    public Config<bool> Sama5TcDebug { get; private set; } = null!;
    public Config<bool> Sama5TcRegdebug { get; private set; } = null!;

    internal Sama5TimerCounterConfigurationMenu() : base("Timer/counter Configuration")
    {
        if (Symbols.Sama5Tc0.Value)
        {
            Sama5Tc0Clk0 = this.Config<bool>("SAMA5_TC0_CLK0")
                .Prompt("Enable TC0 channel 0 clock input pin")
                .Default(false);

            Sama5Tc0Tioa0 = this.Config<bool>("SAMA5_TC0_TIOA0")
                .Prompt("Enable TC0 channel 0 output A")
                .Default(false);

            Sama5Tc0Tiob0 = this.Config<bool>("SAMA5_TC0_TIOB0")
                .Prompt("Enable TC0 channel 0 output B")
                .Default(false);

            Sama5Tc0Clk1 = this.Config<bool>("SAMA5_TC0_CLK1")
                .Prompt("Enable TC0 channel 1 clock input pin")
                .Default(false);

            Sama5Tc0Tioa1 = this.Config<bool>("SAMA5_TC0_TIOA1")
                .Prompt("Enable TC0 channel 1 output A")
                .Default(false);

            Sama5Tc0Tiob1 = this.Config<bool>("SAMA5_TC0_TIOB1")
                .Prompt("Enable TC0 channel 1 output B")
                .Default(false);

            Sama5Tc0Clk2 = this.Config<bool>("SAMA5_TC0_CLK2")
                .Prompt("Enable TC0 channel 2 clock input pin")
                .Default(false);

            Sama5Tc0Tioa2 = this.Config<bool>("SAMA5_TC0_TIOA2")
                .Prompt("Enable TC0 channel 2 output A")
                .Default(false);

            Sama5Tc0Tiob2 = this.Config<bool>("SAMA5_TC0_TIOB2")
                .Prompt("Enable TC0 channel 2 output B")
                .Default(false);
        }

        if (Symbols.Sama5Tc1.Value)
        {
            Sama5Tc1Clk3 = this.Config<bool>("SAMA5_TC1_CLK3")
                .Prompt("Enable TC1 channel 3 clock input pin")
                .Default(false);

            Sama5Tc1Tioa3 = this.Config<bool>("SAMA5_TC1_TIOA3")
                .Prompt("Enable TC1 channel 3 output A")
                .Default(false);

            Sama5Tc1Tiob3 = this.Config<bool>("SAMA5_TC1_TIOB3")
                .Prompt("Enable TC1 channel 3 output B")
                .Default(false);

            Sama5Tc1Clk4 = this.Config<bool>("SAMA5_TC1_CLK4")
                .Prompt("Enable TC1 channel 4 clock input pin")
                .Default(false);

            Sama5Tc1Tioa4 = this.Config<bool>("SAMA5_TC1_TIOA4")
                .Prompt("Enable TC1 channel 4 output A")
                .Default(false);

            Sama5Tc1Tiob4 = this.Config<bool>("SAMA5_TC1_TIOB4")
                .Prompt("Enable TC1 channel 4 output B")
                .Default(false);

            Sama5Tc1Clk5 = this.Config<bool>("SAMA5_TC1_CLK5")
                .Prompt("Enable TC1 channel 5 clock input pin")
                .Default(false);

            Sama5Tc1Tioa5 = this.Config<bool>("SAMA5_TC1_TIOA5")
                .Prompt("Enable TC1 channel 5 output A")
                .Default(false);

            Sama5Tc1Tiob5 = this.Config<bool>("SAMA5_TC1_TIOB5")
                .Prompt("Enable TC1 channel 5 output B")
                .Default(false);
        }

        if (Symbols.Sama5Tc2.Value)
        {
            Sama5Tc2Clk6 = this.Config<bool>("SAMA5_TC2_CLK6")
                .Prompt("Enable TC2 channel 6 clock input pin")
                .Default(false);

            Sama5Tc2Tioa6 = this.Config<bool>("SAMA5_TC2_TIOA6")
                .Prompt("Enable TC2 channel 6 output A")
                .Default(false);

            Sama5Tc2Tiob6 = this.Config<bool>("SAMA5_TC2_TIOB6")
                .Prompt("Enable TC2 channel 6 output B")
                .Default(false);

            Sama5Tc2Clk7 = this.Config<bool>("SAMA5_TC2_CLK7")
                .Prompt("Enable TC2 channel 7 clock input pin")
                .Default(false);

            Sama5Tc2Tioa7 = this.Config<bool>("SAMA5_TC2_TIOA7")
                .Prompt("Enable TC2 channel 7 output A")
                .Default(false);

            Sama5Tc2Tiob7 = this.Config<bool>("SAMA5_TC2_TIOB7")
                .Prompt("Enable TC2 channel 7 output B")
                .Default(false);

            Sama5Tc2Clk8 = this.Config<bool>("SAMA5_TC2_CLK8")
                .Prompt("Enable TC2 channel 8 clock input pin")
                .Default(false);

            Sama5Tc2Tioa8 = this.Config<bool>("SAMA5_TC2_TIOA8")
                .Prompt("Enable TC2 channel 8 output A")
                .Default(false);

            Sama5Tc2Tiob8 = this.Config<bool>("SAMA5_TC2_TIOB8")
                .Prompt("Enable TC2 channel 8 output B")
                .Default(false);
        }

        Sama5Oneshot = this.Config<bool>("SAMA5_ONESHOT")
            .Prompt("TC one-shot wrapper")
            .Default(static () => Symbols.SchedTickless.Value)
            .Help("Enable a wrapper around the low level timer/counter functions to\nsupport one-shot timer.");

        Sama5Freerun = this.Config<bool>("SAMA5_FREERUN")
            .Prompt("TC free-running wrapper")
            .Default(static () => Symbols.SchedTickless.Value)
            .Help("Enable a wrapper around the low level timer/counter functions to\nsupport a free-running timer.");

        if (Symbols.SchedTickless.Value)
        {
            Sama5TicklessOneshot = this.Config<int>("SAMA5_TICKLESS_ONESHOT")
                .Prompt("Tickless one-shot timer channel")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("8"))
                .Help("If the Tickless OS feature is enabled, the one clock must be\nassigned to provided the one-shot timer needed by the OS.");

            Sama5TicklessFreerun = this.Config<int>("SAMA5_TICKLESS_FREERUN")
                .Prompt("Tickless free-running timer channel")
                .Default(1)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("8"))
                .Help("If the Tickless OS feature is enabled, the one clock must be\nassigned to provided the free-running timer needed by the OS.");
        }

        if (Symbols.DebugFeatures.Value)
        {
            Sama5TcDebug = this.Config<bool>("SAMA5_TC_DEBUG")
                .Prompt("TC debug")
                .Default(false)
                .Help("Output high level Timer/Counter device debug information.\nRequires also CONFIG_DEBUG_FEATURES.  If this option AND CONFIG_DEBUG_INFO are\nenabled, then the system will be overwhelmed the timer debug\noutput.  If CONFIG_DEBUG_INFO is disabled, then debug output will\nonly indicate if/when timer-related errors occur.  This\nlatter mode is completely usable.");
        }

        if (Symbols.DebugTimerInfo.Value)
        {
            Sama5TcRegdebug = this.Config<bool>("SAMA5_TC_REGDEBUG")
                .Prompt("TC register level debug")
                .Default(false)
                .Help("Output detailed register-level Timer/Counter device debug\ninformation. Very invasive! Requires also CONFIG_DEBUG_TIMER_INFO.");
        }
    }
}

internal sealed class Sama5PwmConfigurationMenu : Menu
{
    public enum PwmChannel0ClockSource { Mck, Clka, Clkb }
    public enum PwmChannel1ClockSource { Mck, Clka, Clkb }
    public enum PwmChannel2ClockSource { Mck, Clka, Clkb }
    public enum PwmChannel3ClockSource { Mck, Clka, Clkb }
    public Config<bool> Sama5PwmClka { get; private set; } = null!;
    public Config<int> Sama5PwmClkaFrequency { get; private set; } = null!;
    public Config<bool> Sama5PwmClkb { get; private set; } = null!;
    public Config<int> Sama5PwmClkbFrequency { get; private set; } = null!;
    public Config<bool> Sama5PwmChan0 { get; private set; } = null!;
    public Choice<PwmChannel0ClockSource> SelectedPwmChannel0ClockSource { get; private set; } = null!;
    public Config<int> Sama5PwmChan0Mckdiv { get; private set; } = null!;
    public Config<bool> Sama5PwmChan0Outputh { get; private set; } = null!;
    public Config<bool> Sama5PwmChan0Outputl { get; private set; } = null!;
    public Config<bool> Sama5PwmChan0Faultinput { get; private set; } = null!;
    public Config<bool> Sama5PwmChan1 { get; private set; } = null!;
    public Choice<PwmChannel1ClockSource> SelectedPwmChannel1ClockSource { get; private set; } = null!;
    public Config<int> Sama5PwmChan1Mckdiv { get; private set; } = null!;
    public Config<bool> Sama5PwmChan1Outputh { get; private set; } = null!;
    public Config<bool> Sama5PwmChan1Outputl { get; private set; } = null!;
    public Config<bool> Sama5PwmChan1Faultinput { get; private set; } = null!;
    public Config<bool> Sama5PwmChan2 { get; private set; } = null!;
    public Choice<PwmChannel2ClockSource> SelectedPwmChannel2ClockSource { get; private set; } = null!;
    public Config<int> Sama5PwmChan2Mckdiv { get; private set; } = null!;
    public Config<bool> Sama5PwmChan2Outputh { get; private set; } = null!;
    public Config<bool> Sama5PwmChan2Outputl { get; private set; } = null!;
    public Config<bool> Sama5PwmChan2Faultinput { get; private set; } = null!;
    public Config<bool> Sama5PwmChan3 { get; private set; } = null!;
    public Choice<PwmChannel3ClockSource> SelectedPwmChannel3ClockSource { get; private set; } = null!;
    public Config<int> Sama5PwmChan3Mckdiv { get; private set; } = null!;
    public Config<bool> Sama5PwmChan3Outputh { get; private set; } = null!;
    public Config<bool> Sama5PwmChan3Outputl { get; private set; } = null!;
    public Config<bool> Sama5PwmChan3Faultinput { get; private set; } = null!;
    public Config<bool> Sama5PwmRegdebug { get; private set; } = null!;

    internal Sama5PwmConfigurationMenu() : base("PWM configuration")
    {
        Sama5PwmClka = this.Config<bool>("SAMA5_PWM_CLKA")
            .Prompt("Enable PWM CLKA")
            .Default(false)
            .Help("Enable the PWM CLKA source.");

        if (Sama5PwmClka.Value)
        {
            Sama5PwmClkaFrequency = this.Config<int>("SAMA5_PWM_CLKA_FREQUENCY")
                .Prompt("CLKA frequency")
                .Default(1000)
                .Help("If the CLKA source is enabled, then you must also provide the\nfrequency of the CLKA.  This frequency will be derived from MCK\nusing a prescaler and divider.  Therefore, a wide range of\nfrequencies are possible.");
        }

        Sama5PwmClkb = this.Config<bool>("SAMA5_PWM_CLKB")
            .Prompt("Enable PWM CLKB")
            .Default(false)
            .Help("Enable the PWM CLKB source.");

        if (Sama5PwmClkb.Value)
        {
            Sama5PwmClkbFrequency = this.Config<int>("SAMA5_PWM_CLKB_FREQUENCY")
                .Prompt("CLKB frequency")
                .Default(1000)
                .Help("If the CLKB source is enabled, then you must also provide the\nfrequency of the CLKB.  This frequency will be derived from MCK\nusing a prescaler and divider.  Therefore, a wide range of\nfrequencies are possible.");
        }

        Sama5PwmChan0 = this.Config<bool>("SAMA5_PWM_CHAN0")
            .Prompt("Enable PWM channel 0")
            .Default(false);

        if (Sama5PwmChan0.Value)
        {
            SelectedPwmChannel0ClockSource = this.Choice<PwmChannel0ClockSource>(choice =>
            {
                choice.Prompt("PWM channel 0 clock source");
                choice.Default(PwmChannel0ClockSource.Mck);

                choice.Option(PwmChannel0ClockSource.Mck, "SAMA5_PWM_CHAN0_MCK", "MCK (divided)");

                if (Sama5PwmClka.Value)
                {
                    choice.Option(PwmChannel0ClockSource.Clka, "SAMA5_PWM_CHAN0_CLKA", "CLKA");
                }

                if (Sama5PwmClkb.Value)
                {
                    choice.Option(PwmChannel0ClockSource.Clkb, "SAMA5_PWM_CHAN0_CLKB", "CLKB");
                }
            });

            if (SelectedPwmChannel0ClockSource.Is(PwmChannel0ClockSource.Mck))
            {
                Sama5PwmChan0Mckdiv = this.Config<int>("SAMA5_PWM_CHAN0_MCKDIV")
                    .Prompt("MCK divider")
                    .Default(1)
                    .Help("If source clock for the PWM channel is the MCK, then you must also\nspecify the MCK divider to use with the MCK.  The only valid options\nare 1, 2, 4, 8, 16, 32, 64, 128, 256, 512, and 1024.  Other\nselections will cause compile time errors.");
            }

            Sama5PwmChan0Outputh = this.Config<bool>("SAMA5_PWM_CHAN0_OUTPUTH")
                .Prompt("Configure OUTPUT H pin")
                .Default(true);

            Sama5PwmChan0Outputl = this.Config<bool>("SAMA5_PWM_CHAN0_OUTPUTL")
                .Prompt("Configure OUTPUT L pin")
                .Default(false);

            Sama5PwmChan0Faultinput = this.Config<bool>("SAMA5_PWM_CHAN0_FAULTINPUT")
                .Prompt("Configure Fault Input pin")
                .Default(false);
        }

        Sama5PwmChan1 = this.Config<bool>("SAMA5_PWM_CHAN1")
            .Prompt("Enable PWM channel 1")
            .Default(false);

        if (Sama5PwmChan1.Value)
        {
            SelectedPwmChannel1ClockSource = this.Choice<PwmChannel1ClockSource>(choice =>
            {
                choice.Prompt("PWM channel 1 clock source");
                choice.Default(PwmChannel1ClockSource.Mck);

                choice.Option(PwmChannel1ClockSource.Mck, "SAMA5_PWM_CHAN1_MCK", "MCK (divided)");

                if (Sama5PwmClka.Value)
                {
                    choice.Option(PwmChannel1ClockSource.Clka, "SAMA5_PWM_CHAN1_CLKA", "CLKA");
                }

                if (Sama5PwmClkb.Value)
                {
                    choice.Option(PwmChannel1ClockSource.Clkb, "SAMA5_PWM_CHAN1_CLKB", "CLKB");
                }
            });

            if (SelectedPwmChannel1ClockSource.Is(PwmChannel1ClockSource.Mck))
            {
                Sama5PwmChan1Mckdiv = this.Config<int>("SAMA5_PWM_CHAN1_MCKDIV")
                    .Prompt("MCK divider")
                    .Default(1)
                    .Help("If source clock for the PWM channel is the MCK, then you must also\nspecify the MCK divider to use with the MCK.  The only valid options\nare 1, 2, 4, 8, 16, 32, 64, 128, 256, 512, and 1024.  Other\nselections will cause compile time errors.");
            }

            Sama5PwmChan1Outputh = this.Config<bool>("SAMA5_PWM_CHAN1_OUTPUTH")
                .Prompt("Configure OUTPUT H pin")
                .Default(true);

            Sama5PwmChan1Outputl = this.Config<bool>("SAMA5_PWM_CHAN1_OUTPUTL")
                .Prompt("Configure OUTPUT L pin")
                .Default(false);

            Sama5PwmChan1Faultinput = this.Config<bool>("SAMA5_PWM_CHAN1_FAULTINPUT")
                .Prompt("Configure Fault Input pin")
                .Default(false);
        }

        Sama5PwmChan2 = this.Config<bool>("SAMA5_PWM_CHAN2")
            .Prompt("Enable PWM channel 2")
            .Default(false);

        if (Sama5PwmChan2.Value)
        {
            SelectedPwmChannel2ClockSource = this.Choice<PwmChannel2ClockSource>(choice =>
            {
                choice.Prompt("PWM channel 2 clock source");
                choice.Default(PwmChannel2ClockSource.Mck);

                choice.Option(PwmChannel2ClockSource.Mck, "SAMA5_PWM_CHAN2_MCK", "MCK (divided)");

                if (Sama5PwmClka.Value)
                {
                    choice.Option(PwmChannel2ClockSource.Clka, "SAMA5_PWM_CHAN2_CLKA", "CLKA");
                }

                if (Sama5PwmClkb.Value)
                {
                    choice.Option(PwmChannel2ClockSource.Clkb, "SAMA5_PWM_CHAN2_CLKB", "CLKB");
                }
            });

            if (SelectedPwmChannel2ClockSource.Is(PwmChannel2ClockSource.Mck))
            {
                Sama5PwmChan2Mckdiv = this.Config<int>("SAMA5_PWM_CHAN2_MCKDIV")
                    .Prompt("MCK divider")
                    .Default(1)
                    .Help("If source clock for the PWM channel is the MCK, then you must also\nspecify the MCK divider to use with the MCK.  The only valid options\nare 1, 2, 4, 8, 16, 32, 64, 128, 256, 512, and 1024.  Other\nselections will cause compile time errors.");
            }

            Sama5PwmChan2Outputh = this.Config<bool>("SAMA5_PWM_CHAN2_OUTPUTH")
                .Prompt("Configure OUTPUT H pin")
                .Default(true);

            Sama5PwmChan2Outputl = this.Config<bool>("SAMA5_PWM_CHAN2_OUTPUTL")
                .Prompt("Configure OUTPUT L pin")
                .Default(false);

            Sama5PwmChan2Faultinput = this.Config<bool>("SAMA5_PWM_CHAN2_FAULTINPUT")
                .Prompt("Configure Fault Input pin")
                .Default(false);
        }

        Sama5PwmChan3 = this.Config<bool>("SAMA5_PWM_CHAN3")
            .Prompt("Enable PWM channel 3")
            .Default(false);

        if (Sama5PwmChan3.Value)
        {
            SelectedPwmChannel3ClockSource = this.Choice<PwmChannel3ClockSource>(choice =>
            {
                choice.Prompt("PWM channel 3 clock source");
                choice.Default(PwmChannel3ClockSource.Mck);

                choice.Option(PwmChannel3ClockSource.Mck, "SAMA5_PWM_CHAN3_MCK", "MCK (divided)");

                if (Sama5PwmClka.Value)
                {
                    choice.Option(PwmChannel3ClockSource.Clka, "SAMA5_PWM_CHAN3_CLKA", "CLKA");
                }

                if (Sama5PwmClkb.Value)
                {
                    choice.Option(PwmChannel3ClockSource.Clkb, "SAMA5_PWM_CHAN3_CLKB", "CLKB");
                }
            });

            if (SelectedPwmChannel3ClockSource.Is(PwmChannel3ClockSource.Mck))
            {
                Sama5PwmChan3Mckdiv = this.Config<int>("SAMA5_PWM_CHAN3_MCKDIV")
                    .Prompt("MCK divider")
                    .Default(1)
                    .Help("If source clock for the PWM channel is the MCK, then you must also\nspecify the MCK divider to use with the MCK.  The only valid options\nare 1, 2, 4, 8, 16, 32, 64, 128, 256, 512, and 1024.  Other\nselections will cause compile time errors.");
            }

            Sama5PwmChan3Outputh = this.Config<bool>("SAMA5_PWM_CHAN3_OUTPUTH")
                .Prompt("Configure OUTPUT H pin")
                .Default(true);

            Sama5PwmChan3Outputl = this.Config<bool>("SAMA5_PWM_CHAN3_OUTPUTL")
                .Prompt("Configure OUTPUT L pin")
                .Default(false);

            Sama5PwmChan3Faultinput = this.Config<bool>("SAMA5_PWM_CHAN3_FAULTINPUT")
                .Prompt("Configure Fault Input pin")
                .Default(false);
        }

        if (Symbols.DebugPwmInfo.Value)
        {
            Sama5PwmRegdebug = this.Config<bool>("SAMA5_PWM_REGDEBUG")
                .Prompt("Enable register-level PWM debug")
                .Default(false)
                .Help("Enable very low register-level debug output.");
        }
    }
}

internal sealed class Sama5WatchdogConfigurationMenu : Menu
{
    public Config<bool> Sama5WdtInterrupt { get; private set; } = null!;
    public Config<bool> Sama5WdtDebughalt { get; private set; } = null!;
    public Config<bool> Sama5WdtIdlehalt { get; private set; } = null!;
    public Config<bool> Sama5WdtRegdebug { get; private set; } = null!;

    internal Sama5WatchdogConfigurationMenu() : base("Watchdog Configuration")
    {
        Sama5WdtInterrupt = this.Config<bool>("SAMA5_WDT_INTERRUPT")
            .Prompt("Interrupt on timeout")
            .Default(false)
            .Help("The normal behavior is to reset everything when a watchdog timeout\noccurs.  An alternative behavior is to simply interrupt when the\ntimeout occurs.  This setting enables that alternative behavior.");

        Sama5WdtDebughalt = this.Config<bool>("SAMA5_WDT_DEBUGHALT")
            .Prompt("Halt on DEBUG")
            .Default(static () => Symbols.DebugFeatures.Value)
            .Help("Halt the watchdog timer in the debug state");

        Sama5WdtIdlehalt = this.Config<bool>("SAMA5_WDT_IDLEHALT")
            .Prompt("Halt in IDLE")
            .Default(true)
            .Help("Halt the watchdog timer in the IDLE state");

        if (Symbols.DebugWatchdogInfo.Value)
        {
            Sama5WdtRegdebug = this.Config<bool>("SAMA5_WDT_REGDEBUG")
                .Prompt("Register level debug")
                .Default(false)
                .Help("Enable low-level register debug output");
        }
    }
}

internal sealed class Sama5ExternalMemoryConfigurationMenu : Menu
{
    public enum DdrSdramMemoryType { Lpddr1, Lpddr2 }
    public enum Cs0MemoryType { Sram, Psram, Prom, Eeprom, Eprom, Lcd, Nor }
    public enum Cs1MemoryType { Sram, Psram, Prom, Eeprom, Eprom, Lcd, Nor }
    public enum Cs2MemoryType { Sram, Psram, Prom, Eeprom, Eprom, Lcd, Nor }
    public enum Cs3MemoryType { Sram, Psram, Prom, Eeprom, Eprom, Lcd, Nor, Nand }
    public enum NandEccType { Eccnone, Swecc, Pmecc, Chipecc }
    public Config<bool> Sama5Ddrcs { get; private set; } = null!;
    public Config<int> Sama5DdrcsSize { get; private set; } = null!;
    public Choice<DdrSdramMemoryType> SelectedDdrSdramMemoryType { get; private set; } = null!;
    public Config<bool> Sama5Ebics0 { get; private set; } = null!;
    public Config<int> Sama5Ebics0Size { get; private set; } = null!;
    public Choice<Cs0MemoryType> SelectedCs0MemoryType { get; private set; } = null!;
    public Config<bool> Sama5Ebics1 { get; private set; } = null!;
    public Config<int> Sama5Ebics1Size { get; private set; } = null!;
    public Choice<Cs1MemoryType> SelectedCs1MemoryType { get; private set; } = null!;
    public Config<bool> Sama5Ebics2 { get; private set; } = null!;
    public Config<int> Sama5Ebics2Size { get; private set; } = null!;
    public Choice<Cs2MemoryType> SelectedCs2MemoryType { get; private set; } = null!;
    public Config<bool> Sama5Ebics3 { get; private set; } = null!;
    public Config<int> Sama5Ebics3Size { get; private set; } = null!;
    public Choice<Cs3MemoryType> SelectedCs3MemoryType { get; private set; } = null!;
    public Choice<NandEccType> SelectedNandEccType { get; private set; } = null!;
    public Config<bool> Sama5HaveNand { get; private set; } = null!;
    public Config<bool> Sama5HavePmecc { get; private set; } = null!;
    public Config<bool> Sama5NandDma { get; private set; } = null!;
    public Config<int> Sama5NandDmaThreshold { get; private set; } = null!;
    public Config<bool> Sama5NandReadybusy { get; private set; } = null!;
    public Config<bool> Sama5NandCe { get; private set; } = null!;
    public Config<int> MtdNandMaxPmeccsize { get; private set; } = null!;
    public Config<bool> Sama5PmeccTrimpage { get; private set; } = null!;
    public Config<bool> Sama5PmeccEmbeddedalgo { get; private set; } = null!;
    public Config<Hex> Sama5PmeccEmbeddedalgoAddr { get; private set; } = null!;
    public Config<bool> Sama5PmeccGaloisRomtables { get; private set; } = null!;
    public Config<Hex> Sama5PmeccGaloisTable512Romaddr { get; private set; } = null!;
    public Config<Hex> Sama5PmeccGaloisTable1024Romaddr { get; private set; } = null!;
    public Config<bool> Sama5PmeccGaloisCustom { get; private set; } = null!;
    public Config<bool> Sama5NandDmadebug { get; private set; } = null!;
    public Config<bool> Sama5NandRegdebug { get; private set; } = null!;
    public Config<bool> Sama5NandDump { get; private set; } = null!;

    internal Sama5ExternalMemoryConfigurationMenu() : base("External Memory Configuration")
    {
        if (Symbols.Sama5Mpddrc.Value)
        {
            Sama5Ddrcs = this.Config<bool>("SAMA5_DDRCS")
                .Prompt("External DDR-SDRAM Memory")
                .Default(false)
                .Help("Build in support for DDR-SDRAM memory resources.");
            if (Symbols.Sama5Ddrcs.Value)
            {
                Symbols.ArchHaveSdram.Value = true;
            }
        }

        if (Sama5Ddrcs.Value)
        {
            Sama5DdrcsSize = this.Config<int>("SAMA5_DDRCS_SIZE")
                .Prompt("DDR-SDRAM Memory size")
                .Default(0)
                .Help("Mapped size of the DDR-SDRAM memory region.");

            SelectedDdrSdramMemoryType = this.Choice<DdrSdramMemoryType>(choice =>
            {
                choice.Prompt("DDR-SDRAM Memory Type");
                choice.Default(DdrSdramMemoryType.Lpddr1);
                choice.Help("Select the type of DDR-SDRAM memory present");

                choice.Option(DdrSdramMemoryType.Lpddr1, "SAMA5_DDRCS_LPDDR1", "Low-power DDR1-SDRAM (LPDDR1)");

                choice.Option(DdrSdramMemoryType.Lpddr2, "SAMA5_DDRCS_LPDDR2", "Low-power DDR2-SDRAM-S4 (LPDDR2)");
            });
        }

        if (Symbols.Sama5Hsmc.Value)
        {
            Sama5Ebics0 = this.Config<bool>("SAMA5_EBICS0")
                .Prompt("External CS0 Memory")
                .Default(false)
                .Help("Build in support for memory resources in the chip select 0 (CS0)\nmemory region.");
        }

        if (Sama5Ebics0.Value)
        {
            Sama5Ebics0Size = this.Config<int>("SAMA5_EBICS0_SIZE")
                .Prompt("CS0 Memory size")
                .Default(0)
                .Help("Mapped size of the memory region at CS0.");

            SelectedCs0MemoryType = this.Choice<Cs0MemoryType>(choice =>
            {
                choice.Prompt("CS0 Memory Type");
                choice.Default(Cs0MemoryType.Nor);
                choice.Help("Select the type of memory present on CS0");

                choice.Option(Cs0MemoryType.Sram, "SAMA5_EBICS0_SRAM", "SRAM");

                choice.Option(Cs0MemoryType.Psram, "SAMA5_EBICS0_PSRAM", "PSRAM");

                choice.Option(Cs0MemoryType.Prom, "SAMA5_EBICS0_PROM", "PROM");

                choice.Option(Cs0MemoryType.Eeprom, "SAMA5_EBICS0_EEPROM", "EEPROM");

                choice.Option(Cs0MemoryType.Eprom, "SAMA5_EBICS0_EPROM", "EPROM");

                choice.Option(Cs0MemoryType.Lcd, "SAMA5_EBICS0_LCD", "LCD");

                choice.Option(Cs0MemoryType.Nor, "SAMA5_EBICS0_NOR", "NOR Flash");
            });
        }

        if (Symbols.Sama5Hsmc.Value)
        {
            Sama5Ebics1 = this.Config<bool>("SAMA5_EBICS1")
                .Prompt("External CS1 Memory")
                .Default(false)
                .Help("Build in support for memory resources in the chip select 1 (CS1)\nmemory region.");
        }

        if (Sama5Ebics1.Value)
        {
            Sama5Ebics1Size = this.Config<int>("SAMA5_EBICS1_SIZE")
                .Prompt("CS1 Memory size")
                .Default(0)
                .Help("Mapped size of the memory region at CS1.");

            SelectedCs1MemoryType = this.Choice<Cs1MemoryType>(choice =>
            {
                choice.Prompt("CS1 Memory Type");
                choice.Default(Cs1MemoryType.Nor);
                choice.Help("Select the type of memory present on CS1");

                choice.Option(Cs1MemoryType.Sram, "SAMA5_EBICS1_SRAM", "SRAM");

                choice.Option(Cs1MemoryType.Psram, "SAMA5_EBICS1_PSRAM", "PSRAM");

                choice.Option(Cs1MemoryType.Prom, "SAMA5_EBICS1_PROM", "PROM");

                choice.Option(Cs1MemoryType.Eeprom, "SAMA5_EBICS1_EEPROM", "EEPROM");

                choice.Option(Cs1MemoryType.Eprom, "SAMA5_EBICS1_EPROM", "EPROM");

                choice.Option(Cs1MemoryType.Lcd, "SAMA5_EBICS1_LCD", "LCD");

                choice.Option(Cs1MemoryType.Nor, "SAMA5_EBICS1_NOR", "NOR Flash");
            });
        }

        if (Symbols.Sama5Hsmc.Value)
        {
            Sama5Ebics2 = this.Config<bool>("SAMA5_EBICS2")
                .Prompt("External CS2 Memory")
                .Default(false)
                .Help("Build in support for memory resources in the chip select 2 (CS2)\nmemory region.");
        }

        if (Sama5Ebics2.Value)
        {
            Sama5Ebics2Size = this.Config<int>("SAMA5_EBICS2_SIZE")
                .Prompt("CS2 Memory size")
                .Default(0)
                .Help("Mapped size of the memory region at CS2.");

            SelectedCs2MemoryType = this.Choice<Cs2MemoryType>(choice =>
            {
                choice.Prompt("CS2 Memory Type");
                choice.Default(Cs2MemoryType.Nor);
                choice.Help("Select the type of memory present on CS2");

                choice.Option(Cs2MemoryType.Sram, "SAMA5_EBICS2_SRAM", "SRAM");

                choice.Option(Cs2MemoryType.Psram, "SAMA5_EBICS2_PSRAM", "PSRAM");

                choice.Option(Cs2MemoryType.Prom, "SAMA5_EBICS2_PROM", "PROM");

                choice.Option(Cs2MemoryType.Eeprom, "SAMA5_EBICS2_EEPROM", "EEPROM");

                choice.Option(Cs2MemoryType.Eprom, "SAMA5_EBICS2_EPROM", "EPROM");

                choice.Option(Cs2MemoryType.Lcd, "SAMA5_EBICS2_LCD", "LCD");

                choice.Option(Cs2MemoryType.Nor, "SAMA5_EBICS2_NOR", "NOR Flash");
            });
        }

        if (Symbols.Sama5Hsmc.Value)
        {
            Sama5Ebics3 = this.Config<bool>("SAMA5_EBICS3")
                .Prompt("External CS3 Memory")
                .Default(false)
                .Help("Build in support for memory resources in the chip select 3 (CS3)\nmemory region.");
        }

        if (Sama5Ebics3.Value)
        {
            Sama5Ebics3Size = this.Config<int>("SAMA5_EBICS3_SIZE")
                .Prompt("CS3 Memory size")
                .Default(0)
                .Help("Mapped size of the memory region at CS3.");

            SelectedCs3MemoryType = this.Choice<Cs3MemoryType>(choice =>
            {
                choice.Prompt("CS3 Memory Type");
                choice.Default(Cs3MemoryType.Nor);
                choice.Help("Select the type of memory present on CS3");

                choice.Option(Cs3MemoryType.Sram, "SAMA5_EBICS3_SRAM", "SRAM");

                choice.Option(Cs3MemoryType.Psram, "SAMA5_EBICS3_PSRAM", "PSRAM");

                choice.Option(Cs3MemoryType.Prom, "SAMA5_EBICS3_PROM", "PROM");

                choice.Option(Cs3MemoryType.Eeprom, "SAMA5_EBICS3_EEPROM", "EEPROM");

                choice.Option(Cs3MemoryType.Eprom, "SAMA5_EBICS3_EPROM", "EPROM");

                choice.Option(Cs3MemoryType.Lcd, "SAMA5_EBICS3_LCD", "LCD");

                choice.Option(Cs3MemoryType.Nor, "SAMA5_EBICS3_NOR", "NOR Flash");

                choice.Option(Cs3MemoryType.Nand, "SAMA5_EBICS3_NAND", "NAND Flash");
                if (choice.Is(Cs3MemoryType.Nand))
                {
                    Symbols.Mtd.Value = true;
                    Symbols.MtdNand.Value = true;
                    Symbols.Sama5HaveNand.Value = true;
                }
            });

            if (SelectedCs3MemoryType.Is(Cs3MemoryType.Nand))
            {
                SelectedNandEccType = this.Choice<NandEccType>(choice =>
                {
                    choice.Prompt("NAND ECC type");
                    choice.Default(NandEccType.Eccnone);

                    choice.Option(NandEccType.Eccnone, "SAMA5_EBICS3_ECCNONE", "No ECC")
                        .Help("Only raw transfers to/from NAND are supported");

                    if (Symbols.MtdNandSwecc.Value)
                    {
                        choice.Option(NandEccType.Swecc, "SAMA5_EBICS3_SWECC", "Software ECC")
                            .Help("ECC is performed by higher level software logic");
                    }

                    if (Symbols.MtdNandHwecc.Value)
                    {
                        choice.Option(NandEccType.Pmecc, "SAMA5_EBICS3_PMECC", "NAND H/W PMECC Support")
                            .Help("Enable hardware assisted support for ECC calculations");
                        if (choice.Is(NandEccType.Pmecc))
                        {
                            Symbols.Sama5HavePmecc.Value = true;
                        }
                    }

                    if (Symbols.MtdNandEmbeddedecc.Value)
                    {
                        choice.Option(NandEccType.Chipecc, "SAMA5_EBICS3_CHIPECC", "Embedded chip ECC")
                            .Help("Some NAND devices have internal, embedded ECC function.");
                    }
                });
            }
        }

        Sama5HaveNand = this.Config<bool>("SAMA5_HAVE_NAND")
            .Default(false);

        Sama5HavePmecc = this.Config<bool>("SAMA5_HAVE_PMECC")
            .Default(false);

        if (Sama5HaveNand.Value)
        {
            if (Symbols.Sama5Dmac0.Value)
            {
                Sama5NandDma = this.Config<bool>("SAMA5_NAND_DMA")
                    .Prompt("NAND DMA Transfers")
                    .Default(true)
                    .Help("Use memory-to-memory DMA to perform NAND data transfers.  NOTE that\nDMAC0 must be selected (DMAC1 cannot access NFC SRAM).");
            }

            if (Sama5NandDma.Value)
            {
                Sama5NandDmaThreshold = this.Config<int>("SAMA5_NAND_DMA_THRESHOLD")
                    .Prompt("DMA threshold")
                    .Default(784)
                    .Help("Defines a threshold value for performing memory-to-memory DMA.\n\nIf memory-to-memory DMAs are used, then two context switches will\noccur:  (1) when the NAND logic waits for the DMA to complete, and\n(2) again when the DMA completes and the NAND logic is re-awakened.\nEach context switch will required saving and restoring a set of\nregisters defining the task state.  Those register include the PSR,\n16 general purpose registers, and 32 floating point registers or\nabout 196 bytes per task state.  That is then 392*2 bytes per\ncontext and 784 bytes for both.  Plus there is processing overhead.\nSo certainly, there is no reason to use a memory-to-memory DMA\ntransfer for much smaller blocks of data.");
            }

            Sama5NandReadybusy = this.Config<bool>("SAMA5_NAND_READYBUSY")
                .Prompt("NAND Ready/Busy")
                .Default(false)
                .Help("Board logic supports and interface to detect NAND Busy/Ready signal.\nIf defined, the board must provide:\n\n        bool board_nand_busy(int cs);");

            Sama5NandCe = this.Config<bool>("SAMA5_NAND_CE")
                .Prompt("NAND Chip Enable")
                .Default(false)
                .Help("Board logic supports and interface to control the NAND Chip Enable signal.\nIf defined, the board must provide:\n\n        void board_nand_ce(int cs, bool enable);");

            if (Sama5HavePmecc.Value)
            {
                MtdNandMaxPmeccsize = this.Config<int>("MTD_NAND_MAX_PMECCSIZE")
                    .Prompt("Max H/W ECC size")
                    .Default(200)
                    .Help("Maximum HW ECC size");

                Sama5PmeccTrimpage = this.Config<bool>("SAMA5_PMECC_TRIMPAGE")
                    .Prompt("Trim page support")
                    .Default(false)
                    .Help("Support page trimming.  This behavior was found to fix both UBI and\nJFFS2 images written to cleanly erased NAND partitions.  NOTE:\nNothing in the code base now uses these trim pages.  Option support\nis provided in case it becomes necessary in the future.");

                Sama5PmeccEmbeddedalgo = this.Config<bool>("SAMA5_PMECC_EMBEDDEDALGO")
                    .Prompt("ROM ECC detection/correction")
                    .Default(true)
                    .Help("The SAMA5D3 ROM code embeds the software used in the process of ECC\ndetection/correction: function pmecc_correctionalgo(). If this\noption is selected, the ROM code will be used.  If not, then the an\nimplementation pmecc_correctionalgo() will be built into the NuttX\nimage.");

                if (Sama5PmeccEmbeddedalgo.Value)
                {
                    Sama5PmeccEmbeddedalgoAddr = this.Config<Hex>("SAMA5_PMECC_EMBEDDEDALGO_ADDR")
                        .Prompt("Address of ROM ECC detection/correction")
                        .Default(static () => RuleValue.From("0x00104510"))
                        .Help("The ROM code embeds the software used in the process of ECC\ndetection/correction at this address.  Don't change this address\nunless you know what you are doing.");
                }

                Sama5PmeccGaloisRomtables = this.Config<bool>("SAMA5_PMECC_GALOIS_ROMTABLES")
                    .Prompt("ROM Galois Tables")
                    .Default(true)
                    .Help("Support the PMECC algorithm using Galois tables in ROM.");

                if (Sama5PmeccGaloisRomtables.Value)
                {
                    Sama5PmeccGaloisTable512Romaddr = this.Config<Hex>("SAMA5_PMECC_GALOIS_TABLE512_ROMADDR")
                        .Prompt("Address of Galois Table 512")
                        .Default(static () => RuleValue.From("0x00110000"))
                        .Help("Address of Galois Field Table 512 mapping in ROM.  Don't change this\naddress unless you know what you are doing.");

                    Sama5PmeccGaloisTable1024Romaddr = this.Config<Hex>("SAMA5_PMECC_GALOIS_TABLE1024_ROMADDR")
                        .Prompt("Address of Galois Table 1024")
                        .Default(static () => RuleValue.From("0x00118000"))
                        .Help("Address of Galois Field Table 1024 mapping in ROM.  Don't change this\naddress unless you know what you are doing.");
                }

                Sama5PmeccGaloisCustom = this.Config<bool>("SAMA5_PMECC_GALOIS_CUSTOM")
                    .Prompt("Custom Galois Tables")
                    .Default(false)
                    .Help("Build in support to build Galois tables on-the-fly.  No current used\nby any NuttX logic.");
            }

            if (Sama5NandDma.Value && Symbols.DebugFeatures.Value && Symbols.DebugDma.Value)
            {
                Sama5NandDmadebug = this.Config<bool>("SAMA5_NAND_DMADEBUG")
                    .Prompt("NAND DMA transfer debug")
                    .Default(false)
                    .Help("Enable special debug instrumentation analyze NAND DMA data transfers.\nThis logic is as non-invasive as possible:  It samples DMA\nregisters at key points in the data transfer and then dumps all of\nthe registers at the end of the transfer.");
            }

            if (Symbols.DebugFsInfo.Value)
            {
                Sama5NandRegdebug = this.Config<bool>("SAMA5_NAND_REGDEBUG")
                    .Prompt("Register-Level NAND Debug")
                    .Default(false)
                    .Help("Enable very low-level register access debug.  Depends on CONFIG_DEBUG_FS_INFO.");
            }

            if (Symbols.DebugFeatures.Value && Symbols.DebugFs.Value)
            {
                Sama5NandDump = this.Config<bool>("SAMA5_NAND_DUMP")
                    .Prompt("NAND data dump")
                    .Default(false)
                    .Help("Dump the contents of all data read and written to FLAH.  Depends on\nCONFIG_DEBUG_FEATURES and DEBUG_FS.");
            }
        }
    }
}

internal sealed class Sama5HeapConfigurationMenu : Menu
{
    public Config<bool> Sama5IsramHeap { get; private set; } = null!;
    public Config<bool> Sama5DdrcsHeap { get; private set; } = null!;
    public Config<int> Sama5DdrcsHeapOffset { get; private set; } = null!;
    public Config<int> Sama5DdrcsHeapSize { get; private set; } = null!;
    public Config<bool> Sama5DdrcsReserve { get; private set; } = null!;
    public Config<Hex> Sama5DdrcsHeapEnd { get; private set; } = null!;
    public Config<bool> Sama5DdrcsPgheap { get; private set; } = null!;
    public Config<Hex> Sama5DdrcsPgheapOffset { get; private set; } = null!;
    public Config<int> Sama5DdrcsPgheapSize { get; private set; } = null!;
    public Config<bool> Sama5Ebics0Heap { get; private set; } = null!;
    public Config<int> Sama5Ebics0HeapOffset { get; private set; } = null!;
    public Config<int> Sama5Ebics0HeapSize { get; private set; } = null!;
    public Config<bool> Sama5Ebics1Heap { get; private set; } = null!;
    public Config<int> Sama5Ebics1HeapOffset { get; private set; } = null!;
    public Config<int> Sama5Ebics1HeapSize { get; private set; } = null!;
    public Config<bool> Sama5Ebics2Heap { get; private set; } = null!;
    public Config<int> Sama5Ebics2HeapOffset { get; private set; } = null!;
    public Config<int> Sama5Ebics2HeapSize { get; private set; } = null!;
    public Config<bool> Sama5Ebics3Heap { get; private set; } = null!;
    public Config<int> Sama5Ebics3HeapOffset { get; private set; } = null!;
    public Config<int> Sama5Ebics3HeapSize { get; private set; } = null!;

    internal Sama5HeapConfigurationMenu() : base("Heap Configuration")
    {
        if (!Symbols.Sama5BootIsram.Value)
        {
            Sama5IsramHeap = this.Config<bool>("SAMA5_ISRAM_HEAP")
                .Prompt("Include ISRAM in heap")
                .Default(true)
                .Help("Include the internal SRAM memory in the heap.\n\nNOTE:  MM_REGIONS must also be set to indicate the total number of\nmemory regions to be added to the heap.\n\n*** DO NOT SELECT THIS OPTION IF YOU ARE EXECUTING FROM INTERNAL SRAM!! **\nIn this case, the remaining ISRAM will automatically be added to the\nheap (using RAM_END).\n\n*** RAMFUNCS WARNING **\nIf you execute from NOR FLASH, RAM functions will be enabled.  The\nRAM functions will be positioned in SRAM in the same location as the\nISRAM heap and, as a result, those RAM functions will be destroyed\nafter the heap is initialized.  That is not a problem now since\nthese RAM functions are only used in the early boot phase.  If,\nhowever, you should wish to preserve the RAM functions, then you\nshould also disable SAMA5_ISRAM_HEAP so that the RAM functions are\npreserved beyond the boot phase.");
        }

        if (Symbols.Sama5Ddrcs.Value && !Symbols.Sama5BootSdram.Value)
        {
            Sama5DdrcsHeap = this.Config<bool>("SAMA5_DDRCS_HEAP")
                .Prompt("Include DDR-SDRAM in heap")
                .Default(true)
                .Help("Include a portion of DDR-SDRAM memory in the heap.\n\nNOTE:  MM_REGIONS must also be set to indicate the total number of\nmemory regions to be added to the heap.\n\n*** DO NOT SELECT THIS OPTION IF YOU ARE EXECUTING FROM SDRAM!!**\nIn this case, the remaining SDRAM will automatically be added to the\nheap.");
        }

        if (Sama5DdrcsHeap.Value)
        {
            Sama5DdrcsHeapOffset = this.Config<int>("SAMA5_DDRCS_HEAP_OFFSET")
                .Prompt("DDR-SDRAM heap offset")
                .Default(0)
                .Help("Preserve this number of bytes at the beginning of SDRAM.  The\nportion of DRAM beginning at this offset from the DDRCS base will\nbe added to the heap.\n\nNOTE:  If you are using a page cache in DRAM (via SAMA5_DDRCS_PGHEAP),\nthen the memory regions defined by SAMA5_DDRCS_HEAP_OFFSET and\nSAMA5_DDRCS_HEAP_SIZE must not overlap the memory region defined by\nSAMA5_DDRCS_PGHEAP_OFFSET and SAMA5_DDRCS_PGHEAP_SIZE.");

            Sama5DdrcsHeapSize = this.Config<int>("SAMA5_DDRCS_HEAP_SIZE")
                .Prompt("DDR-SDRAM heap size")
                .Default(0)
                .Help("Add the region of DDR-SDRAM beginning at SAMA5_DDRCS_HEAP_OFFSET\nand of size SAMA5_DDRCS_HEAP_SIZE to the heap.\n\nNOTE:  If you are using a page cache in DRAM (via SAMA5_DDRCS_PGHEAP),\nthen the memory regions defined by SAMA5_DDRCS_HEAP_OFFSET and\nSAMA5_DDRCS_HEAP_SIZE must not overlap the memory region defined by\nSAMA5_DDRCS_PGHEAP_OFFSET and SAMA5_DDRCS_PGHEAP_SIZE.");
        }

        if (Symbols.Sama5BootSdram.Value)
        {
            Sama5DdrcsReserve = this.Config<bool>("SAMA5_DDRCS_RESERVE")
                .Prompt("Reserve DDR-SDRAM")
                .Default(false)
                .Help("This option is available only we are executing out of SDRAM.  In\nthis case, by default, all of DRAM available from the end of the\nprogram through the end of DRAM (RAM_START + RAM_END) is\nautomatically added to the heap.  However, there are certain cases\nwhere you may want to reserve a block of DRAM for other purposes\nsuch a large DMA buffer or an LCD framebuffer or a page cache.  In\nthose cases, you can select this option to specify the end of the\nDRAM memory to add to the heap; DRAM after this address will not\nbe part of the heap and so will be available for other purposes.\n\nNOTE:  There is way to reserve memory before the start of the\nprogram in DRAM using this mechanism.  That configuration is\npossible, but not using this configuration setting.");
        }

        if (Sama5DdrcsReserve.Value)
        {
            Sama5DdrcsHeapEnd = this.Config<Hex>("SAMA5_DDRCS_HEAP_END")
                .Prompt("DDR-SDRAM heap end")
                .Default(static () => RuleValue.From("0x30000000"))
                .Help("Add the region of DDR-SDRAM beginning at the first available byte\nafter the memory used by the DRAM probably through this virtual\naddress (minus one).  This will reserve the memory starting at\nthis address through RAM_SIZE + RAM_END for other purposes.\n\nNOTE:  If you are using a page cache in DRAM (via SAMA5_DDRCS_PGHEAP),\nthen the memory regions below by SAMA5_DDRCS_HEAP_END must not\noverlap the memory region defined by SAMA5_DDRCS_PGHEAP_OFFSET and\nSAMA5_DDRCS_PGHEAP_SIZE.");
        }

        if ((Symbols.Sama5Ddrcs.Value || Symbols.Sama5BootSdram.Value) && Symbols.ArchAddrenv.Value)
        {
            Sama5DdrcsPgheap = this.Config<bool>("SAMA5_DDRCS_PGHEAP")
                .Prompt("Include DDR-SDRAM in page cache")
                .Default(true)
                .Help("Include a portion of DDR-SDRAM memory in the page cache.");
        }

        if (Sama5DdrcsPgheap.Value)
        {
            Sama5DdrcsPgheapOffset = this.Config<Hex>("SAMA5_DDRCS_PGHEAP_OFFSET")
                .Prompt("DDR-SDRAM heap offset")
                .Default(static () => RuleValue.From("0x0"))
                .Help("Preserve this number of bytes at the beginning of SDRAM.  The\nportion of DRAM beginning at this offset from the DDRCS base will\nbe added to the heap.\n\nIf you are executing from DRAM, then you must have already reserved\nthis region with SAMA5_DDRCS_RESERVE, setting SAMA5_DDRCS_HEAP_END\nso that this page cache region defined by SAMA5_DDRCS_PGHEAP_OFFSET\nand SAMA5_DDRCS_PGHEAP_SIZE does not overlap the region of DRAM\nthat is added to the heap.  If you are not executing from DRAM, then\nyou must have excluding this page cache region from the heap ether\nby (1) not selecting SAMA5_DDRCS_HEAP, or (2) selecting\nSAMA5_DDRCS_HEAP_OFFSET and SAMA5_DDRCS_HEAP_SIZE so that the page\ncache region does not overlap the region of DRAM that is added to\nthe heap.");

            Sama5DdrcsPgheapSize = this.Config<int>("SAMA5_DDRCS_PGHEAP_SIZE")
                .Prompt("DDR-SDRAM heap size")
                .Default(0)
                .Help("Add the region of DDR-SDRAM beginning at SAMA5_DDRCS_PGHEAP_OFFSET\nand of size SAMA5_DDRCS_PGHEAP_SIZE to the heap.\n\nIf you are executing from DRAM, then you must have already reserved\nthis region with SAMA5_DDRCS_RESERVE, setting SAMA5_DDRCS_HEAP_END\nso that this page cache region defined by SAMA5_DDRCS_PGHEAP_OFFSET\nand SAMA5_DDRCS_PGHEAP_SIZE does not overlap the region of DRAM\nthat is added to the heap.  If you are not executing from DRAM, then\nyou must have excluding this page cache region from the heap ether\nby (1) not selecting SAMA5_DDRCS_HEAP, or (2) selecting\nSAMA5_DDRCS_HEAP_OFFSET and SAMA5_DDRCS_HEAP_SIZE so that the page\ncache region does not overlap the region of DRAM that is added to\nthe heap.");
        }

        if ((Symbols.Sama5Ebics0Sram.Value || Symbols.Sama5Ebics0Psram.Value) && !Symbols.Sama5BootCs0sram.Value)
        {
            Sama5Ebics0Heap = this.Config<bool>("SAMA5_EBICS0_HEAP")
                .Prompt("Include EBICS0 SRAM/PSRAM in heap")
                .Default(true)
                .Help("Include the CS0 SRAM/PSREAM memory in the heap.\n\nNOTE:  MM_REGIONS must also be set to indicate the total number of\nmemory regions to be added to the heap.\n\n*** DO NOT SELECT THIS OPTION IF YOU ARE EXECUTING FROM CS0 SRAM!!**\nIn this case, the remaining SRAM will automatically be added to the\nheap (using RAM_END).");
        }

        if (Sama5Ebics0Heap.Value)
        {
            Sama5Ebics0HeapOffset = this.Config<int>("SAMA5_EBICS0_HEAP_OFFSET")
                .Prompt("EBICS0 RAM offset")
                .Default(0)
                .Help("Preserve this number of bytes at the beginning of RAM.  The\nportion of RAM beginning at this offset from the EBICS0 base will\nbe added to the heap.");

            Sama5Ebics0HeapSize = this.Config<int>("SAMA5_EBICS0_HEAP_SIZE")
                .Prompt("EBICS0 RAM size")
                .Default(0)
                .Help("Add the region of RAM beginning at SAMA5_EBICS0_HEAP_OFFSET\nand of size SAMA5_EBICS0_HEAP_SIZE to the heap.");
        }

        if ((Symbols.Sama5Ebics1Sram.Value || Symbols.Sama5Ebics1Psram.Value) && !Symbols.Sama5BootCs1sram.Value)
        {
            Sama5Ebics1Heap = this.Config<bool>("SAMA5_EBICS1_HEAP")
                .Prompt("Include EBICS1 SRAM/PSRAM in heap")
                .Default(true)
                .Help("Include the CS1 SRAM/PSREAM memory in the heap.\n\nNOTE:  MM_REGIONS must also be set to indicate the total number of\nmemory regions to be added to the heap.\n\n*** DO NOT SELECT THIS OPTION IF YOU ARE EXECUTING FROM CS1 SRAM!!**\nIn this case, the remaining SRAM will automatically be added to the\nheap (using RAM_END).");
        }

        if (Sama5Ebics1Heap.Value)
        {
            Sama5Ebics1HeapOffset = this.Config<int>("SAMA5_EBICS1_HEAP_OFFSET")
                .Prompt("EBICS1 RAM offset")
                .Default(0)
                .Help("Preserve this number of bytes at the beginning of RAM.  The\nportion of DRAM beginning at this offset from the EBICS1 base will\nbe added to the heap.");

            Sama5Ebics1HeapSize = this.Config<int>("SAMA5_EBICS1_HEAP_SIZE")
                .Prompt("EBICS1 RAM size")
                .Default(0)
                .Help("Add the region of RAM beginning at SAMA5_EBICS1_HEAP_OFFSET\nand of size SAMA5_EBICS1_HEAP_SIZE to the heap.");
        }

        if ((Symbols.Sama5Ebics2Sram.Value || Symbols.Sama5Ebics2Psram.Value) && !Symbols.Sama5BootCs2sram.Value)
        {
            Sama5Ebics2Heap = this.Config<bool>("SAMA5_EBICS2_HEAP")
                .Prompt("Include EBICS2 SRAM/PSRAM in heap")
                .Default(true)
                .Help("Include the CS2 SRAM/PSREAM memory in the heap.\n\nNOTE:  MM_REGIONS must also be set to indicate the total number of\nmemory regions to be added to the heap.\n\n*** DO NOT SELECT THIS OPTION IF YOU ARE EXECUTING FROM CS2 SRAM!!**\nIn this case, the remaining SRAM will automatically be added to the\nheap (using RAM_END).");
        }

        if (Sama5Ebics2Heap.Value)
        {
            Sama5Ebics2HeapOffset = this.Config<int>("SAMA5_EBICS2_HEAP_OFFSET")
                .Prompt("EBICS2 RAM offset")
                .Default(0)
                .Help("Preserve this number of bytes at the beginning of RAM.  The\nportion of DRAM beginning at this offset from the EBICS2 base will\nbe added to the heap.");

            Sama5Ebics2HeapSize = this.Config<int>("SAMA5_EBICS2_HEAP_SIZE")
                .Prompt("EBICS2 RAM size")
                .Default(0)
                .Help("Add the region of RAM beginning at SAMA5_EBICS2_HEAP_OFFSET\nand of size SAMA5_EBICS2_HEAP_SIZE to the heap.");
        }

        if ((Symbols.Sama5Ebics3Sram.Value || Symbols.Sama5Ebics3Psram.Value) && !Symbols.Sama5BootCs3sram.Value)
        {
            Sama5Ebics3Heap = this.Config<bool>("SAMA5_EBICS3_HEAP")
                .Prompt("Include EBICS3 SRAM/PSRAM in heap")
                .Default(true)
                .Help("Include the CS3 SRAM/PSREAM memory in the heap.\n\n*** DO NOT SELECT THIS OPTION IF YOU ARE EXECUTING FROM CS3 SRAM!!**\nIn this case, the remaining SRAM will automatically be added to the\nheap (using RAM_END).");
        }

        if (Sama5Ebics3Heap.Value)
        {
            Sama5Ebics3HeapOffset = this.Config<int>("SAMA5_EBICS3_HEAP_OFFSET")
                .Prompt("EBICS3 RAM offset")
                .Default(0)
                .Help("Preserve this number of bytes at the beginning of RAM.  The\nportion of DRAM beginning at this offset from the EBICS3 base will\nbe added to the heap.");

            Sama5Ebics3HeapSize = this.Config<int>("SAMA5_EBICS3_HEAP_SIZE")
                .Prompt("EBICS3 RAM size")
                .Default(0)
                .Help("Add the region of RAM beginning at SAMA5_EBICS3_HEAP_OFFSET\nand of size SAMA5_EBICS3_HEAP_SIZE to the heap.");
        }
    }
}

internal sealed class Sama5ClassDDmaOptionsMenu : Menu
{
    public Config<int> Sama5d2ClassdDmaDmacNumber { get; private set; } = null!;
    public Config<bool> Sama5d2ClassdDmadebug { get; private set; } = null!;

    internal Sama5ClassDDmaOptionsMenu() : base("Class D DMA options")
    {
        Sama5d2ClassdDmaDmacNumber = this.Config<int>("SAMA5D2_CLASSD_DMA_DMAC_NUMBER")
            .Prompt("Class D DMA Controller number")
            .Default(0)
            .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
            .Help("Select which xdma controller to use for Class D DMA.");

        if (Symbols.DebugFeatures.Value && Symbols.DebugDma.Value && Symbols.DebugDmaInfo.Value)
        {
            Sama5d2ClassdDmadebug = this.Config<bool>("SAMA5D2_CLASSD_DMADEBUG")
                .Prompt("Class D DMA transfer debug")
                .Default(false)
                .Help("Enable special debug instrumentation analyze Class D DMA data transfers.\nThis logic is as non-invasive as possible:  It samples DMA\nregisters at key points in the data transfer and then dumps all of\nthe registers at the end of the transfer.");
        }
    }
}

internal sealed class Sama5Mcan0DeviceDriverOptionsMenu : Menu
{
    public enum Mcan0Mode { Iso118981, Fd, FdBsw }
    public enum Mcan0RxFifo0ElementSize { Value8bytes, Value12bytes, Value16bytes, Value20bytes, Value24bytes, Value32bytes, Value48bytes, Value64bytes }
    public enum Mcan0RxFifo1ElementSize { Value8bytes, Value12bytes, Value16bytes, Value20bytes, Value24bytes, Value32bytes, Value48bytes, Value64bytes }
    public enum Mcan0RxBufferElementSize { Value8bytes, Value12bytes, Value16bytes, Value20bytes, Value24bytes, Value32bytes, Value48bytes, Value64bytes }
    public enum Mcan0TxBufferElementSize { Value8bytes, Value12bytes, Value16bytes, Value20bytes, Value24bytes, Value32bytes, Value48bytes, Value64bytes }
    public Choice<Mcan0Mode> SelectedMcan0Mode { get; private set; } = null!;
    public Config<bool> Sama5Mcan0Loopback { get; private set; } = null!;
    public Config<int> Sama5Mcan0Bitrate { get; private set; } = null!;
    public Config<int> Sama5Mcan0Propseg { get; private set; } = null!;
    public Config<int> Sama5Mcan0Phaseseg1 { get; private set; } = null!;
    public Config<int> Sama5Mcan0Phaseseg2 { get; private set; } = null!;
    public Config<int> Sama5Mcan0Sjw { get; private set; } = null!;
    public Config<int> Sama5Mcan0Fbitrate { get; private set; } = null!;
    public Config<int> Sama5Mcan0Fpropseg { get; private set; } = null!;
    public Config<int> Sama5Mcan0Fphaseseg1 { get; private set; } = null!;
    public Config<int> Sama5Mcan0Fphaseseg2 { get; private set; } = null!;
    public Config<int> Sama5Mcan0Fsjw { get; private set; } = null!;
    public Config<int> Sama5Mcan0Nstdfilters { get; private set; } = null!;
    public Config<int> Sama5Mcan0Nextfilters { get; private set; } = null!;
    public Choice<Mcan0RxFifo0ElementSize> SelectedMcan0RxFifo0ElementSize { get; private set; } = null!;
    public Config<int> Sama5Mcan0Rxfifo0Size { get; private set; } = null!;
    public Choice<Mcan0RxFifo1ElementSize> SelectedMcan0RxFifo1ElementSize { get; private set; } = null!;
    public Config<int> Sama5Mcan0Rxfifo1Size { get; private set; } = null!;
    public Choice<Mcan0RxBufferElementSize> SelectedMcan0RxBufferElementSize { get; private set; } = null!;
    public Config<int> Sama5Mcan0DedicatedRxbufferSize { get; private set; } = null!;
    public Choice<Mcan0TxBufferElementSize> SelectedMcan0TxBufferElementSize { get; private set; } = null!;
    public Config<int> Sama5Mcan0DedicatedTxbufferSize { get; private set; } = null!;
    public Config<int> Sama5Mcan0TxfifoqSize { get; private set; } = null!;
    public Config<int> Sama5Mcan0TxeventfifoSize { get; private set; } = null!;

    internal Sama5Mcan0DeviceDriverOptionsMenu() : base("MCAN0 device driver options")
    {
        SelectedMcan0Mode = this.Choice<Mcan0Mode>(choice =>
        {
            choice.Prompt("MCAN0 mode");
            choice.Default(Mcan0Mode.Iso118981);

            choice.Option(Mcan0Mode.Iso118981, "SAMA5_MCAN0_ISO11898_1", "ISO11898-1")
                .Help("Enable ISO11898-1 mode");

            if (Symbols.CanFd.Value)
            {
                choice.Option(Mcan0Mode.Fd, "SAMA5_MCAN0_FD", "FD")
                    .Help("Enable FD mode");
            }

            if (Symbols.CanFd.Value)
            {
                choice.Option(Mcan0Mode.FdBsw, "SAMA5_MCAN0_FD_BSW", "FD with fast bit rate switching")
                    .Help("Enable FD mode with fast bit rate switching mode.");
            }
        });

        Sama5Mcan0Loopback = this.Config<bool>("SAMA5_MCAN0_LOOPBACK")
            .Prompt("Enable MCAN0 loopback mode")
            .Default(false)
            .Help("Enable the MCAN0 local loopback mode for testing purposes.");

        Sama5Mcan0Bitrate = this.Config<int>("SAMA5_MCAN0_BITRATE")
            .Prompt("MCAN0 nominal bitrate")
            .Default(500000)
            .Help("MCAN0 bitrate in bits per second.  Required if SAMA5_MCAN0 is defined.");

        Sama5Mcan0Propseg = this.Config<int>("SAMA5_MCAN0_PROPSEG")
            .Prompt("MCAN0 nominal PropSeg")
            .Default(3)
            .Range(static () => RuleValue.From("1"), static () => RuleValue.From("256"))
            .Help("The length of the bit time is Tquanta * (SyncSeg + PropSeg + PhaseSeg1 + PhaseSeg2).");

        Sama5Mcan0Phaseseg1 = this.Config<int>("SAMA5_MCAN0_PHASESEG1")
            .Prompt("MCAN0 nominal PhaseSeg1")
            .Default(8)
            .Range(static () => RuleValue.From("1"), static () => RuleValue.From("256"))
            .Help("The length of the bit time is Tquanta * (SyncSeg + PropSeg + PhaseSeg1 + PhaseSeg2).\nPhaseSeg1+PropSeg must be between 2 and 256");

        Sama5Mcan0Phaseseg2 = this.Config<int>("SAMA5_MCAN0_PHASESEG2")
            .Prompt("MCAN0 nominal PhaseSeg2")
            .Default(4)
            .Range(static () => RuleValue.From("1"), static () => RuleValue.From("128"))
            .Help("The length of the bit time is Tquanta * (SyncSeg + PropSeg + PhaseSeg1 + PhaseSeg2).");

        Sama5Mcan0Sjw = this.Config<int>("SAMA5_MCAN0_SJW")
            .Prompt("MCAN0 nominal synchronization jump width")
            .Default(7)
            .Range(static () => RuleValue.From("1"), static () => RuleValue.From("128"))
            .Help("The duration of a synchronization jump is Tcan_clk x SJW.");

        Sama5Mcan0Fbitrate = this.Config<int>("SAMA5_MCAN0_FBITRATE")
            .Prompt("MCAN0 data bitrate")
            .Default(static () => Symbols.Sama5Mcan0Bitrate.Raw)
            .Help("MCAN0 data bitrate in bits per second.  Required if SAMA5_MCAN0 is\ndefined.");

        Sama5Mcan0Fpropseg = this.Config<int>("SAMA5_MCAN0_FPROPSEG")
            .Prompt("MCAN0 data PropSeg")
            .Default(static () => Symbols.Sama5Mcan0Propseg.Raw)
            .Range(static () => RuleValue.From("1"), static () => RuleValue.From("63"))
            .Help("The length of the bit time is Tquanta * (SyncSeg + PropSeg + PhaseSeg1 + PhaseSeg2).");

        Sama5Mcan0Fphaseseg1 = this.Config<int>("SAMA5_MCAN0_FPHASESEG1")
            .Prompt("MCAN0 data PhaseSeg1")
            .Default(static () => Symbols.Sama5Mcan0Phaseseg1.Raw)
            .Range(static () => RuleValue.From("1"), static () => RuleValue.From("63"))
            .Help("The length of the bit time is Tquanta * (SyncSeg + PropSeg + PhaseSeg1 + PhaseSeg2).");

        Sama5Mcan0Fphaseseg2 = this.Config<int>("SAMA5_MCAN0_FPHASESEG2")
            .Prompt("MCAN0 data PhaseSeg2")
            .Default(static () => Symbols.Sama5Mcan0Phaseseg2.Raw)
            .Range(static () => RuleValue.From("1"), static () => RuleValue.From("63"))
            .Help("The length of the bit time is Tquanta * (SyncSeg + PropSeg + PhaseSeg1 + PhaseSeg2).");

        Sama5Mcan0Fsjw = this.Config<int>("SAMA5_MCAN0_FSJW")
            .Prompt("MCAN0 data synchronization jump width")
            .Default(static () => Symbols.Sama5Mcan0Sjw.Raw)
            .Range(static () => RuleValue.From("1"), static () => RuleValue.From("8"))
            .Help("The duration of a synchronization jump is Tcan_clk x FSJW.");

        Sama5Mcan0Nstdfilters = this.Config<int>("SAMA5_MCAN0_NSTDFILTERS")
            .Prompt("MCAN0 number of standard filters")
            .Default(0)
            .Range(static () => RuleValue.From("0"), static () => RuleValue.From("128"))
            .Help("Number of standard message ID filters.");

        if (Symbols.CanExtid.Value)
        {
            Sama5Mcan0Nextfilters = this.Config<int>("SAMA5_MCAN0_NEXTFILTERS")
                .Prompt("MCAN0 number of extended filters")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("64"))
                .Help("Number of extended message ID filters.");
        }

        SelectedMcan0RxFifo0ElementSize = this.Choice<Mcan0RxFifo0ElementSize>(choice =>
        {
            choice.Prompt("MCAN0 RX FIFO0 element size");
            choice.Default(Mcan0RxFifo0ElementSize.Value8bytes);

            choice.Option(Mcan0RxFifo0ElementSize.Value8bytes, "SAMA5_MCAN0_RXFIFO0_8BYTES", "8 bytes");

            if (SelectedMcan0Mode.Is(Mcan0Mode.Fd))
            {
                choice.Option(Mcan0RxFifo0ElementSize.Value12bytes, "SAMA5_MCAN0_RXFIFO0_12BYTES", "12 bytes");
            }

            if (SelectedMcan0Mode.Is(Mcan0Mode.Fd))
            {
                choice.Option(Mcan0RxFifo0ElementSize.Value16bytes, "SAMA5_MCAN0_RXFIFO0_16BYTES", "16 bytes");
            }

            if (SelectedMcan0Mode.Is(Mcan0Mode.Fd))
            {
                choice.Option(Mcan0RxFifo0ElementSize.Value20bytes, "SAMA5_MCAN0_RXFIFO0_20BYTES", "20 bytes");
            }

            if (SelectedMcan0Mode.Is(Mcan0Mode.Fd))
            {
                choice.Option(Mcan0RxFifo0ElementSize.Value24bytes, "SAMA5_MCAN0_RXFIFO0_24BYTES", "24 bytes");
            }

            if (SelectedMcan0Mode.Is(Mcan0Mode.Fd))
            {
                choice.Option(Mcan0RxFifo0ElementSize.Value32bytes, "SAMA5_MCAN0_RXFIFO0_32BYTES", "32 bytes");
            }

            if (SelectedMcan0Mode.Is(Mcan0Mode.Fd))
            {
                choice.Option(Mcan0RxFifo0ElementSize.Value48bytes, "SAMA5_MCAN0_RXFIFO0_48BYTES", "48 bytes");
            }

            if (SelectedMcan0Mode.Is(Mcan0Mode.Fd))
            {
                choice.Option(Mcan0RxFifo0ElementSize.Value64bytes, "SAMA5_MCAN0_RXFIFO0_64BYTES", "64 bytes");
            }
        });

        Sama5Mcan0Rxfifo0Size = this.Config<int>("SAMA5_MCAN0_RXFIFO0_SIZE")
            .Prompt("MCAN0 RX FIFO0 size")
            .Default(8)
            .Range(static () => RuleValue.From("1"), static () => RuleValue.From("64"))
            .Help("Number of receive FIFO 0 elements.  Zero disables FIFO 0.");

        SelectedMcan0RxFifo1ElementSize = this.Choice<Mcan0RxFifo1ElementSize>(choice =>
        {
            choice.Prompt("MCAN0 RX FIFO1 element size");
            choice.Default(Mcan0RxFifo1ElementSize.Value8bytes);

            choice.Option(Mcan0RxFifo1ElementSize.Value8bytes, "SAMA5_MCAN0_RXFIFO1_8BYTES", "8 bytes");

            if (SelectedMcan0Mode.Is(Mcan0Mode.Fd))
            {
                choice.Option(Mcan0RxFifo1ElementSize.Value12bytes, "SAMA5_MCAN0_RXFIFO1_12BYTES", "12 bytes");
            }

            if (SelectedMcan0Mode.Is(Mcan0Mode.Fd))
            {
                choice.Option(Mcan0RxFifo1ElementSize.Value16bytes, "SAMA5_MCAN0_RXFIFO1_16BYTES", "16 bytes");
            }

            if (SelectedMcan0Mode.Is(Mcan0Mode.Fd))
            {
                choice.Option(Mcan0RxFifo1ElementSize.Value20bytes, "SAMA5_MCAN0_RXFIFO1_20BYTES", "20 bytes");
            }

            if (SelectedMcan0Mode.Is(Mcan0Mode.Fd))
            {
                choice.Option(Mcan0RxFifo1ElementSize.Value24bytes, "SAMA5_MCAN0_RXFIFO1_24BYTES", "24 bytes");
            }

            if (SelectedMcan0Mode.Is(Mcan0Mode.Fd))
            {
                choice.Option(Mcan0RxFifo1ElementSize.Value32bytes, "SAMA5_MCAN0_RXFIFO1_32BYTES", "32 bytes");
            }

            if (SelectedMcan0Mode.Is(Mcan0Mode.Fd))
            {
                choice.Option(Mcan0RxFifo1ElementSize.Value48bytes, "SAMA5_MCAN0_RXFIFO1_48BYTES", "48 bytes");
            }

            if (SelectedMcan0Mode.Is(Mcan0Mode.Fd))
            {
                choice.Option(Mcan0RxFifo1ElementSize.Value64bytes, "SAMA5_MCAN0_RXFIFO1_64BYTES", "64 bytes");
            }
        });

        Sama5Mcan0Rxfifo1Size = this.Config<int>("SAMA5_MCAN0_RXFIFO1_SIZE")
            .Prompt("MCAN0 RX FIFO1 size")
            .Default(4)
            .Range(static () => RuleValue.From("1"), static () => RuleValue.From("64"))
            .Help("Number of receive FIFO 1 elements for MCAN0.  Zero disables FIFO 1.");

        SelectedMcan0RxBufferElementSize = this.Choice<Mcan0RxBufferElementSize>(choice =>
        {
            choice.Prompt("MCAN0 RX buffer element size");
            choice.Default(Mcan0RxBufferElementSize.Value8bytes);

            choice.Option(Mcan0RxBufferElementSize.Value8bytes, "SAMA5_MCAN0_RXBUFFER_8BYTES", "8 bytes");

            if (SelectedMcan0Mode.Is(Mcan0Mode.Fd))
            {
                choice.Option(Mcan0RxBufferElementSize.Value12bytes, "SAMA5_MCAN0_RXBUFFER_12BYTES", "12 bytes");
            }

            if (SelectedMcan0Mode.Is(Mcan0Mode.Fd))
            {
                choice.Option(Mcan0RxBufferElementSize.Value16bytes, "SAMA5_MCAN0_RXBUFFER_16BYTES", "16 bytes");
            }

            if (SelectedMcan0Mode.Is(Mcan0Mode.Fd))
            {
                choice.Option(Mcan0RxBufferElementSize.Value20bytes, "SAMA5_MCAN0_RXBUFFER_20BYTES", "20 bytes");
            }

            if (SelectedMcan0Mode.Is(Mcan0Mode.Fd))
            {
                choice.Option(Mcan0RxBufferElementSize.Value24bytes, "SAMA5_MCAN0_RXBUFFER_24BYTES", "24 bytes");
            }

            if (SelectedMcan0Mode.Is(Mcan0Mode.Fd))
            {
                choice.Option(Mcan0RxBufferElementSize.Value32bytes, "SAMA5_MCAN0_RXBUFFER_32BYTES", "32 bytes");
            }

            if (SelectedMcan0Mode.Is(Mcan0Mode.Fd))
            {
                choice.Option(Mcan0RxBufferElementSize.Value48bytes, "SAMA5_MCAN0_RXBUFFER_48BYTES", "48 bytes");
            }

            if (SelectedMcan0Mode.Is(Mcan0Mode.Fd))
            {
                choice.Option(Mcan0RxBufferElementSize.Value64bytes, "SAMA5_MCAN0_RXBUFFER_64BYTES", "64 bytes");
            }
        });

        if (Symbols.Experimental.Value)
        {
            Sama5Mcan0DedicatedRxbufferSize = this.Config<int>("SAMA5_MCAN0_DEDICATED_RXBUFFER_SIZE")
                .Prompt("MCAN0 dedicated RX buffer size")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("64"))
                .Help("Number of dedicated RX buffer elements for MCAN0.\n\nNOTE: Dedicated RX buffers are not used in the current MCAN design.");
        }

        SelectedMcan0TxBufferElementSize = this.Choice<Mcan0TxBufferElementSize>(choice =>
        {
            choice.Prompt("MCAN0 TX buffer element size");
            choice.Default(Mcan0TxBufferElementSize.Value8bytes);

            choice.Option(Mcan0TxBufferElementSize.Value8bytes, "SAMA5_MCAN0_TXBUFFER_8BYTES", "8 bytes");

            if (SelectedMcan0Mode.Is(Mcan0Mode.Fd))
            {
                choice.Option(Mcan0TxBufferElementSize.Value12bytes, "SAMA5_MCAN0_TXBUFFER_12BYTES", "12 bytes");
            }

            if (SelectedMcan0Mode.Is(Mcan0Mode.Fd))
            {
                choice.Option(Mcan0TxBufferElementSize.Value16bytes, "SAMA5_MCAN0_TXBUFFER_16BYTES", "16 bytes");
            }

            if (SelectedMcan0Mode.Is(Mcan0Mode.Fd))
            {
                choice.Option(Mcan0TxBufferElementSize.Value20bytes, "SAMA5_MCAN0_TXBUFFER_20BYTES", "20 bytes");
            }

            if (SelectedMcan0Mode.Is(Mcan0Mode.Fd))
            {
                choice.Option(Mcan0TxBufferElementSize.Value24bytes, "SAMA5_MCAN0_TXBUFFER_24BYTES", "24 bytes");
            }

            if (SelectedMcan0Mode.Is(Mcan0Mode.Fd))
            {
                choice.Option(Mcan0TxBufferElementSize.Value32bytes, "SAMA5_MCAN0_TXBUFFER_32BYTES", "32 bytes");
            }

            if (SelectedMcan0Mode.Is(Mcan0Mode.Fd))
            {
                choice.Option(Mcan0TxBufferElementSize.Value48bytes, "SAMA5_MCAN0_TXBUFFER_48BYTES", "48 bytes");
            }

            if (SelectedMcan0Mode.Is(Mcan0Mode.Fd))
            {
                choice.Option(Mcan0TxBufferElementSize.Value64bytes, "SAMA5_MCAN0_TXBUFFER_64BYTES", "64 bytes");
            }
        });

        if (Symbols.Experimental.Value)
        {
            Sama5Mcan0DedicatedTxbufferSize = this.Config<int>("SAMA5_MCAN0_DEDICATED_TXBUFFER_SIZE")
                .Prompt("MCAN0 dedicated TX buffer size")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("32"))
                .Help("Number of dedicated TX buffer elements for MCAN0.\n\nNOTE: Dedicated TX buffers are not used in the current MCAN design.");
        }

        Sama5Mcan0TxfifoqSize = this.Config<int>("SAMA5_MCAN0_TXFIFOQ_SIZE")
            .Prompt("MCAN0 TX FIFO queue size")
            .Default(4)
            .Range(static () => RuleValue.From("1"), static () => RuleValue.From("32"))
            .Help("Number of dedicated TX buffer elements for MCAN0.");

        if (Symbols.Experimental.Value)
        {
            Sama5Mcan0TxeventfifoSize = this.Config<int>("SAMA5_MCAN0_TXEVENTFIFO_SIZE")
                .Prompt("MCAN0 TX event FIFO size")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("32"))
                .Help("Number of TX event FIFO elements for MCAN0.  Zero disables TX event FIFO.");
        }
    }
}

internal sealed class Sama5Mcan1DeviceDriverOptionsMenu : Menu
{
    public enum Mcan1Mode { Iso118981, Fd, FdBsw }
    public enum Mcan1RxFifo0ElementSize { Value8bytes, Value12bytes, Value16bytes, Value20bytes, Value24bytes, Value32bytes, Value48bytes, Value64bytes }
    public enum Mcan1RxFifo1ElementSize { Value8bytes, Value12bytes, Value16bytes, Value20bytes, Value24bytes, Value32bytes, Value48bytes, Value64bytes }
    public enum Mcan1RxBufferElementSize { Value8bytes, Value12bytes, Value16bytes, Value20bytes, Value24bytes, Value32bytes, Value48bytes, Value64bytes }
    public enum Mcan1TxBufferElementSize { Value8bytes, Value12bytes, Value16bytes, Value20bytes, Value24bytes, Value32bytes, Value48bytes, Value64bytes }
    public Choice<Mcan1Mode> SelectedMcan1Mode { get; private set; } = null!;
    public Config<bool> Sama5Mcan1Loopback { get; private set; } = null!;
    public Config<int> Sama5Mcan1Bitrate { get; private set; } = null!;
    public Config<int> Sama5Mcan1Propseg { get; private set; } = null!;
    public Config<int> Sama5Mcan1Phaseseg1 { get; private set; } = null!;
    public Config<int> Sama5Mcan1Phaseseg2 { get; private set; } = null!;
    public Config<int> Sama5Mcan1Sjw { get; private set; } = null!;
    public Config<int> Sama5Mcan1Fbitrate { get; private set; } = null!;
    public Config<int> Sama5Mcan1Fpropseg { get; private set; } = null!;
    public Config<int> Sama5Mcan1Fphaseseg1 { get; private set; } = null!;
    public Config<int> Sama5Mcan1Fphaseseg2 { get; private set; } = null!;
    public Config<int> Sama5Mcan1Fsjw { get; private set; } = null!;
    public Config<int> Sama5Mcan1Nstdfilters { get; private set; } = null!;
    public Config<int> Sama5Mcan1Nextfilters { get; private set; } = null!;
    public Choice<Mcan1RxFifo0ElementSize> SelectedMcan1RxFifo0ElementSize { get; private set; } = null!;
    public Config<int> Sama5Mcan1Rxfifo0Size { get; private set; } = null!;
    public Choice<Mcan1RxFifo1ElementSize> SelectedMcan1RxFifo1ElementSize { get; private set; } = null!;
    public Config<int> Sama5Mcan1Rxfifo1Size { get; private set; } = null!;
    public Choice<Mcan1RxBufferElementSize> SelectedMcan1RxBufferElementSize { get; private set; } = null!;
    public Config<int> Sama5Mcan1DedicatedRxbufferSize { get; private set; } = null!;
    public Choice<Mcan1TxBufferElementSize> SelectedMcan1TxBufferElementSize { get; private set; } = null!;
    public Config<int> Sama5Mcan1TxeventfifoSize { get; private set; } = null!;
    public Config<int> Sama5Mcan1DedicatedTxbufferSize { get; private set; } = null!;
    public Config<int> Sama5Mcan1TxfifoqSize { get; private set; } = null!;

    internal Sama5Mcan1DeviceDriverOptionsMenu() : base("MCAN1 device driver options")
    {
        SelectedMcan1Mode = this.Choice<Mcan1Mode>(choice =>
        {
            choice.Prompt("MCAN1 mode");
            choice.Default(Mcan1Mode.Iso118981);

            choice.Option(Mcan1Mode.Iso118981, "SAMA5_MCAN1_ISO11898_1", "ISO11898-1")
                .Help("Enable ISO11898-1 mode");

            if (Symbols.CanFd.Value)
            {
                choice.Option(Mcan1Mode.Fd, "SAMA5_MCAN1_FD", "FD")
                    .Help("Enable FD mode");
            }

            if (Symbols.CanFd.Value)
            {
                choice.Option(Mcan1Mode.FdBsw, "SAMA5_MCAN1_FD_BSW", "FD with fast bit rate switching")
                    .Help("Enable FD mode with fast bit rate switching mode.");
            }
        });

        Sama5Mcan1Loopback = this.Config<bool>("SAMA5_MCAN1_LOOPBACK")
            .Prompt("Enable MCAN1 loopback mode")
            .Default(false)
            .Help("Enable the MCAN1 local loopback mode for testing purposes.");

        Sama5Mcan1Bitrate = this.Config<int>("SAMA5_MCAN1_BITRATE")
            .Prompt("MCAN1 nominal bitrate")
            .Default(500000)
            .Help("MCAN1 bitrate in bits per second.  Required if SAMA5_MCAN1 is\ndefined.");

        Sama5Mcan1Propseg = this.Config<int>("SAMA5_MCAN1_PROPSEG")
            .Prompt("MCAN1 nominal PropSeg")
            .Default(3)
            .Range(static () => RuleValue.From("1"), static () => RuleValue.From("256"))
            .Help("The length of the bit time is Tquanta * (SyncSeg + PropSeg + PhaseSeg1 + PhaseSeg2).");

        Sama5Mcan1Phaseseg1 = this.Config<int>("SAMA5_MCAN1_PHASESEG1")
            .Prompt("MCAN1 nominal PhaseSeg1")
            .Default(8)
            .Range(static () => RuleValue.From("1"), static () => RuleValue.From("256"))
            .Help("The length of the bit time is Tquanta * (SyncSeg + PropSeg + PhaseSeg1 + PhaseSeg2).");

        Sama5Mcan1Phaseseg2 = this.Config<int>("SAMA5_MCAN1_PHASESEG2")
            .Prompt("MCAN1 nominal PhaseSeg2")
            .Default(4)
            .Range(static () => RuleValue.From("1"), static () => RuleValue.From("128"))
            .Help("The length of the bit time is Tquanta * (SyncSeg + PropSeg + PhaseSeg1 + PhaseSeg2).");

        Sama5Mcan1Sjw = this.Config<int>("SAMA5_MCAN1_SJW")
            .Prompt("MCAN1 nominal synchronization jump width")
            .Default(7)
            .Range(static () => RuleValue.From("1"), static () => RuleValue.From("128"))
            .Help("The duration of a synchronization jump is Tcan_clk x SJW.");

        Sama5Mcan1Fbitrate = this.Config<int>("SAMA5_MCAN1_FBITRATE")
            .Prompt("MCAN1 data bitrate")
            .Default(static () => Symbols.Sama5Mcan1Bitrate.Raw)
            .Help("MCAN1 bitrate in bits per second.  Required if SAMA5_MCAN1 is\ndefined.");

        Sama5Mcan1Fpropseg = this.Config<int>("SAMA5_MCAN1_FPROPSEG")
            .Prompt("MCAN1 data PropSeg")
            .Default(static () => Symbols.Sama5Mcan1Propseg.Raw)
            .Range(static () => RuleValue.From("1"), static () => RuleValue.From("63"))
            .Help("The length of the bit time is Tquanta * (SyncSeg + PropSeg + PhaseSeg1 + PhaseSeg2).");

        Sama5Mcan1Fphaseseg1 = this.Config<int>("SAMA5_MCAN1_FPHASESEG1")
            .Prompt("MCAN1 data PhaseSeg1")
            .Default(static () => Symbols.Sama5Mcan1Phaseseg1.Raw)
            .Range(static () => RuleValue.From("1"), static () => RuleValue.From("63"))
            .Help("The length of the bit time is Tquanta * (SyncSeg + PropSeg + PhaseSeg1 + PhaseSeg2).");

        Sama5Mcan1Fphaseseg2 = this.Config<int>("SAMA5_MCAN1_FPHASESEG2")
            .Prompt("MCAN1 data PhaseSeg2")
            .Default(static () => Symbols.Sama5Mcan1Phaseseg2.Raw)
            .Range(static () => RuleValue.From("1"), static () => RuleValue.From("63"))
            .Help("The length of the bit time is Tquanta * (SyncSeg + PropSeg + PhaseSeg1 + PhaseSeg2).");

        Sama5Mcan1Fsjw = this.Config<int>("SAMA5_MCAN1_FSJW")
            .Prompt("MCAN1 data synchronization jump width")
            .Default(static () => Symbols.Sama5Mcan1Sjw.Raw)
            .Range(static () => RuleValue.From("1"), static () => RuleValue.From("8"))
            .Help("The duration of a synchronization jump is Tcan_clk x FSJW.");

        Sama5Mcan1Nstdfilters = this.Config<int>("SAMA5_MCAN1_NSTDFILTERS")
            .Prompt("MCAN1 number of standard filters")
            .Default(8)
            .Range(static () => RuleValue.From("0"), static () => RuleValue.From("128"))
            .Help("Number of standard message ID filters.");

        if (Symbols.CanExtid.Value)
        {
            Sama5Mcan1Nextfilters = this.Config<int>("SAMA5_MCAN1_NEXTFILTERS")
                .Prompt("MCAN1 number of extended filters")
                .Default(8)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("64"))
                .Help("Number of extended message ID filters.");
        }

        SelectedMcan1RxFifo0ElementSize = this.Choice<Mcan1RxFifo0ElementSize>(choice =>
        {
            choice.Prompt("MCAN1 RX FIFO0 element size");
            choice.Default(Mcan1RxFifo0ElementSize.Value8bytes);

            choice.Option(Mcan1RxFifo0ElementSize.Value8bytes, "SAMA5_MCAN1_RXFIFO0_8BYTES", "8 bytes");

            if (SelectedMcan1Mode.Is(Mcan1Mode.Fd))
            {
                choice.Option(Mcan1RxFifo0ElementSize.Value12bytes, "SAMA5_MCAN1_RXFIFO0_12BYTES", "12 bytes");
            }

            if (SelectedMcan1Mode.Is(Mcan1Mode.Fd))
            {
                choice.Option(Mcan1RxFifo0ElementSize.Value16bytes, "SAMA5_MCAN1_RXFIFO0_16BYTES", "16 bytes");
            }

            if (SelectedMcan1Mode.Is(Mcan1Mode.Fd))
            {
                choice.Option(Mcan1RxFifo0ElementSize.Value20bytes, "SAMA5_MCAN1_RXFIFO0_20BYTES", "20 bytes");
            }

            if (SelectedMcan1Mode.Is(Mcan1Mode.Fd))
            {
                choice.Option(Mcan1RxFifo0ElementSize.Value24bytes, "SAMA5_MCAN1_RXFIFO0_24BYTES", "24 bytes");
            }

            if (SelectedMcan1Mode.Is(Mcan1Mode.Fd))
            {
                choice.Option(Mcan1RxFifo0ElementSize.Value32bytes, "SAMA5_MCAN1_RXFIFO0_32BYTES", "32 bytes");
            }

            if (SelectedMcan1Mode.Is(Mcan1Mode.Fd))
            {
                choice.Option(Mcan1RxFifo0ElementSize.Value48bytes, "SAMA5_MCAN1_RXFIFO0_48BYTES", "48 bytes");
            }

            if (SelectedMcan1Mode.Is(Mcan1Mode.Fd))
            {
                choice.Option(Mcan1RxFifo0ElementSize.Value64bytes, "SAMA5_MCAN1_RXFIFO0_64BYTES", "64 bytes");
            }
        });

        Sama5Mcan1Rxfifo0Size = this.Config<int>("SAMA5_MCAN1_RXFIFO0_SIZE")
            .Prompt("MCAN1 RX FIFO0 size")
            .Default(8)
            .Range(static () => RuleValue.From("1"), static () => RuleValue.From("64"))
            .Help("Number of receive FIFO 0 elements.  Zero disables FIFO 0.");

        SelectedMcan1RxFifo1ElementSize = this.Choice<Mcan1RxFifo1ElementSize>(choice =>
        {
            choice.Prompt("MCAN1 RX FIFO1 element size");
            choice.Default(Mcan1RxFifo1ElementSize.Value8bytes);

            choice.Option(Mcan1RxFifo1ElementSize.Value8bytes, "SAMA5_MCAN1_RXFIFO1_8BYTES", "8 bytes");

            if (SelectedMcan1Mode.Is(Mcan1Mode.Fd))
            {
                choice.Option(Mcan1RxFifo1ElementSize.Value12bytes, "SAMA5_MCAN1_RXFIFO1_12BYTES", "12 bytes");
            }

            if (SelectedMcan1Mode.Is(Mcan1Mode.Fd))
            {
                choice.Option(Mcan1RxFifo1ElementSize.Value16bytes, "SAMA5_MCAN1_RXFIFO1_16BYTES", "16 bytes");
            }

            if (SelectedMcan1Mode.Is(Mcan1Mode.Fd))
            {
                choice.Option(Mcan1RxFifo1ElementSize.Value20bytes, "SAMA5_MCAN1_RXFIFO1_20BYTES", "20 bytes");
            }

            if (SelectedMcan1Mode.Is(Mcan1Mode.Fd))
            {
                choice.Option(Mcan1RxFifo1ElementSize.Value24bytes, "SAMA5_MCAN1_RXFIFO1_24BYTES", "24 bytes");
            }

            if (SelectedMcan1Mode.Is(Mcan1Mode.Fd))
            {
                choice.Option(Mcan1RxFifo1ElementSize.Value32bytes, "SAMA5_MCAN1_RXFIFO1_32BYTES", "32 bytes");
            }

            if (SelectedMcan1Mode.Is(Mcan1Mode.Fd))
            {
                choice.Option(Mcan1RxFifo1ElementSize.Value48bytes, "SAMA5_MCAN1_RXFIFO1_48BYTES", "48 bytes");
            }

            if (SelectedMcan1Mode.Is(Mcan1Mode.Fd))
            {
                choice.Option(Mcan1RxFifo1ElementSize.Value64bytes, "SAMA5_MCAN1_RXFIFO1_64BYTES", "64 bytes");
            }
        });

        Sama5Mcan1Rxfifo1Size = this.Config<int>("SAMA5_MCAN1_RXFIFO1_SIZE")
            .Prompt("MCAN1 RX FIFO1 size")
            .Default(4)
            .Range(static () => RuleValue.From("1"), static () => RuleValue.From("64"))
            .Help("Number of receive FIFO 1 elements for MCAN1.  Zero disables FIFO 1.");

        SelectedMcan1RxBufferElementSize = this.Choice<Mcan1RxBufferElementSize>(choice =>
        {
            choice.Prompt("MCAN1 RX buffer element size");
            choice.Default(Mcan1RxBufferElementSize.Value8bytes);

            choice.Option(Mcan1RxBufferElementSize.Value8bytes, "SAMA5_MCAN1_RXBUFFER_8BYTES", "8 bytes");

            if (SelectedMcan1Mode.Is(Mcan1Mode.Fd))
            {
                choice.Option(Mcan1RxBufferElementSize.Value12bytes, "SAMA5_MCAN1_RXBUFFER_12BYTES", "12 bytes");
            }

            if (SelectedMcan1Mode.Is(Mcan1Mode.Fd))
            {
                choice.Option(Mcan1RxBufferElementSize.Value16bytes, "SAMA5_MCAN1_RXBUFFER_16BYTES", "16 bytes");
            }

            if (SelectedMcan1Mode.Is(Mcan1Mode.Fd))
            {
                choice.Option(Mcan1RxBufferElementSize.Value20bytes, "SAMA5_MCAN1_RXBUFFER_20BYTES", "20 bytes");
            }

            if (SelectedMcan1Mode.Is(Mcan1Mode.Fd))
            {
                choice.Option(Mcan1RxBufferElementSize.Value24bytes, "SAMA5_MCAN1_RXBUFFER_24BYTES", "24 bytes");
            }

            if (SelectedMcan1Mode.Is(Mcan1Mode.Fd))
            {
                choice.Option(Mcan1RxBufferElementSize.Value32bytes, "SAMA5_MCAN1_RXBUFFER_32BYTES", "32 bytes");
            }

            if (SelectedMcan1Mode.Is(Mcan1Mode.Fd))
            {
                choice.Option(Mcan1RxBufferElementSize.Value48bytes, "SAMA5_MCAN1_RXBUFFER_48BYTES", "48 bytes");
            }

            if (SelectedMcan1Mode.Is(Mcan1Mode.Fd))
            {
                choice.Option(Mcan1RxBufferElementSize.Value64bytes, "SAMA5_MCAN1_RXBUFFER_64BYTES", "64 bytes");
            }
        });

        if (Symbols.Experimental.Value)
        {
            Sama5Mcan1DedicatedRxbufferSize = this.Config<int>("SAMA5_MCAN1_DEDICATED_RXBUFFER_SIZE")
                .Prompt("MCAN1 dedicated RX buffer size")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("64"))
                .Help("Number of dedicated RX buffer elements for MCAN1.\n\nNOTE: Dedicated RX buffers are not used in the current MCAN design.");
        }

        SelectedMcan1TxBufferElementSize = this.Choice<Mcan1TxBufferElementSize>(choice =>
        {
            choice.Prompt("MCAN1 TX buffer element size");
            choice.Default(Mcan1TxBufferElementSize.Value8bytes);

            choice.Option(Mcan1TxBufferElementSize.Value8bytes, "SAMA5_MCAN1_TXBUFFER_8BYTES", "8 bytes");

            if (SelectedMcan1Mode.Is(Mcan1Mode.Fd))
            {
                choice.Option(Mcan1TxBufferElementSize.Value12bytes, "SAMA5_MCAN1_TXBUFFER_12BYTES", "12 bytes");
            }

            if (SelectedMcan1Mode.Is(Mcan1Mode.Fd))
            {
                choice.Option(Mcan1TxBufferElementSize.Value16bytes, "SAMA5_MCAN1_TXBUFFER_16BYTES", "16 bytes");
            }

            if (SelectedMcan1Mode.Is(Mcan1Mode.Fd))
            {
                choice.Option(Mcan1TxBufferElementSize.Value20bytes, "SAMA5_MCAN1_TXBUFFER_20BYTES", "20 bytes");
            }

            if (SelectedMcan1Mode.Is(Mcan1Mode.Fd))
            {
                choice.Option(Mcan1TxBufferElementSize.Value24bytes, "SAMA5_MCAN1_TXBUFFER_24BYTES", "24 bytes");
            }

            if (SelectedMcan1Mode.Is(Mcan1Mode.Fd))
            {
                choice.Option(Mcan1TxBufferElementSize.Value32bytes, "SAMA5_MCAN1_TXBUFFER_32BYTES", "32 bytes");
            }

            if (SelectedMcan1Mode.Is(Mcan1Mode.Fd))
            {
                choice.Option(Mcan1TxBufferElementSize.Value48bytes, "SAMA5_MCAN1_TXBUFFER_48BYTES", "48 bytes");
            }

            if (SelectedMcan1Mode.Is(Mcan1Mode.Fd))
            {
                choice.Option(Mcan1TxBufferElementSize.Value64bytes, "SAMA5_MCAN1_TXBUFFER_64BYTES", "64 bytes");
            }
        });

        if (Symbols.Experimental.Value)
        {
            Sama5Mcan1TxeventfifoSize = this.Config<int>("SAMA5_MCAN1_TXEVENTFIFO_SIZE")
                .Prompt("MCAN1 TX event FIFO size")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("32"))
                .Help("Number of TX event FIFO elements for MCAN1.  Zero disables TX event FIFO.");
        }

        if (Symbols.Experimental.Value)
        {
            Sama5Mcan1DedicatedTxbufferSize = this.Config<int>("SAMA5_MCAN1_DEDICATED_TXBUFFER_SIZE")
                .Prompt("MCAN1 dedicated TX buffer size")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("32"))
                .Help("Number of dedicated TX buffer elements for MCAN1.\n\nNOTE: Dedicated TX buffers are not used in the current MCAN design.");
        }

        Sama5Mcan1TxfifoqSize = this.Config<int>("SAMA5_MCAN1_TXFIFOQ_SIZE")
            .Prompt("MCAN1 TX FIFO queue")
            .Default(4)
            .Range(static () => RuleValue.From("1"), static () => RuleValue.From("32"))
            .Help("Number of dedicated TX buffer elements for MCAN1.");
    }
}

internal sealed class Sama5Emac0DeviceDriverOptionsMenu : Menu
{
    public enum PhyInterface { Mii, Rmii }
    public Config<int> Sama5Emac0Nrxbuffers { get; private set; } = null!;
    public Config<int> Sama5Emac0Ntxbuffers { get; private set; } = null!;
    public Config<int> Sama5Emac0Phyaddr { get; private set; } = null!;
    public Config<bool> Sama5Emac0Phyinit { get; private set; } = null!;
    public Choice<PhyInterface> SelectedPhyInterface { get; private set; } = null!;
    public Config<bool> Sama5Emac0Clause45 { get; private set; } = null!;
    public Config<bool> Sama5Emac0Autoneg { get; private set; } = null!;
    public Config<bool> Sama5Emac0Ethfd { get; private set; } = null!;
    public Config<bool> Sama5Emac0Eth100mbps { get; private set; } = null!;
    public Config<int> Sama5Emac0Physr { get; private set; } = null!;
    public Config<bool> Sama5Emac0PhysrAltconfig { get; private set; } = null!;
    public Config<Hex> Sama5Emac0PhysrAltmode { get; private set; } = null!;
    public Config<Hex> Sama5Emac0Physr10hd { get; private set; } = null!;
    public Config<Hex> Sama5Emac0Physr100hd { get; private set; } = null!;
    public Config<Hex> Sama5Emac0Physr10fd { get; private set; } = null!;
    public Config<Hex> Sama5Emac0Physr100fd { get; private set; } = null!;
    public Config<Hex> Sama5Emac0PhysrSpeed { get; private set; } = null!;
    public Config<Hex> Sama5Emac0Physr100mbps { get; private set; } = null!;
    public Config<Hex> Sama5Emac0PhysrMode { get; private set; } = null!;
    public Config<Hex> Sama5Emac0PhysrFullduplex { get; private set; } = null!;

    internal Sama5Emac0DeviceDriverOptionsMenu() : base("EMAC0 device driver options")
    {
        Sama5Emac0Nrxbuffers = this.Config<int>("SAMA5_EMAC0_NRXBUFFERS")
            .Prompt("Number of RX buffers")
            .Default(16)
            .Help("EMAC buffer memory is segmented into 128 byte units (not\nconfigurable).  This setting provides the number of such 128 byte\nunits used for reception.  This is also equal to the number of RX\ndescriptors that will be allocated  The selected value must be an\neven power of 2.");

        Sama5Emac0Ntxbuffers = this.Config<int>("SAMA5_EMAC0_NTXBUFFERS")
            .Prompt("Number of TX buffers")
            .Default(8)
            .Help("EMAC buffer memory is segmented into full Ethernet packets (size\nNET_BUFSIZE bytes).  This setting provides the number of such packets\nthat can be in flight.  This is also equal to the number of TX\ndescriptors that will be allocated.");

        Sama5Emac0Phyaddr = this.Config<int>("SAMA5_EMAC0_PHYADDR")
            .Prompt("PHY address")
            .Default(1)
            .Help("The 5-bit address of the PHY on the board.  Default: 1");

        Sama5Emac0Phyinit = this.Config<bool>("SAMA5_EMAC0_PHYINIT")
            .Prompt("Board-specific PHY Initialization")
            .Default(false)
            .Help("Some boards require specialized initialization of the PHY before it can be used.\nThis may include such things as configuring GPIOs, resetting the PHY, etc.  If\nSAMA5_EMAC0_PHYINIT is defined in the configuration then the board specific logic must\nprovide sam_phyinitialize();  The SAMA5 EMAC driver will call this function\none time before it first uses the PHY.");

        SelectedPhyInterface = this.Choice<PhyInterface>(choice =>
        {
            choice.Prompt("PHY interface");
            choice.Default(PhyInterface.Mii);

            choice.Option(PhyInterface.Mii, "SAMA5_EMAC0_MII", "MII")
                .Help("Support Ethernet MII interface (vs RMII).");

            if (!Symbols.ArchChipSam4e.Value)
            {
                choice.Option(PhyInterface.Rmii, "SAMA5_EMAC0_RMII", "RMII")
                    .Help("Support Ethernet RMII interface (vs MII).");
            }
        });

        if (SelectedPhyInterface.Is(PhyInterface.Mii))
        {
            Sama5Emac0Clause45 = this.Config<bool>("SAMA5_EMAC0_CLAUSE45")
                .Prompt("Clause 45 MII")
                .Help("MDIO was originally defined in Clause 22 of IEEE RFC802.3. In the\noriginal specification, a single MDIO interface is able to access up\nto 32 registers in 32 different PHY devices.  To meet the needs the\nexpanding needs of 10-Gigabit Ethernet devices, Clause 45 of the\n802.3ae specification provided the following additions to MDIO:\n\n- Ability to access 65,536 registers in 32 different devices on\n  32 different ports\n- Additional OP-code and ST-code for Indirect Address register\n  access for 10 Gigabit Ethernet\n- End-to-end fault signaling\n- Multiple loopback points\n- Low voltage electrical specification\n\nBy default, Clause 22 PHYs will be supported unless this option is\nselected.");
        }

        Sama5Emac0Autoneg = this.Config<bool>("SAMA5_EMAC0_AUTONEG")
            .Prompt("Use autonegotiation")
            .Default(true)
            .Help("Use PHY autonegotiation to determine speed and mode");

        if (!Sama5Emac0Autoneg.Value)
        {
            Sama5Emac0Ethfd = this.Config<bool>("SAMA5_EMAC0_ETHFD")
                .Prompt("Full duplex")
                .Default(false)
                .Help("If SAMA5_EMAC0_AUTONEG is not defined, then this may be defined to select full duplex\nmode. Default: half-duplex");
        }

        if (!Sama5Emac0Autoneg.Value)
        {
            Sama5Emac0Eth100mbps = this.Config<bool>("SAMA5_EMAC0_ETH100MBPS")
                .Prompt("100 Mbps")
                .Default(false)
                .Help("If SAMA5_EMAC0_AUTONEG is not defined, then this may be defined to select 100 MBps\nspeed.  Default: 10 Mbps");
        }

        if (Sama5Emac0Autoneg.Value)
        {
            Sama5Emac0Physr = this.Config<int>("SAMA5_EMAC0_PHYSR")
                .Prompt("PHY Status Register Address (decimal)")
                .Help("This must be provided if SAMA5_EMAC0_AUTONEG is defined.  The PHY status register\naddress may diff from PHY to PHY.  This configuration sets the address of\nthe PHY status register.");
        }

        if (Sama5Emac0Autoneg.Value)
        {
            Sama5Emac0PhysrAltconfig = this.Config<bool>("SAMA5_EMAC0_PHYSR_ALTCONFIG")
                .Prompt("PHY Status Alternate Bit Layout")
                .Default(false)
                .Help("Different PHYs present speed and mode information in different ways.  Some\nwill present separate information for speed and mode (this is the default).\nThose PHYs, for example, may provide a 10/100 Mbps indication and a separate\nfull/half duplex indication. This options selects an alternative representation\nwhere speed and mode information are combined.  This might mean, for example,\nseparate bits for 10HD, 100HD, 10FD and 100FD.");
        }

        if (Sama5Emac0Autoneg.Value)
        {
            if (Sama5Emac0PhysrAltconfig.Value)
            {
                Sama5Emac0PhysrAltmode = this.Config<Hex>("SAMA5_EMAC0_PHYSR_ALTMODE")
                    .Prompt("PHY Mode Mask")
                    .Help("This must be provided if SAMA5_EMAC0_AUTONEG is defined.  This provide bit mask\nfor isolating the speed and full/half duplex mode bits.");

                Sama5Emac0Physr10hd = this.Config<Hex>("SAMA5_EMAC0_PHYSR_10HD")
                    .Prompt("10MBase-T Half Duplex Value")
                    .Help("This must be provided if SAMA5_EMAC0_AUTONEG is defined.  This is the value\nunder the bit mask that represents the 10Mbps, half duplex setting.");

                Sama5Emac0Physr100hd = this.Config<Hex>("SAMA5_EMAC0_PHYSR_100HD")
                    .Prompt("100Base-T Half Duplex Value")
                    .Help("This must be provided if SAMA5_EMAC0_AUTONEG is defined.  This is the value\nunder the bit mask that represents the 100Mbps, half duplex setting.");

                Sama5Emac0Physr10fd = this.Config<Hex>("SAMA5_EMAC0_PHYSR_10FD")
                    .Prompt("10Base-T Full Duplex Value")
                    .Help("This must be provided if SAMA5_EMAC0_AUTONEG is defined.  This is the value\nunder the bit mask that represents the 10Mbps, full duplex setting.");

                Sama5Emac0Physr100fd = this.Config<Hex>("SAMA5_EMAC0_PHYSR_100FD")
                    .Prompt("100Base-T Full Duplex Value")
                    .Help("This must be provided if SAMA5_EMAC0_AUTONEG is defined.  This is the value\nunder the bit mask that represents the 100Mbps, full duplex setting.");
            }

            if (!Sama5Emac0PhysrAltconfig.Value)
            {
                Sama5Emac0PhysrSpeed = this.Config<Hex>("SAMA5_EMAC0_PHYSR_SPEED")
                    .Prompt("PHY Speed Mask")
                    .Help("This must be provided if SAMA5_EMAC0_AUTONEG is defined.  This provides bit mask\nfor isolating the 10 or 100MBps speed indication.");

                Sama5Emac0Physr100mbps = this.Config<Hex>("SAMA5_EMAC0_PHYSR_100MBPS")
                    .Prompt("PHY 100Mbps Speed Value")
                    .Help("This must be provided if SAMA5_EMAC0_AUTONEG is defined.  This provides the value\nof the speed bit(s) indicating 100MBps speed.");

                Sama5Emac0PhysrMode = this.Config<Hex>("SAMA5_EMAC0_PHYSR_MODE")
                    .Prompt("PHY Mode Mask")
                    .Help("This must be provided if SAMA5_EMAC0_AUTONEG is defined.  This provides the\nbit mask for isolating the full or half duplex mode bits.");

                Sama5Emac0PhysrFullduplex = this.Config<Hex>("SAMA5_EMAC0_PHYSR_FULLDUPLEX")
                    .Prompt("PHY Full Duplex Mode Value")
                    .Help("This must be provided if SAMA5_EMAC0_AUTONEG is defined.  This provides the\nvalue of the mode bits indicating full duplex mode.");
            }
        }
    }
}

internal sealed class Sama5Emac1DeviceDriverOptionsMenu : Menu
{
    public enum PhyInterface { Mii, Rmii }
    public Config<int> Sama5Emac1Nrxbuffers { get; private set; } = null!;
    public Config<int> Sama5Emac1Ntxbuffers { get; private set; } = null!;
    public Config<int> Sama5Emac1Phyaddr { get; private set; } = null!;
    public Config<bool> Sama5Emac1Phyinit { get; private set; } = null!;
    public Choice<PhyInterface> SelectedPhyInterface { get; private set; } = null!;
    public Config<bool> Sama5Emac1Clause45 { get; private set; } = null!;
    public Config<bool> Sama5Emac1Autoneg { get; private set; } = null!;
    public Config<bool> Sama5Emac1Ethfd { get; private set; } = null!;
    public Config<bool> Sama5Emac1Eth100mbps { get; private set; } = null!;
    public Config<int> Sama5Emac1Physr { get; private set; } = null!;
    public Config<bool> Sama5Emac1PhysrAltconfig { get; private set; } = null!;
    public Config<Hex> Sama5Emac1PhysrAltmode { get; private set; } = null!;
    public Config<Hex> Sama5Emac1Physr10hd { get; private set; } = null!;
    public Config<Hex> Sama5Emac1Physr100hd { get; private set; } = null!;
    public Config<Hex> Sama5Emac1Physr10fd { get; private set; } = null!;
    public Config<Hex> Sama5Emac1Physr100fd { get; private set; } = null!;
    public Config<Hex> Sama5Emac1PhysrSpeed { get; private set; } = null!;
    public Config<Hex> Sama5Emac1Physr100mbps { get; private set; } = null!;
    public Config<Hex> Sama5Emac1PhysrMode { get; private set; } = null!;
    public Config<Hex> Sama5Emac1PhysrFullduplex { get; private set; } = null!;

    internal Sama5Emac1DeviceDriverOptionsMenu() : base("EMAC1 device driver options")
    {
        Sama5Emac1Nrxbuffers = this.Config<int>("SAMA5_EMAC1_NRXBUFFERS")
            .Prompt("Number of RX buffers")
            .Default(16)
            .Help("EMAC buffer memory is segmented into 128 byte units (not\nconfigurable).  This setting provides the number of such 128 byte\nunits used for reception.  This is also equal to the number of RX\ndescriptors that will be allocated  The selected value must be an\neven power of 2.");

        Sama5Emac1Ntxbuffers = this.Config<int>("SAMA5_EMAC1_NTXBUFFERS")
            .Prompt("Number of TX buffers")
            .Default(8)
            .Help("EMAC buffer memory is segmented into full Ethernet packets (size\nNET_BUFSIZE bytes).  This setting provides the number of such packets\nthat can be in flight.  This is also equal to the number of TX\ndescriptors that will be allocated.");

        Sama5Emac1Phyaddr = this.Config<int>("SAMA5_EMAC1_PHYADDR")
            .Prompt("PHY address")
            .Default(1)
            .Help("The 5-bit address of the PHY on the board.  Default: 1");

        Sama5Emac1Phyinit = this.Config<bool>("SAMA5_EMAC1_PHYINIT")
            .Prompt("Board-specific PHY Initialization")
            .Default(false)
            .Help("Some boards require specialized initialization of the PHY before it can be used.\nThis may include such things as configuring GPIOs, resetting the PHY, etc.  If\nSAMA5_EMAC1_PHYINIT is defined in the configuration then the board specific logic must\nprovide sam_phyinitialize();  The SAMA5 EMAC driver will call this function\none time before it first uses the PHY.");

        SelectedPhyInterface = this.Choice<PhyInterface>(choice =>
        {
            choice.Prompt("PHY interface");
            choice.Default(PhyInterface.Mii);

            choice.Option(PhyInterface.Mii, "SAMA5_EMAC1_MII", "MII")
                .Help("Support Ethernet MII interface (vs RMII).");

            if (!Symbols.ArchChipSam4e.Value)
            {
                choice.Option(PhyInterface.Rmii, "SAMA5_EMAC1_RMII", "RMII")
                    .Help("Support Ethernet RMII interface (vs MII).");
            }
        });

        if (SelectedPhyInterface.Is(PhyInterface.Mii))
        {
            Sama5Emac1Clause45 = this.Config<bool>("SAMA5_EMAC1_CLAUSE45")
                .Prompt("Clause 45 MII")
                .Help("MDIO was originally defined in Clause 22 of IEEE RFC802.3. In the\noriginal specification, a single MDIO interface is able to access up\nto 32 registers in 32 different PHY devices.  To meet the needs the\nexpanding needs of 10-Gigabit Ethernet devices, Clause 45 of the\n802.3ae specification provided the following additions to MDIO:\n\n- Ability to access 65,536 registers in 32 different devices on\n  32 different ports\n- Additional OP-code and ST-code for Indirect Address register\n  access for 10 Gigabit Ethernet\n- End-to-end fault signaling\n- Multiple loopback points\n- Low voltage electrical specification\n\nBy default, Clause 22 PHYs will be supported unless this option is\nselected.");
        }

        Sama5Emac1Autoneg = this.Config<bool>("SAMA5_EMAC1_AUTONEG")
            .Prompt("Use autonegotiation")
            .Default(true)
            .Help("Use PHY autonegotiation to determine speed and mode");

        if (!Sama5Emac1Autoneg.Value)
        {
            Sama5Emac1Ethfd = this.Config<bool>("SAMA5_EMAC1_ETHFD")
                .Prompt("Full duplex")
                .Default(false)
                .Help("If SAMA5_EMAC1_AUTONEG is not defined, then this may be defined to select full duplex\nmode. Default: half-duplex");
        }

        if (!Sama5Emac1Autoneg.Value)
        {
            Sama5Emac1Eth100mbps = this.Config<bool>("SAMA5_EMAC1_ETH100MBPS")
                .Prompt("100 Mbps")
                .Default(false)
                .Help("If SAMA5_EMAC1_AUTONEG is not defined, then this may be defined to select 100 MBps\nspeed.  Default: 10 Mbps");
        }

        if (Sama5Emac1Autoneg.Value)
        {
            Sama5Emac1Physr = this.Config<int>("SAMA5_EMAC1_PHYSR")
                .Prompt("PHY Status Register Address (decimal)")
                .Help("This must be provided if SAMA5_EMAC1_AUTONEG is defined.  The PHY status register\naddress may diff from PHY to PHY.  This configuration sets the address of\nthe PHY status register.");
        }

        if (Sama5Emac1Autoneg.Value)
        {
            Sama5Emac1PhysrAltconfig = this.Config<bool>("SAMA5_EMAC1_PHYSR_ALTCONFIG")
                .Prompt("PHY Status Alternate Bit Layout")
                .Default(false)
                .Help("Different PHYs present speed and mode information in different ways.  Some\nwill present separate information for speed and mode (this is the default).\nThose PHYs, for example, may provide a 10/100 Mbps indication and a separate\nfull/half duplex indication. This options selects an alternative representation\nwhere speed and mode information are combined.  This might mean, for example,\nseparate bits for 10HD, 100HD, 10FD and 100FD.");
        }

        if (Sama5Emac1Autoneg.Value)
        {
            if (Sama5Emac1PhysrAltconfig.Value)
            {
                Sama5Emac1PhysrAltmode = this.Config<Hex>("SAMA5_EMAC1_PHYSR_ALTMODE")
                    .Prompt("PHY Mode Mask")
                    .Help("This must be provided if SAMA5_EMAC1_AUTONEG is defined.  This provide bit mask\nfor isolating the speed and full/half duplex mode bits.");

                Sama5Emac1Physr10hd = this.Config<Hex>("SAMA5_EMAC1_PHYSR_10HD")
                    .Prompt("10MBase-T Half Duplex Value")
                    .Help("This must be provided if SAMA5_EMAC1_AUTONEG is defined.  This is the value\nunder the bit mask that represents the 10Mbps, half duplex setting.");

                Sama5Emac1Physr100hd = this.Config<Hex>("SAMA5_EMAC1_PHYSR_100HD")
                    .Prompt("100Base-T Half Duplex Value")
                    .Help("This must be provided if SAMA5_EMAC1_AUTONEG is defined.  This is the value\nunder the bit mask that represents the 100Mbps, half duplex setting.");

                Sama5Emac1Physr10fd = this.Config<Hex>("SAMA5_EMAC1_PHYSR_10FD")
                    .Prompt("10Base-T Full Duplex Value")
                    .Help("This must be provided if SAMA5_EMAC1_AUTONEG is defined.  This is the value\nunder the bit mask that represents the 10Mbps, full duplex setting.");

                Sama5Emac1Physr100fd = this.Config<Hex>("SAMA5_EMAC1_PHYSR_100FD")
                    .Prompt("100Base-T Full Duplex Value")
                    .Help("This must be provided if SAMA5_EMAC1_AUTONEG is defined.  This is the value\nunder the bit mask that represents the 100Mbps, full duplex setting.");
            }

            if (!Sama5Emac1PhysrAltconfig.Value)
            {
                Sama5Emac1PhysrSpeed = this.Config<Hex>("SAMA5_EMAC1_PHYSR_SPEED")
                    .Prompt("PHY Speed Mask")
                    .Help("This must be provided if SAMA5_EMAC1_AUTONEG is defined.  This provides bit mask\nfor isolating the 10 or 100MBps speed indication.");

                Sama5Emac1Physr100mbps = this.Config<Hex>("SAMA5_EMAC1_PHYSR_100MBPS")
                    .Prompt("PHY 100Mbps Speed Value")
                    .Help("This must be provided if SAMA5_EMAC1_AUTONEG is defined.  This provides the value\nof the speed bit(s) indicating 100MBps speed.");

                Sama5Emac1PhysrMode = this.Config<Hex>("SAMA5_EMAC1_PHYSR_MODE")
                    .Prompt("PHY Mode Mask")
                    .Help("This must be provided if SAMA5_EMAC1_AUTONEG is defined.  This provide bit mask\nfor isolating the full or half duplex mode bits.");

                Sama5Emac1PhysrFullduplex = this.Config<Hex>("SAMA5_EMAC1_PHYSR_FULLDUPLEX")
                    .Prompt("PHY Full Duplex Mode Value")
                    .Help("This must be provided if SAMA5_EMAC1_AUTONEG is defined.  This provides the\nvalue of the mode bits indicating full duplex mode.");
            }
        }
    }
}

internal sealed class Sama5AdcChannelSelectionMenu : Menu
{
    public Config<bool> Sama5AdcChan0 { get; private set; } = null!;
    public Config<bool> Sama5AdcChan1 { get; private set; } = null!;
    public Config<bool> Sama5AdcChan2 { get; private set; } = null!;
    public Config<bool> Sama5AdcChan3 { get; private set; } = null!;
    public Config<bool> Sama5AdcChan4 { get; private set; } = null!;
    public Config<bool> Sama5AdcChan5 { get; private set; } = null!;
    public Config<bool> Sama5AdcChan6 { get; private set; } = null!;
    public Config<bool> Sama5AdcChan7 { get; private set; } = null!;
    public Config<bool> Sama5AdcChan8 { get; private set; } = null!;
    public Config<bool> Sama5AdcChan9 { get; private set; } = null!;
    public Config<bool> Sama5AdcChan10 { get; private set; } = null!;
    public Config<bool> Sama5AdcChan11 { get; private set; } = null!;

    internal Sama5AdcChannelSelectionMenu() : base("ADC Channel selection")
    {
        if (!Symbols.Sama5Tsd.Value)
        {
            Sama5AdcChan0 = this.Config<bool>("SAMA5_ADC_CHAN0")
                .Prompt("Channel 0")
                .Default(false)
                .Help("Enable ADC sampling on ADC channel 0");
            if (Symbols.Sama5AdcChan0.Value)
            {
                Symbols.Sama5AdcHaveChan.Value = true;
            }
        }

        if (!Symbols.Sama5Tsd.Value)
        {
            Sama5AdcChan1 = this.Config<bool>("SAMA5_ADC_CHAN1")
                .Prompt("Channel 1")
                .Default(false)
                .Help("Enable ADC sampling on ADC channel 1");
            if (Symbols.Sama5AdcChan1.Value)
            {
                Symbols.Sama5AdcHaveChan.Value = true;
            }
        }

        if (!Symbols.Sama5Tsd.Value)
        {
            Sama5AdcChan2 = this.Config<bool>("SAMA5_ADC_CHAN2")
                .Prompt("Channel 2")
                .Default(false)
                .Help("Enable ADC sampling on ADC channel 2");
            if (Symbols.Sama5AdcChan2.Value)
            {
                Symbols.Sama5AdcHaveChan.Value = true;
            }
        }

        if (!Symbols.Sama5Tsd.Value)
        {
            Sama5AdcChan3 = this.Config<bool>("SAMA5_ADC_CHAN3")
                .Prompt("Channel 3")
                .Default(false)
                .Help("Enable ADC sampling on ADC channel 3");
            if (Symbols.Sama5AdcChan3.Value)
            {
                Symbols.Sama5AdcHaveChan.Value = true;
            }
        }

        if (!Symbols.Sama5Tsd.Value || !Symbols.Sama5Tsd5Wire.Value)
        {
            Sama5AdcChan4 = this.Config<bool>("SAMA5_ADC_CHAN4")
                .Prompt("Channel 4")
                .Default(false)
                .Help("Enable ADC sampling on ADC channel 4");
            if (Symbols.Sama5AdcChan4.Value)
            {
                Symbols.Sama5AdcHaveChan.Value = true;
            }
        }

        Sama5AdcChan5 = this.Config<bool>("SAMA5_ADC_CHAN5")
            .Prompt("Channel 5")
            .Default(false)
            .Help("Enable ADC sampling on ADC channel 5");
        if (Symbols.Sama5AdcChan5.Value)
        {
            Symbols.Sama5AdcHaveChan.Value = true;
        }

        Sama5AdcChan6 = this.Config<bool>("SAMA5_ADC_CHAN6")
            .Prompt("Channel 6")
            .Default(false)
            .Help("Enable ADC sampling on ADC channel 6");
        if (Symbols.Sama5AdcChan6.Value)
        {
            Symbols.Sama5AdcHaveChan.Value = true;
        }

        Sama5AdcChan7 = this.Config<bool>("SAMA5_ADC_CHAN7")
            .Prompt("Channel 7")
            .Default(false)
            .Help("Enable ADC sampling on ADC channel 7");
        if (Symbols.Sama5AdcChan7.Value)
        {
            Symbols.Sama5AdcHaveChan.Value = true;
        }

        Sama5AdcChan8 = this.Config<bool>("SAMA5_ADC_CHAN8")
            .Prompt("Channel 8")
            .Default(false)
            .Help("Enable ADC sampling on ADC channel 8");
        if (Symbols.Sama5AdcChan8.Value)
        {
            Symbols.Sama5AdcHaveChan.Value = true;
        }

        Sama5AdcChan9 = this.Config<bool>("SAMA5_ADC_CHAN9")
            .Prompt("Channel 9")
            .Default(false)
            .Help("Enable ADC sampling on ADC channel 9");
        if (Symbols.Sama5AdcChan9.Value)
        {
            Symbols.Sama5AdcHaveChan.Value = true;
        }

        Sama5AdcChan10 = this.Config<bool>("SAMA5_ADC_CHAN10")
            .Prompt("Channel 10")
            .Default(false)
            .Help("Enable ADC sampling on ADC channel 10");
        if (Symbols.Sama5AdcChan10.Value)
        {
            Symbols.Sama5AdcHaveChan.Value = true;
        }

        Sama5AdcChan11 = this.Config<bool>("SAMA5_ADC_CHAN11")
            .Prompt("Channel 11")
            .Default(false)
            .Help("Enable ADC sampling on ADC channel 11");
        if (Symbols.Sama5AdcChan11.Value)
        {
            Symbols.Sama5AdcHaveChan.Value = true;
        }
    }
}

internal sealed class Sama5ChannelGainMenu : Menu
{
    public Config<int> Sama5AdcGain0 { get; private set; } = null!;
    public Config<int> Sama5AdcGain1 { get; private set; } = null!;
    public Config<int> Sama5AdcGain2 { get; private set; } = null!;
    public Config<int> Sama5AdcGain3 { get; private set; } = null!;
    public Config<int> Sama5AdcGain4 { get; private set; } = null!;
    public Config<int> Sama5AdcGain5 { get; private set; } = null!;
    public Config<int> Sama5AdcGain6 { get; private set; } = null!;
    public Config<int> Sama5AdcGain7 { get; private set; } = null!;
    public Config<int> Sama5AdcGain8 { get; private set; } = null!;
    public Config<int> Sama5AdcGain9 { get; private set; } = null!;
    public Config<int> Sama5AdcGain10 { get; private set; } = null!;
    public Config<int> Sama5AdcGain11 { get; private set; } = null!;

    internal Sama5ChannelGainMenu() : base("Channel gain")
    {
        if (Symbols.Sama5AdcChan0.Value)
        {
            Sama5AdcGain0 = this.Config<int>("SAMA5_ADC_GAIN0")
                .Prompt("Channel 0 gain")
                .Default(1)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("3"))
                .Help("Valid gain settings are {0, 1, 2, 3} which may be interpreted as\neither {1, 1, 2, 4} if the channel is configured for single ended\nmode or as {0.5, 1, 2, 2} if the channel is configured for\ndifferential mode.");
        }

        if (Symbols.Sama5AdcChan1.Value)
        {
            Sama5AdcGain1 = this.Config<int>("SAMA5_ADC_GAIN1")
                .Prompt("Channel 1 gain")
                .Default(1)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("3"))
                .Help("Valid gain settings are {0, 1, 2, 3} which may be interpreted as\neither {1, 1, 2, 4} if the channel is configured for single ended\nmode or as {0.5, 1, 2, 2} if the channel is configured for\ndifferential mode.");
        }

        if (Symbols.Sama5AdcChan2.Value)
        {
            Sama5AdcGain2 = this.Config<int>("SAMA5_ADC_GAIN2")
                .Prompt("Channel 2 gain")
                .Default(1)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("3"))
                .Help("Valid gain settings are {0, 1, 2, 3} which may be interpreted as\neither {1, 1, 2, 4} if the channel is configured for single ended\nmode or as {0.5, 1, 2, 2} if the channel is configured for\ndifferential mode.");
        }

        if (Symbols.Sama5AdcChan3.Value)
        {
            Sama5AdcGain3 = this.Config<int>("SAMA5_ADC_GAIN3")
                .Prompt("Channel 3 gain")
                .Default(1)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("3"))
                .Help("Valid gain settings are {0, 1, 2, 3} which may be interpreted as\neither {1, 1, 2, 4} if the channel is configured for single ended\nmode or as {0.5, 1, 2, 2} if the channel is configured for\ndifferential mode.");
        }

        if (Symbols.Sama5AdcChan4.Value)
        {
            Sama5AdcGain4 = this.Config<int>("SAMA5_ADC_GAIN4")
                .Prompt("Channel 4 gain")
                .Default(1)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("3"))
                .Help("Valid gain settings are {0, 1, 2, 3} which may be interpreted as\neither {1, 1, 2, 4} if the channel is configured for single ended\nmode or as {0.5, 1, 2, 2} if the channel is configured for\ndifferential mode.");
        }

        if (Symbols.Sama5AdcChan5.Value)
        {
            Sama5AdcGain5 = this.Config<int>("SAMA5_ADC_GAIN5")
                .Prompt("Channel 5 gain")
                .Default(1)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("3"))
                .Help("Valid gain settings are {0, 1, 2, 3} which may be interpreted as\neither {1, 1, 2, 4} if the channel is configured for single ended\nmode or as {0.5, 1, 2, 2} if the channel is configured for\ndifferential mode.");
        }

        if (Symbols.Sama5AdcChan6.Value)
        {
            Sama5AdcGain6 = this.Config<int>("SAMA5_ADC_GAIN6")
                .Prompt("Channel 6 gain")
                .Default(1)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("3"))
                .Help("Valid gain settings are {0, 1, 2, 3} which may be interpreted as\neither {1, 1, 2, 4} if the channel is configured for single ended\nmode or as {0.5, 1, 2, 2} if the channel is configured for\ndifferential mode.");
        }

        if (Symbols.Sama5AdcChan7.Value)
        {
            Sama5AdcGain7 = this.Config<int>("SAMA5_ADC_GAIN7")
                .Prompt("Channel 7 gain")
                .Default(1)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("3"))
                .Help("Valid gain settings are {0, 1, 2, 3} which may be interpreted as\neither {1, 1, 2, 4} if the channel is configured for single ended\nmode or as {0.5, 1, 2, 2} if the channel is configured for\ndifferential mode.");
        }

        if (Symbols.Sama5AdcChan8.Value)
        {
            Sama5AdcGain8 = this.Config<int>("SAMA5_ADC_GAIN8")
                .Prompt("Channel 8 gain")
                .Default(1)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("3"))
                .Help("Valid gain settings are {0, 1, 2, 3} which may be interpreted as\neither {1, 1, 2, 4} if the channel is configured for single ended\nmode or as {0.5, 1, 2, 2} if the channel is configured for\ndifferential mode.");
        }

        if (Symbols.Sama5AdcChan9.Value)
        {
            Sama5AdcGain9 = this.Config<int>("SAMA5_ADC_GAIN9")
                .Prompt("Channel 9 gain")
                .Default(1)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("3"))
                .Help("Valid gain settings are {0, 1, 2, 3} which may be interpreted as\neither {1, 1, 2, 4} if the channel is configured for single ended\nmode or as {0.5, 1, 2, 2} if the channel is configured for\ndifferential mode.");
        }

        if (Symbols.Sama5AdcChan10.Value)
        {
            Sama5AdcGain10 = this.Config<int>("SAMA5_ADC_GAIN10")
                .Prompt("Channel 10 gain")
                .Default(1)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("3"))
                .Help("Valid gain settings are {0, 1, 2, 3} which may be interpreted as\neither {1, 1, 2, 4} if the channel is configured for single ended\nmode or as {0.5, 1, 2, 2} if the channel is configured for\ndifferential mode.");
        }

        if (Symbols.Sama5AdcChan11.Value)
        {
            Sama5AdcGain11 = this.Config<int>("SAMA5_ADC_GAIN11")
                .Prompt("Channel 11 gain")
                .Default(1)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("3"))
                .Help("Valid gain settings are {0, 1, 2, 3} which may be interpreted as\neither {1, 1, 2, 4} if the channel is configured for single ended\nmode or as {0.5, 1, 2, 2} if the channel is configured for\ndifferential mode.");
        }
    }
}

internal sealed class Sama5ChannelOffsetsMenu : Menu
{
    public Config<bool> Sama5AdcOffset0 { get; private set; } = null!;
    public Config<bool> Sama5AdcOffset1 { get; private set; } = null!;
    public Config<bool> Sama5AdcOffset2 { get; private set; } = null!;
    public Config<bool> Sama5AdcOffset3 { get; private set; } = null!;
    public Config<bool> Sama5AdcOffset4 { get; private set; } = null!;
    public Config<bool> Sama5AdcOffset5 { get; private set; } = null!;
    public Config<bool> Sama5AdcOffset6 { get; private set; } = null!;
    public Config<bool> Sama5AdcOffset7 { get; private set; } = null!;
    public Config<bool> Sama5AdcOffset8 { get; private set; } = null!;
    public Config<bool> Sama5AdcOffset9 { get; private set; } = null!;
    public Config<bool> Sama5AdcOffset10 { get; private set; } = null!;
    public Config<bool> Sama5AdcOffset11 { get; private set; } = null!;

    internal Sama5ChannelOffsetsMenu() : base("Channel offsets")
    {
        if (Symbols.Sama5AdcChan0.Value)
        {
            Sama5AdcOffset0 = this.Config<bool>("SAMA5_ADC_OFFSET0")
                .Prompt("Channel 0 offset")
                .Default(false)
                .Help("Center the channel 0 analog signal on Vrefin/2 before the gain\nscaling.");
        }

        if (Symbols.Sama5AdcChan1.Value)
        {
            Sama5AdcOffset1 = this.Config<bool>("SAMA5_ADC_OFFSET1")
                .Prompt("Channel 1 offset")
                .Default(false)
                .Help("Center the channel 1 analog signal on Vrefin/2 before the gain\nscaling.");
        }

        if (Symbols.Sama5AdcChan2.Value)
        {
            Sama5AdcOffset2 = this.Config<bool>("SAMA5_ADC_OFFSET2")
                .Prompt("Channel 2 offset")
                .Default(false)
                .Help("Center the channel 2 analog signal on Vrefin/2 before the gain\nscaling.");
        }

        if (Symbols.Sama5AdcChan3.Value)
        {
            Sama5AdcOffset3 = this.Config<bool>("SAMA5_ADC_OFFSET3")
                .Prompt("Channel 3 offset")
                .Default(false)
                .Help("Center the channel 3 analog signal on Vrefin/2 before the gain\nscaling.");
        }

        if (Symbols.Sama5AdcChan4.Value)
        {
            Sama5AdcOffset4 = this.Config<bool>("SAMA5_ADC_OFFSET4")
                .Prompt("Channel 4 offset")
                .Default(false)
                .Help("Center the channel 4 analog signal on Vrefin/2 before the gain\nscaling.");
        }

        if (Symbols.Sama5AdcChan5.Value)
        {
            Sama5AdcOffset5 = this.Config<bool>("SAMA5_ADC_OFFSET5")
                .Prompt("Channel 5 offset")
                .Default(false)
                .Help("Center the channel 5 analog signal on Vrefin/2 before the gain\nscaling.");
        }

        if (Symbols.Sama5AdcChan6.Value)
        {
            Sama5AdcOffset6 = this.Config<bool>("SAMA5_ADC_OFFSET6")
                .Prompt("Channel 6 offset")
                .Default(false)
                .Help("Center the channel 6 analog signal on Vrefin/2 before the gain\nscaling.");
        }

        if (Symbols.Sama5AdcChan7.Value)
        {
            Sama5AdcOffset7 = this.Config<bool>("SAMA5_ADC_OFFSET7")
                .Prompt("Channel 7 offset")
                .Default(false)
                .Help("Center the channel 7 analog signal on Vrefin/2 before the gain\nscaling.");
        }

        if (Symbols.Sama5AdcChan8.Value)
        {
            Sama5AdcOffset8 = this.Config<bool>("SAMA5_ADC_OFFSET8")
                .Prompt("Channel 8 offset")
                .Default(false)
                .Help("Center the channel 8 analog signal on Vrefin/2 before the gain\nscaling.");
        }

        if (Symbols.Sama5AdcChan9.Value)
        {
            Sama5AdcOffset9 = this.Config<bool>("SAMA5_ADC_OFFSET9")
                .Prompt("Channel 9 offset")
                .Default(false)
                .Help("Center the channel 9 analog signal on Vrefin/2 before the gain\nscaling.");
        }

        if (Symbols.Sama5AdcChan10.Value)
        {
            Sama5AdcOffset10 = this.Config<bool>("SAMA5_ADC_OFFSET10")
                .Prompt("Channel 10 offset")
                .Default(false)
                .Help("Center the channel 10 analog signal on Vrefin/2 before the gain\nscaling.");
        }

        if (Symbols.Sama5AdcChan11.Value)
        {
            Sama5AdcOffset11 = this.Config<bool>("SAMA5_ADC_OFFSET11")
                .Prompt("Channel 11 offset")
                .Default(false)
                .Help("Center the channel 11 analog signal on Vrefin/2 before the gain\nscaling.");
        }
    }
}

internal sealed class Sama5ChannelDifferentialModeMenu : Menu
{
    public Config<bool> Sama5AdcDiffmode0 { get; private set; } = null!;
    public Config<bool> Sama5AdcDiffmode1 { get; private set; } = null!;
    public Config<bool> Sama5AdcDiffmode2 { get; private set; } = null!;
    public Config<bool> Sama5AdcDiffmode3 { get; private set; } = null!;
    public Config<bool> Sama5AdcDiffmode4 { get; private set; } = null!;
    public Config<bool> Sama5AdcDiffmode5 { get; private set; } = null!;
    public Config<bool> Sama5AdcDiffmode6 { get; private set; } = null!;
    public Config<bool> Sama5AdcDiffmode7 { get; private set; } = null!;
    public Config<bool> Sama5AdcDiffmode8 { get; private set; } = null!;
    public Config<bool> Sama5AdcDiffmode9 { get; private set; } = null!;
    public Config<bool> Sama5AdcDiffmode10 { get; private set; } = null!;
    public Config<bool> Sama5AdcDiffmode11 { get; private set; } = null!;

    internal Sama5ChannelDifferentialModeMenu() : base("Channel differential mode")
    {
        if (Symbols.Sama5AdcChan0.Value)
        {
            Sama5AdcDiffmode0 = this.Config<bool>("SAMA5_ADC_DIFFMODE0")
                .Prompt("Channel 0 differential mode")
                .Default(false)
                .Help("Selects differential (vs. single-ended mode) for ADC channel 0");
        }

        if (Symbols.Sama5AdcChan1.Value)
        {
            Sama5AdcDiffmode1 = this.Config<bool>("SAMA5_ADC_DIFFMODE1")
                .Prompt("Channel 1 differential mode")
                .Default(false)
                .Help("Selects differential (vs. single-ended mode) for ADC channel 1");
        }

        if (Symbols.Sama5AdcChan2.Value)
        {
            Sama5AdcDiffmode2 = this.Config<bool>("SAMA5_ADC_DIFFMODE2")
                .Prompt("Channel 2 differential mode")
                .Default(false)
                .Help("Selects differential (vs. single-ended mode) for ADC channel 2");
        }

        if (Symbols.Sama5AdcChan3.Value)
        {
            Sama5AdcDiffmode3 = this.Config<bool>("SAMA5_ADC_DIFFMODE3")
                .Prompt("Channel 3 differential mode")
                .Default(false)
                .Help("Selects differential (vs. single-ended mode) for ADC channel 3");
        }

        if (Symbols.Sama5AdcChan4.Value)
        {
            Sama5AdcDiffmode4 = this.Config<bool>("SAMA5_ADC_DIFFMODE4")
                .Prompt("Channel 4 differential mode")
                .Default(false)
                .Help("Selects differential (vs. single-ended mode) for ADC channel 4");
        }

        if (Symbols.Sama5AdcChan5.Value)
        {
            Sama5AdcDiffmode5 = this.Config<bool>("SAMA5_ADC_DIFFMODE5")
                .Prompt("Channel 5 differential mode")
                .Default(false)
                .Help("Selects differential (vs. single-ended mode) for ADC channel 5");
        }

        if (Symbols.Sama5AdcChan6.Value)
        {
            Sama5AdcDiffmode6 = this.Config<bool>("SAMA5_ADC_DIFFMODE6")
                .Prompt("Channel 6 differential mode")
                .Default(false)
                .Help("Selects differential (vs. single-ended mode) for ADC channel 6");
        }

        if (Symbols.Sama5AdcChan7.Value)
        {
            Sama5AdcDiffmode7 = this.Config<bool>("SAMA5_ADC_DIFFMODE7")
                .Prompt("Channel 7 differential mode")
                .Default(false)
                .Help("Selects differential (vs. single-ended mode) for ADC channel 7");
        }

        if (Symbols.Sama5AdcChan8.Value)
        {
            Sama5AdcDiffmode8 = this.Config<bool>("SAMA5_ADC_DIFFMODE8")
                .Prompt("Channel 8 differential mode")
                .Default(false)
                .Help("Selects differential (vs. single-ended mode) for ADC channel 8");
        }

        if (Symbols.Sama5AdcChan9.Value)
        {
            Sama5AdcDiffmode9 = this.Config<bool>("SAMA5_ADC_DIFFMODE9")
                .Prompt("Channel 9 differential mode")
                .Default(false)
                .Help("Selects differential (vs. single-ended mode) for ADC channel 9");
        }

        if (Symbols.Sama5AdcChan10.Value)
        {
            Sama5AdcDiffmode10 = this.Config<bool>("SAMA5_ADC_DIFFMODE10")
                .Prompt("Channel 10 differential mode")
                .Default(false)
                .Help("Selects differential (vs. single-ended mode) for ADC channel 10");
        }

        if (Symbols.Sama5AdcChan11.Value)
        {
            Sama5AdcDiffmode11 = this.Config<bool>("SAMA5_ADC_DIFFMODE11")
                .Prompt("Channel 11 differential mode")
                .Default(false)
                .Help("Selects differential (vs. single-ended mode) for ADC channel 11");
        }
    }
}

internal sealed class Sama5AdcTriggerSelectionMenu : Menu
{
    public enum AdcTriggerMode { Swtrig, PeriodicTrig, ContinuousTrig, Adtrg, Tioatrig, Pwmtrig, Rtcout }
    public enum PwmEventLineSelection { Line0, Line1 }
    public enum AdtrgEdge { Rising, Falling, Both }
    public enum Tc0Channel { Tioa0trig, Tioa1trig, Tioa2trig }
    public enum TIOAxEdge { Rising, Falling, Both }
    public Choice<AdcTriggerMode> SelectedAdcTriggerMode { get; private set; } = null!;
    public Choice<PwmEventLineSelection> SelectedPwmEventLineSelection { get; private set; } = null!;
    public Choice<AdtrgEdge> SelectedAdtrgEdge { get; private set; } = null!;
    public Config<int> Sama5AdcTioafreq { get; private set; } = null!;
    public Choice<Tc0Channel> SelectedTc0Channel { get; private set; } = null!;
    public Choice<TIOAxEdge> SelectedTIOAxEdge { get; private set; } = null!;
    public Config<int> Sama5AdcTriggerPeriod { get; private set; } = null!;

    internal Sama5AdcTriggerSelectionMenu() : base("ADC Trigger Selection")
    {
        SelectedAdcTriggerMode = this.Choice<AdcTriggerMode>(choice =>
        {
            choice.Prompt("ADC trigger mode");
            choice.Default(AdcTriggerMode.Swtrig);
            choice.Help("Select the event that will trigger the A-to-D conversion sequence.");

            choice.Option(AdcTriggerMode.Swtrig, "SAMA5_ADC_SWTRIG", "Software trigger")
                .Help("A-to-D Conversion is initiated only by software via an ioctl()");

            choice.Option(AdcTriggerMode.PeriodicTrig, "SAMA5_ADC_PERIODIC_TRIG", "Periodic trigger")
                .Help("A-to-D Conversion is triggered periodically");

            choice.Option(AdcTriggerMode.ContinuousTrig, "SAMA5_ADC_CONTINUOUS_TRIG", "Continuous trigger")
                .Help("A-to-D Conversion is continuous");

            choice.Option(AdcTriggerMode.Adtrg, "SAMA5_ADC_ADTRG", "External trigger via the ADTRG pin")
                .Help("A-to-D Conversion is initiated an event on the ADTRG pin.");

            if (Symbols.Sama5Tc0.Value)
            {
                choice.Option(AdcTriggerMode.Tioatrig, "SAMA5_ADC_TIOATRIG", "TC0 output A trigger")
                    .Help("A-to-D Conversion is initiated the A output from one of\nTimer/Counter 0 channels.");
            }

            if (Symbols.Sama5Pwm.Value)
            {
                choice.Option(AdcTriggerMode.Pwmtrig, "SAMA5_ADC_PWMTRIG", "PWM Event trigger")
                    .Help("A-to-D Conversion is initiated from the PWM event lines");
            }

            if (Symbols.Sama5Rtc.Value)
            {
                if (Symbols.ArchChipSama5d2.Value)
                {
                    choice.Option(AdcTriggerMode.Rtcout, "SAMA5_ADC_RTCOUT", "RTC Out trigger")
                        .Help("A-to-D Conversion is initiated from the RTC output");
                }
            }
        });

        if (SelectedAdcTriggerMode.Is(AdcTriggerMode.Pwmtrig))
        {
            SelectedPwmEventLineSelection = this.Choice<PwmEventLineSelection>(choice =>
            {
                choice.Prompt("PWM Event Line Selection");
                choice.Default(PwmEventLineSelection.Line0);

                choice.Option(PwmEventLineSelection.Line0, "SAMA5_ADC_PWM_TRIG_LINE0", "PWM event Line 0")
                    .Help("Trigger A-to-D conversion on PWM event line 0");

                choice.Option(PwmEventLineSelection.Line1, "SAMA5_ADC_PWM_TRIG_LINE1", "PWM event Line 1")
                    .Help("Trigger A-to-D conversion on PWM event line 1");
            });
        }

        if (SelectedAdcTriggerMode.Is(AdcTriggerMode.Adtrg) || SelectedAdcTriggerMode.Is(AdcTriggerMode.Tioatrig) || SelectedAdcTriggerMode.Is(AdcTriggerMode.Pwmtrig) || SelectedAdcTriggerMode.Is(AdcTriggerMode.Rtcout))
        {
            SelectedAdtrgEdge = this.Choice<AdtrgEdge>(choice =>
            {
                choice.Prompt("ADTRG edge");
                choice.Default(AdtrgEdge.Both);

                choice.Option(AdtrgEdge.Rising, "SAMA5_ADC_ADTRG_RISING", "Rising edge")
                    .Help("Trigger A-to-D conversion on the rising edge of the ADTRG signal.");

                choice.Option(AdtrgEdge.Falling, "SAMA5_ADC_ADTRG_FALLING", "Falling edge")
                    .Help("Trigger A-to-D conversion on the falling edge of the ADTRG signal.");

                choice.Option(AdtrgEdge.Both, "SAMA5_ADC_ADTRG_BOTH", "Both edges")
                    .Help("Trigger A-to-D conversion on both edges of the ADTRG signal");
            });
        }

        if (SelectedAdcTriggerMode.Is(AdcTriggerMode.Tioatrig))
        {
            Sama5AdcTioafreq = this.Config<int>("SAMA5_ADC_TIOAFREQ")
                .Prompt("ADC sampling frequency")
                .Default(1)
                .Help("This setting provides the rate at which the timer will driver ADC\nsampling.");

            SelectedTc0Channel = this.Choice<Tc0Channel>(choice =>
            {
                choice.Prompt("TC0 channel");
                choice.Default(Tc0Channel.Tioa0trig);

                choice.Option(Tc0Channel.Tioa0trig, "SAMA5_ADC_TIOA0TRIG", "TC0 Channel 0 Output A")
                    .Help("A-to-D conversion is triggered by the TC0 channel 0 output A signal.\nThis output must be enabled independently in the Timer/Counter\ndriver configuration for this to work.");
                if (choice.Is(Tc0Channel.Tioa0trig))
                {
                    Symbols.Sama5Tc0Tioa0.Value = true;
                }

                choice.Option(Tc0Channel.Tioa1trig, "SAMA5_ADC_TIOA1TRIG", "TC0 Channel 1 Output A")
                    .Help("A-to-D conversion is triggered by the TC0 channel 1 output A signal.\nThis output must be enabled independently in the Timer/Counter\ndriver configuration for this to work.");
                if (choice.Is(Tc0Channel.Tioa1trig))
                {
                    Symbols.Sama5Tc0Tioa1.Value = true;
                }

                choice.Option(Tc0Channel.Tioa2trig, "SAMA5_ADC_TIOA2TRIG", "TC0 Channel 2 Output A")
                    .Help("A-to-D conversion is triggered by the TC0 channel 2 output A signal.\nThis output must be enabled independently in the Timer/Counter\ndriver configuration for this to work.");
                if (choice.Is(Tc0Channel.Tioa2trig))
                {
                    Symbols.Sama5Tc0Tioa2.Value = true;
                }
            });

            if (SelectedAdcTriggerMode.Is(AdcTriggerMode.Tioatrig))
            {
                SelectedTIOAxEdge = this.Choice<TIOAxEdge>(choice =>
                {
                    choice.Prompt("TIOAx edge");
                    choice.Default(TIOAxEdge.Both);

                    choice.Option(TIOAxEdge.Rising, "SAMA5_ADC_TIOA_RISING", "Rising edge")
                        .Help("Trigger A-to-D conversion on the rising edge of the TIOAx signal.");

                    choice.Option(TIOAxEdge.Falling, "SAMA5_ADC_TIOA_FALLING", "Falling edge")
                        .Help("Trigger A-to-D conversion on the falling edge of the TIOAx signal.");

                    choice.Option(TIOAxEdge.Both, "SAMA5_ADC_TIOA_BOTH", "Both edges")
                        .Help("Trigger A-to-D conversion on both edges of the TIOAx signal");
                });
            }
        }

        if (SelectedAdcTriggerMode.Is(AdcTriggerMode.PeriodicTrig))
        {
            Sama5AdcTriggerPeriod = this.Config<int>("SAMA5_ADC_TRIGGER_PERIOD")
                .Prompt("ADC Periodic Trigger Rate, useconds")
                .Default(50000)
                .Help("This setting determines the periodic sample trigger rate in useconds.");
        }
    }
}
