using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Arch.Arm.Src.Common.Stm32;

internal sealed class Stm32PeriphMenu : Menu
{
    public Stm32PeripheralSupportMenu eralSupport { get; private set; } = null!;

    internal Stm32PeriphMenu()
    {
        eralSupport = this.Add(new Stm32PeripheralSupportMenu());
    }
}

internal sealed class Stm32PeripheralSupportMenu : Menu
{
    public enum Stm32UsbfsMode { None, Device, Host }
    public Config<bool> Stm32Opamp { get; private set; } = null!;
    public Config<bool> Stm32Comp { get; private set; } = null!;
    public Config<bool> Stm32Adc { get; private set; } = null!;
    public Config<bool> Stm32Sdadc { get; private set; } = null!;
    public Config<bool> Stm32Can { get; private set; } = null!;
    public Config<bool> Stm32Fdcan { get; private set; } = null!;
    public Config<bool> Stm32Dac { get; private set; } = null!;
    public Config<bool> Stm32Dma { get; private set; } = null!;
    public Config<bool> Stm32Dmamux { get; private set; } = null!;
    public Config<bool> Stm32I2c { get; private set; } = null!;
    public Config<bool> Stm32Spi { get; private set; } = null!;
    public Config<bool> Stm32Tim { get; private set; } = null!;
    public Config<bool> Stm32Lptim { get; private set; } = null!;
    public Config<bool> Stm32Hrtim { get; private set; } = null!;
    public Config<bool> Stm32Usart { get; private set; } = null!;
    public Config<bool> Stm32Serialdriver { get; private set; } = null!;
    public Config<bool> Stm32Sai { get; private set; } = null!;
    public Config<bool> Stm32I2s { get; private set; } = null!;
    public Config<bool> Stm32Sdmmc { get; private set; } = null!;
    public Config<bool> Stm32Dfsdm { get; private set; } = null!;
    public Config<bool> Stm32Mbox { get; private set; } = null!;
    public Config<bool> Stm32Mdma { get; private set; } = null!;
    public Config<bool> Stm32Bdma { get; private set; } = null!;
    public Config<bool> Stm32Gpadma1 { get; private set; } = null!;
    public Config<bool> Stm32Lpdma1 { get; private set; } = null!;
    public Config<bool> Stm32Dma1 { get; private set; } = null!;
    public Config<bool> Stm32Dma2 { get; private set; } = null!;
    public Config<bool> Stm32Dmamux1 { get; private set; } = null!;
    public Config<bool> Stm32Dma2d { get; private set; } = null!;
    public Config<bool> Stm32Csi { get; private set; } = null!;
    public Config<bool> Stm32Hsi48 { get; private set; } = null!;
    public Config<bool> Stm32Crs { get; private set; } = null!;
    public Config<bool> Stm32Vref { get; private set; } = null!;
    public Config<bool> Stm32Bkpsram { get; private set; } = null!;
    public Config<bool> Stm32Vrefint { get; private set; } = null!;
    public Config<bool> Stm32Pwr { get; private set; } = null!;
    public Config<bool> Stm32Ramcfg { get; private set; } = null!;
    public Config<bool> Stm32Sram1 { get; private set; } = null!;
    public Config<bool> Stm32Sram2 { get; private set; } = null!;
    public Config<bool> Stm32Sram3 { get; private set; } = null!;
    public Config<bool> Stm32Sram5 { get; private set; } = null!;
    public Config<bool> Stm32Bkp { get; private set; } = null!;
    public Config<bool> Stm32Fsmc { get; private set; } = null!;
    public Config<bool> Stm32Fmc { get; private set; } = null!;
    public Config<bool> Stm32Bbsram { get; private set; } = null!;
    public Config<bool> Stm32Ccmdataram { get; private set; } = null!;
    public Config<bool> Stm32Flash { get; private set; } = null!;
    public Config<bool> Stm32Lpgpio1 { get; private set; } = null!;
    public Config<bool> Stm32Syscfg { get; private set; } = null!;
    public Config<bool> Stm32Firewall { get; private set; } = null!;
    public Config<bool> Stm32Gtzc1 { get; private set; } = null!;
    public Config<bool> Stm32Gtzc2 { get; private set; } = null!;
    public Config<bool> Stm32Pka { get; private set; } = null!;
    public Config<bool> Stm32Saes { get; private set; } = null!;
    public Config<bool> Stm32Otfdec1 { get; private set; } = null!;
    public Config<bool> Stm32Otfdec2 { get; private set; } = null!;
    public Config<bool> Stm32Crc { get; private set; } = null!;
    public Config<bool> Stm32Aes { get; private set; } = null!;
    public Config<bool> Stm32Cryp { get; private set; } = null!;
    public Config<bool> Stm32Hash { get; private set; } = null!;
    public Config<bool> Stm32Ble { get; private set; } = null!;
    public Config<bool> Stm32Icache { get; private set; } = null!;
    public Config<bool> Stm32Dcache1 { get; private set; } = null!;
    public Config<bool> Stm32Rtcapb { get; private set; } = null!;
    public Config<bool> Stm32Rtc { get; private set; } = null!;
    public Config<bool> Stm32Rng { get; private set; } = null!;
    public Config<bool> Stm32Iwdg { get; private set; } = null!;
    public Config<bool> Stm32Wwdg { get; private set; } = null!;
    public Config<bool> Stm32Adc1 { get; private set; } = null!;
    public Config<bool> Stm32Adc2 { get; private set; } = null!;
    public Config<bool> Stm32Adc3 { get; private set; } = null!;
    public Config<bool> Stm32Adc4 { get; private set; } = null!;
    public Config<bool> Stm32Adc5 { get; private set; } = null!;
    public Config<bool> Stm32Sdadc1 { get; private set; } = null!;
    public Config<bool> Stm32Sdadc2 { get; private set; } = null!;
    public Config<bool> Stm32Sdadc3 { get; private set; } = null!;
    public Config<bool> Stm32Dac1 { get; private set; } = null!;
    public Config<bool> Stm32Dac2 { get; private set; } = null!;
    public Config<bool> Stm32Dac1ch1 { get; private set; } = null!;
    public Config<bool> Stm32Dac1ch2 { get; private set; } = null!;
    public Config<bool> Stm32Dac2ch1 { get; private set; } = null!;
    public Config<bool> Stm32Dac3 { get; private set; } = null!;
    public Config<bool> Stm32Dac3ch1 { get; private set; } = null!;
    public Config<bool> Stm32Dac3ch2 { get; private set; } = null!;
    public Config<bool> Stm32Dac4 { get; private set; } = null!;
    public Config<bool> Stm32Dac4ch1 { get; private set; } = null!;
    public Config<bool> Stm32Dac4ch2 { get; private set; } = null!;
    public Config<bool> Stm32Mdf1 { get; private set; } = null!;
    public Config<bool> Stm32Adf1 { get; private set; } = null!;
    public Config<bool> Stm32Dfsdm1 { get; private set; } = null!;
    public Config<bool> Stm32Can1 { get; private set; } = null!;
    public Config<bool> Stm32Can2 { get; private set; } = null!;
    public Config<bool> Stm32Can3 { get; private set; } = null!;
    public Config<bool> Stm32Fdcan1 { get; private set; } = null!;
    public Config<bool> Stm32Fdcan2 { get; private set; } = null!;
    public Config<bool> Stm32Fdcan3 { get; private set; } = null!;
    public Config<bool> Stm32I2c5 { get; private set; } = null!;
    public Config<bool> Stm32I2c6 { get; private set; } = null!;
    public Config<bool> Stm32I2c1 { get; private set; } = null!;
    public Config<bool> Stm32I2c2 { get; private set; } = null!;
    public Config<bool> Stm32I2c3 { get; private set; } = null!;
    public Config<bool> Stm32I2c4 { get; private set; } = null!;
    public Config<bool> Stm32I2c1Slave { get; private set; } = null!;
    public Config<bool> Stm32I2c2Slave { get; private set; } = null!;
    public Config<bool> Stm32I2c3Slave { get; private set; } = null!;
    public Config<bool> Stm32Spi1 { get; private set; } = null!;
    public Config<bool> Stm32Spi2 { get; private set; } = null!;
    public Config<bool> Stm32Spi3 { get; private set; } = null!;
    public Config<bool> Stm32Spi4 { get; private set; } = null!;
    public Config<bool> Stm32Spi5 { get; private set; } = null!;
    public Config<bool> Stm32Spi6 { get; private set; } = null!;
    public Config<bool> Stm32Uart9 { get; private set; } = null!;
    public Config<bool> Stm32Uart12 { get; private set; } = null!;
    public Config<bool> Stm32Usart10 { get; private set; } = null!;
    public Config<bool> Stm32Usart11 { get; private set; } = null!;
    public Config<bool> Stm32Swpmi { get; private set; } = null!;
    public Config<bool> Stm32Lpuart1 { get; private set; } = null!;
    public Config<bool> Stm32Usart4 { get; private set; } = null!;
    public Config<bool> Stm32Usart5 { get; private set; } = null!;
    public Config<bool> Stm32Usart7 { get; private set; } = null!;
    public Config<bool> Stm32Usart8 { get; private set; } = null!;
    public Config<bool> Stm32Usart1 { get; private set; } = null!;
    public Config<bool> Stm32Usart2 { get; private set; } = null!;
    public Config<bool> Stm32Usart3 { get; private set; } = null!;
    public Config<bool> Stm32Uart4 { get; private set; } = null!;
    public Config<bool> Stm32Uart5 { get; private set; } = null!;
    public Config<bool> Stm32Usart6 { get; private set; } = null!;
    public Config<bool> Stm32Uart7 { get; private set; } = null!;
    public Config<bool> Stm32Uart8 { get; private set; } = null!;
    public Config<bool> Stm32Lptim1 { get; private set; } = null!;
    public Config<bool> Stm32Tim1 { get; private set; } = null!;
    public Config<bool> Stm32Tim2 { get; private set; } = null!;
    public Config<bool> Stm32Tim3 { get; private set; } = null!;
    public Config<bool> Stm32Tim4 { get; private set; } = null!;
    public Config<bool> Stm32Tim5 { get; private set; } = null!;
    public Config<bool> Stm32Tim6 { get; private set; } = null!;
    public Config<bool> Stm32Tim7 { get; private set; } = null!;
    public Config<bool> Stm32Tim8 { get; private set; } = null!;
    public Config<bool> Stm32Tim9 { get; private set; } = null!;
    public Config<bool> Stm32Tim10 { get; private set; } = null!;
    public Config<bool> Stm32Tim11 { get; private set; } = null!;
    public Config<bool> Stm32Tim12 { get; private set; } = null!;
    public Config<bool> Stm32Tim13 { get; private set; } = null!;
    public Config<bool> Stm32Tim14 { get; private set; } = null!;
    public Config<bool> Stm32Tim15 { get; private set; } = null!;
    public Config<bool> Stm32Tim16 { get; private set; } = null!;
    public Config<bool> Stm32Tim17 { get; private set; } = null!;
    public Config<bool> Stm32Lptim2 { get; private set; } = null!;
    public Config<bool> Stm32Lptim3 { get; private set; } = null!;
    public Config<bool> Stm32Lptim4 { get; private set; } = null!;
    public Config<bool> Stm32Lptim5 { get; private set; } = null!;
    public Config<bool> Stm32Hrtim1 { get; private set; } = null!;
    public Config<bool> Stm32HrtimMaster { get; private set; } = null!;
    public Config<bool> Stm32HrtimTima { get; private set; } = null!;
    public Config<bool> Stm32HrtimTimb { get; private set; } = null!;
    public Config<bool> Stm32HrtimTimc { get; private set; } = null!;
    public Config<bool> Stm32HrtimTimd { get; private set; } = null!;
    public Config<bool> Stm32HrtimTime { get; private set; } = null!;
    public Choice<Stm32UsbfsMode> SelectedStm32UsbfsMode { get; private set; } = null!;
    public Config<bool> Stm32Otgfs { get; private set; } = null!;
    public Config<bool> Stm32Otghs { get; private set; } = null!;
    public Config<bool> Stm32Otgfshs { get; private set; } = null!;
    public Config<bool> Stm32Usb { get; private set; } = null!;
    public Config<bool> Stm32Usbfs { get; private set; } = null!;
    public Config<bool> Stm32Usbhost { get; private set; } = null!;
    public Config<bool> Stm32Ucpd { get; private set; } = null!;
    public Config<bool> Stm32Ucpd1 { get; private set; } = null!;
    public Config<bool> Stm32Cec { get; private set; } = null!;
    public Config<bool> Stm32Sdio { get; private set; } = null!;
    public Config<bool> Stm32Sdmmc1 { get; private set; } = null!;
    public Config<bool> Stm32Sdmmc2 { get; private set; } = null!;
    public Config<bool> Stm32Spdifrx { get; private set; } = null!;
    public Config<bool> Stm32I2s1 { get; private set; } = null!;
    public Config<bool> Stm32I2s2 { get; private set; } = null!;
    public Config<bool> Stm32I2s3 { get; private set; } = null!;
    public Config<bool> Stm32Spi2s2 { get; private set; } = null!;
    public Config<bool> Stm32Sai1 { get; private set; } = null!;
    public Config<bool> Stm32Sai1A { get; private set; } = null!;
    public Config<bool> Stm32Sai1B { get; private set; } = null!;
    public Config<bool> Stm32Sai2 { get; private set; } = null!;
    public Config<bool> Stm32Sai2A { get; private set; } = null!;
    public Config<bool> Stm32Sai2B { get; private set; } = null!;
    public Config<bool> Stm32Qspi1 { get; private set; } = null!;
    public Config<bool> Stm32Octospim { get; private set; } = null!;
    public Config<bool> Stm32Octospi1 { get; private set; } = null!;
    public Config<bool> Stm32Octospi2 { get; private set; } = null!;
    public Config<bool> Stm32Qspi { get; private set; } = null!;
    public Config<bool> Stm32Ethmac { get; private set; } = null!;
    public Config<bool> Stm32Cordic { get; private set; } = null!;
    public Config<bool> Stm32Fmac { get; private set; } = null!;
    public Config<bool> Stm32Dts { get; private set; } = null!;
    public Config<bool> Stm32DcmiPssi { get; private set; } = null!;
    public Config<bool> Stm32Dcmi { get; private set; } = null!;
    public Config<bool> Stm32SyscfgIocompensation { get; private set; } = null!;
    public Config<bool> Stm32Jpeg { get; private set; } = null!;
    public Config<bool> Stm32Tsc { get; private set; } = null!;
    public Config<bool> Stm32Comp1 { get; private set; } = null!;
    public Config<bool> Stm32Comp2 { get; private set; } = null!;
    public Config<bool> Stm32Comp3 { get; private set; } = null!;
    public Config<bool> Stm32Comp4 { get; private set; } = null!;
    public Config<bool> Stm32Comp5 { get; private set; } = null!;
    public Config<bool> Stm32Comp6 { get; private set; } = null!;
    public Config<bool> Stm32Comp7 { get; private set; } = null!;
    public Config<bool> Stm32Opamp1 { get; private set; } = null!;
    public Config<bool> Stm32Opamp2 { get; private set; } = null!;
    public Config<bool> Stm32Opamp3 { get; private set; } = null!;
    public Config<bool> Stm32Opamp4 { get; private set; } = null!;
    public Config<bool> Stm32Ipcc { get; private set; } = null!;
    public Config<bool> Stm32Hsem { get; private set; } = null!;
    public Config<bool> Stm32Lcd { get; private set; } = null!;
    public Config<bool> Stm32Dsihost { get; private set; } = null!;
    public Config<bool> Stm32Ltdc { get; private set; } = null!;

    internal Stm32PeripheralSupportMenu() : base("STM32 Peripheral Support")
    {
        if (Symbols.Stm32HaveIpOpampM3m4V1.Value)
        {
            Stm32Opamp = this.Config<bool>("STM32_OPAMP");
            if (Symbols.Stm32Opamp.Value)
            {
                Symbols.Stm32Syscfg.Value = true;
            }
        }

        if (Symbols.Stm32HaveComp.Value)
        {
            Stm32Comp = this.Config<bool>("STM32_COMP");
            if (Symbols.Stm32Comp.Value)
            {
                Symbols.Stm32Syscfg.Value = true;
                if (Symbols.ArchChipStm32l4.Value && Symbols.Stm32HaveComp.Value)
                {
                    Symbols.Comp.Value = true;
                }
            }
        }

        Stm32Adc = this.Config<bool>("STM32_ADC");

        Stm32Sdadc = this.Config<bool>("STM32_SDADC")
            .Default(false);

        Stm32Can = this.Config<bool>("STM32_CAN");

        Stm32Fdcan = this.Config<bool>("STM32_FDCAN");
        if (Symbols.Stm32Fdcan.Value)
        {
            if (Symbols.ArchChipStm32h7.Raw)
            {
                Symbols.NetCanHaveErrors.Value = true;
            }
            if (Symbols.ArchChipStm32h7.Raw)
            {
                Symbols.NetCanHaveCanfd.Value = true;
            }
            if (Symbols.ArchChipStm32h7.Raw)
            {
                Symbols.NetCanExtid.Value = true;
            }
            if (Symbols.ArchChipStm32h7.Raw)
            {
                Symbols.NetCanHaveTxDeadline.Value = true;
            }
        }

        Stm32Dac = this.Config<bool>("STM32_DAC");

        Stm32Dma = this.Config<bool>("STM32_DMA");
        if (Symbols.Stm32Dma.Value)
        {
            if (Symbols.ArchChipStm32l4.Value && Symbols.Stm32HaveDmamux.Value)
            {
                Symbols.Stm32Dmamux.Value = true;
            }
            if (Symbols.ArchChipStm32wb.Value)
            {
                Symbols.Stm32Dmamux.Value = true;
            }
        }

        Stm32Dmamux = this.Config<bool>("STM32_DMAMUX");

        Stm32I2c = this.Config<bool>("STM32_I2C");

        Stm32Spi = this.Config<bool>("STM32_SPI");

        Stm32Tim = this.Config<bool>("STM32_TIM");

        Stm32Lptim = this.Config<bool>("STM32_LPTIM");

        Stm32Hrtim = this.Config<bool>("STM32_HRTIM");

        Stm32Usart = this.Config<bool>("STM32_USART");

        Stm32Serialdriver = this.Config<bool>("STM32_SERIALDRIVER");

        Stm32Sai = this.Config<bool>("STM32_SAI");

        Stm32I2s = this.Config<bool>("STM32_I2S");
        if (Symbols.Stm32I2s.Value)
        {
            if (Symbols.Stm32CommonLegacy.Value)
            {
                Symbols.Stm32SpiDma.Value = true;
            }
            if (Symbols.ArchChipStm32f7.Value)
            {
                Symbols.Stm32SpiDma.Value = true;
            }
        }

        Stm32Sdmmc = this.Config<bool>("STM32_SDMMC");

        Stm32Dfsdm = this.Config<bool>("STM32_DFSDM")
            .Default(false);

        if (Symbols.Stm32HaveMbox.Value)
        {
            Stm32Mbox = this.Config<bool>("STM32_MBOX")
                .Default(false);
            if (Symbols.Stm32Mbox.Value)
            {
                Symbols.Stm32Ipcc.Value = true;
            }
        }

        if (Symbols.Stm32HaveMdma.Value && Symbols.Experimental.Value)
        {
            Stm32Mdma = this.Config<bool>("STM32_MDMA")
                .Prompt("MDMA")
                .Default(false);
            if (Symbols.Stm32Mdma.Value)
            {
                Symbols.Stm32Dma.Value = true;
                Symbols.ArchDma.Value = true;
            }
        }

        if (Symbols.Stm32HaveBdma.Value && Symbols.Experimental.Value)
        {
            Stm32Bdma = this.Config<bool>("STM32_BDMA")
                .Prompt("BDMA")
                .Default(false);
            if (Symbols.Stm32Bdma.Value)
            {
                Symbols.Stm32Dma.Value = true;
                Symbols.ArchDma.Value = true;
            }
        }

        if (Symbols.Stm32HaveGpadma1.Value)
        {
            Stm32Gpadma1 = this.Config<bool>("STM32_GPADMA1")
                .Prompt("GPADMA1")
                .Default(false);
        }

        if (Symbols.Stm32HaveLpdma1.Value)
        {
            Stm32Lpdma1 = this.Config<bool>("STM32_LPDMA1")
                .Prompt("LPDMA1")
                .Default(false);
        }

        if (Symbols.Stm32HaveDma1.Value)
        {
            Stm32Dma1 = this.Config<bool>("STM32_DMA1")
                .Prompt("DMA1");
            if (Symbols.Stm32Dma1.Value)
            {
                Symbols.Stm32Dma.Value = true;
                Symbols.ArchDma.Value = true;
                if (Symbols.ArchChipStm32l4.Value && Symbols.Stm32HaveDmamux.Value)
                {
                    Symbols.Stm32Dmamux1.Value = true;
                }
            }
        }

        if (Symbols.Stm32HaveDma2.Value)
        {
            Stm32Dma2 = this.Config<bool>("STM32_DMA2")
                .Prompt("DMA2");
            if (Symbols.Stm32Dma2.Value)
            {
                Symbols.Stm32Dma.Value = true;
                Symbols.ArchDma.Value = true;
                if (Symbols.ArchChipStm32l4.Value && Symbols.Stm32HaveDmamux.Value)
                {
                    Symbols.Stm32Dmamux1.Value = true;
                }
            }
        }

        if (Symbols.Stm32HaveDmamux.Value)
        {
            Stm32Dmamux1 = this.Config<bool>("STM32_DMAMUX1")
                .Prompt("DMAMUX1");
            if (Symbols.Stm32Dmamux1.Value)
            {
                Symbols.Stm32Dmamux.Value = true;
            }
        }

        if (Symbols.Stm32HaveDma2d.Value)
        {
            Stm32Dma2d = this.Config<bool>("STM32_DMA2D")
                .Prompt("DMA2D")
                .Help("The STM32 DMA2D is an Chrom-Art Accelerator for image manipulation\navailable on the STM32F429 and STM32F439 devices.");
            if (Symbols.Stm32Dma2d.Value)
            {
                if (Symbols.Stm32CommonLegacy.Value && Symbols.Stm32Stm32f429.Value || Symbols.ArchChipStm32f7.Value && Symbols.Stm32HaveDma2d.Value)
                {
                    Symbols.Fb.Raw = "y";
                }
                if (Symbols.Stm32CommonLegacy.Value && Symbols.Stm32Stm32f429.Value || Symbols.ArchChipStm32f7.Value && Symbols.Stm32HaveDma2d.Value)
                {
                    Symbols.FbOverlay.Value = true;
                }
            }
        }

        if (Symbols.Stm32HaveCsi.Value)
        {
            Stm32Csi = this.Config<bool>("STM32_CSI")
                .Prompt("CSI Low-speed internal oscillator (4MHz)")
                .Default(false);
        }

        if (Symbols.Stm32HaveHsi48.Value)
        {
            Stm32Hsi48 = this.Config<bool>("STM32_HSI48")
                .Prompt("HSI48 High-speed 48MHz internal oscillator")
                .Default(false);
        }

        if (Symbols.Stm32HaveCrs.Value)
        {
            Stm32Crs = this.Config<bool>("STM32_CRS")
                .Prompt("CRS (Clock Recovery System)");
        }

        if (Symbols.Stm32HaveVref.Value)
        {
            Stm32Vref = this.Config<bool>("STM32_VREF")
                .Prompt("VREF")
                .Default(false);
        }

        if (Symbols.Stm32HaveBkpsram.Value)
        {
            Stm32Bkpsram = this.Config<bool>("STM32_BKPSRAM")
                .Prompt("Enable BKP RAM Domain");
            if (Symbols.Stm32Bkpsram.Value)
            {
                if (Symbols.ArchChipStm32h7.Raw)
                {
                    Symbols.Stm32Pwr.Value = true;
                }
            }
        }

        if (Symbols.Stm32HaveVrefint.Value)
        {
            Stm32Vrefint = this.Config<bool>("STM32_VREFINT")
                .Prompt("Enable VREFINT");
        }

        if (Symbols.Stm32HavePwr.Value)
        {
            Stm32Pwr = this.Config<bool>("STM32_PWR")
                .Prompt("PWR");
        }

        if (Symbols.Stm32HaveRamcfg.Value)
        {
            Stm32Ramcfg = this.Config<bool>("STM32_RAMCFG")
                .Prompt("RAMCFG")
                .Default(false);
        }

        if (Symbols.Stm32HaveSram1.Value)
        {
            Stm32Sram1 = this.Config<bool>("STM32_SRAM1")
                .Prompt("SRAM1")
                .Default(true);
        }

        if (Symbols.Stm32HaveSram2.Value)
        {
            Stm32Sram2 = this.Config<bool>("STM32_SRAM2")
                .Prompt("SRAM2")
                .Default(false);
        }

        if (Symbols.Stm32HaveSram3.Raw & (Symbols.Stm32Stm32u575xx.Raw | Symbols.Stm32Stm32u585xx.Raw | Symbols.Stm32Stm32u59xx.Raw | Symbols.Stm32Stm32u59axx.Raw | Symbols.Stm32Stm32u5a5xx.Raw | Symbols.Stm32Stm32u5a9xx.Raw))
        {
            Stm32Sram3 = this.Config<bool>("STM32_SRAM3")
                .Prompt("SRAM3")
                .Default(false);
        }

        if (Symbols.Stm32HaveSram5.Raw & (Symbols.Stm32Stm32u575xx.Raw | Symbols.Stm32Stm32u585xx.Raw | Symbols.Stm32Stm32u59xx.Raw | Symbols.Stm32Stm32u59axx.Raw | Symbols.Stm32Stm32u5a5xx.Raw | Symbols.Stm32Stm32u5a9xx.Raw))
        {
            Stm32Sram5 = this.Config<bool>("STM32_SRAM5")
                .Prompt("SRAM5")
                .Default(false);
        }

        if (Symbols.Stm32HaveBkp.Value)
        {
            Stm32Bkp = this.Config<bool>("STM32_BKP")
                .Prompt("BKP");
        }

        if (Symbols.Stm32HaveFsmc.Value)
        {
            Stm32Fsmc = this.Config<bool>("STM32_FSMC")
                .Prompt("FSMC");
        }

        if (Symbols.Stm32HaveFmc.Value)
        {
            Stm32Fmc = this.Config<bool>("STM32_FMC")
                .Prompt("FMC")
                .Help("Enable Flexible Memory Controller.\nTo correctly configure FMC for your hardware, you will have to define\na number of macros in your board.h file. See stm32_fmc.c for directions.");
        }

        if ((Symbols.Stm32CommonLegacy.Value || Symbols.Stm32CommonF7H7.Value) && Stm32Bkpsram.Value)
        {
            Stm32Bbsram = this.Config<bool>("STM32_BBSRAM")
                .Prompt("BBSRAM File Support");
            if (Symbols.Stm32Bbsram.Value)
            {
                if (Symbols.ArchChipStm32h7.Raw & (RuleValue)(Stm32Bkpsram.Value))
                {
                    Symbols.ArmMpu.Value = true;
                }
            }
        }

        if (Symbols.Stm32Stm32f4xxx.Value)
        {
            Stm32Ccmdataram = this.Config<bool>("STM32_CCMDATARAM")
                .Prompt("CMD/DATA RAM")
                .Default(false);
        }

        if (Symbols.Stm32HaveFlash.Value)
        {
            Stm32Flash = this.Config<bool>("STM32_FLASH")
                .Prompt("FLASH")
                .Default(false);
        }

        if (Symbols.Stm32HaveLpgpio1.Value)
        {
            Stm32Lpgpio1 = this.Config<bool>("STM32_LPGPIO1")
                .Prompt("LPGPIO1")
                .Default(false);
        }

        if (Symbols.Stm32HaveSyscfg.Value)
        {
            Stm32Syscfg = this.Config<bool>("STM32_SYSCFG")
                .Prompt("SYSCFG")
                .Default(true);
        }

        if (Symbols.Stm32HaveFirewall.Value && Stm32Syscfg.Value)
        {
            Stm32Firewall = this.Config<bool>("STM32_FIREWALL")
                .Prompt("FIREWALL")
                .Default(true);
        }

        if (Symbols.Stm32HaveGtzc1.Value)
        {
            Stm32Gtzc1 = this.Config<bool>("STM32_GTZC1")
                .Prompt("GTZC1")
                .Default(false);
        }

        if (Symbols.Stm32HaveGtzc2.Value)
        {
            Stm32Gtzc2 = this.Config<bool>("STM32_GTZC2")
                .Prompt("GTZC2")
                .Default(false);
        }

        if (Symbols.Stm32HavePka.Value)
        {
            Stm32Pka = this.Config<bool>("STM32_PKA")
                .Prompt("PKA")
                .Default(false);
        }

        if (Symbols.Stm32HaveSaes.Value)
        {
            Stm32Saes = this.Config<bool>("STM32_SAES")
                .Prompt("SAES")
                .Default(false);
        }

        if (Symbols.Stm32HaveOtfdec1.Value)
        {
            Stm32Otfdec1 = this.Config<bool>("STM32_OTFDEC1")
                .Prompt("OTFDEC1")
                .Default(false);
        }

        if (Symbols.Stm32HaveOtfdec2.Value)
        {
            Stm32Otfdec2 = this.Config<bool>("STM32_OTFDEC2")
                .Prompt("OTFDEC2")
                .Default(false);
        }

        if (Symbols.Stm32HaveCrc.Value)
        {
            Stm32Crc = this.Config<bool>("STM32_CRC")
                .Prompt("CRC");
        }

        if (Symbols.Stm32HaveIpAesM0V1.Value || Symbols.Stm32HaveIpAesM3m4V1.Value)
        {
            Stm32Aes = this.Config<bool>("STM32_AES")
                .Prompt("128-bit AES");
            if (Symbols.Stm32Aes.Value)
            {
                if (Symbols.Stm32CommonLegacy.Value && Symbols.Stm32HaveAes.Value && Symbols.CryptoAlgtest.Value)
                {
                    Symbols.CryptoAes192Disable.Value = true;
                }
                if (Symbols.Stm32CommonLegacy.Value && Symbols.Stm32HaveAes.Value && Symbols.CryptoAlgtest.Value)
                {
                    Symbols.CryptoAes256Disable.Value = true;
                }
                if (Symbols.Stm32CommonF0L0G0C0.Value && Symbols.Stm32HaveAes.Value && Symbols.CryptoAlgtest.Value)
                {
                    Symbols.CryptoAes192Disable.Value = true;
                }
                if (Symbols.Stm32CommonF0L0G0C0.Value && Symbols.Stm32HaveAes.Value && Symbols.CryptoAlgtest.Value)
                {
                    Symbols.CryptoAes256Disable.Value = true;
                }
            }
        }

        if (Symbols.Stm32HaveCryp.Value)
        {
            if (Symbols.Stm32HaveIpCryptoM3m4V1.Value || Symbols.Stm32HaveIpCryptoH7.Value)
            {
                Stm32Cryp = this.Config<bool>("STM32_CRYP")
                    .Prompt("CRYP");
            }
        }

        if (Symbols.Stm32HaveHash.Value)
        {
            Stm32Hash = this.Config<bool>("STM32_HASH")
                .Prompt("HASH");
            if (Symbols.Stm32Hash.Value)
            {
                if (Symbols.ArchChipStm32f7.Value && Symbols.Stm32HaveHash.Value)
                {
                    Symbols.ArchHaveHash.Raw = "y";
                }
            }
        }

        if (Symbols.Stm32HaveBle.Value)
        {
            Stm32Ble = this.Config<bool>("STM32_BLE", isMenu: true)
                .Prompt("BLE")
                .Default(false)
                .Help("Enable BLE support.");
            if (Symbols.Stm32Ble.Value)
            {
                Symbols.Stm32Mbox.Value = true;
            }
        }

        if (Symbols.Stm32HaveIcache.Value)
        {
            Stm32Icache = this.Config<bool>("STM32_ICACHE")
                .Prompt("ICACHE")
                .Default(false);
        }

        if (Symbols.Stm32HaveDcache1.Value)
        {
            Stm32Dcache1 = this.Config<bool>("STM32_DCACHE1")
                .Prompt("DCACHE1")
                .Default(false);
        }

        if (Symbols.Stm32HaveRtcapb.Value)
        {
            Stm32Rtcapb = this.Config<bool>("STM32_RTCAPB")
                .Prompt("RTCAPB")
                .Default(false);
        }

        if (Symbols.Stm32HaveRtc.Value)
        {
            Stm32Rtc = this.Config<bool>("STM32_RTC")
                .Prompt("RTC");
            if (Symbols.Stm32Rtc.Value)
            {
                if (!Symbols.ArchChipStm32l5.Value)
                {
                    Symbols.Rtc.Value = true;
                }
            }
        }

        if (Symbols.Stm32HaveRng.Value)
        {
            Stm32Rng = this.Config<bool>("STM32_RNG")
                .Prompt("RNG");
            if (Symbols.Stm32Rng.Value)
            {
                if (!Symbols.ArchChipStm32u5.Value)
                {
                    Symbols.ArchHaveRng.Value = true;
                }
            }
        }

        if (Symbols.Stm32HaveIpWdgM0V1.Value || Symbols.Stm32HaveIpWdgM3m4V1.Value)
        {
            Stm32Iwdg = this.Config<bool>("STM32_IWDG")
                .Prompt("IWDG");
            if (Symbols.Stm32Iwdg.Value)
            {
                Symbols.Watchdog.Value = true;
            }
        }

        if (Symbols.Stm32HaveIpWdgM0V1.Value || Symbols.Stm32HaveIpWdgM3m4V1.Value)
        {
            Stm32Wwdg = this.Config<bool>("STM32_WWDG")
                .Prompt("WWDG");
            if (Symbols.Stm32Wwdg.Value)
            {
                if (!Symbols.ArchChipStm32u5.Value)
                {
                    Symbols.Watchdog.Value = true;
                }
            }
        }

        if (Symbols.Stm32HaveIpAdcM3m4V1.Value || Symbols.Stm32HaveIpAdcM3m4V2.Value || Symbols.Stm32HaveIpAdcM0V1.Value || Symbols.Stm32CommonF7H7.Value || Symbols.ArchChipStm32l4.Value || Symbols.ArchChipStm32h5.Value || Symbols.ArchChipStm32u5.Value)
        {
            Stm32Adc1 = this.Config<bool>("STM32_ADC1")
                .Prompt("ADC1");
            if (Symbols.Stm32Adc1.Value)
            {
                if (!Symbols.ArchChipStm32u5.Value)
                {
                    Symbols.Stm32Adc.Value = true;
                }
                if ((Symbols.Stm32HaveIpAdcM3m4V1.Value || Symbols.Stm32HaveIpAdcM3m4V2.Value) && ((Symbols.Stm32Stm32f10xx.Value || Symbols.Stm32Stm32f37xx.Value) && Stm32Dma1.Value || !Symbols.Stm32Stm32f10xx.Value && Stm32Dma2.Value || Stm32Dmamux.Value))
                {
                    Symbols.Stm32Adc1HaveDma.Value = true;
                }
                if (Symbols.ArchChipStm32f7.Value)
                {
                    Symbols.Stm32Adc1HaveDma.Value = true;
                }
                if (Symbols.Stm32HaveIpAdcM0V1.Value)
                {
                    Symbols.Stm32Adc1HaveDma.Value = true;
                }
                if (Symbols.Stm32Stm32f30xx.Value || Symbols.Stm32Stm32f33xx.Value)
                {
                    Symbols.Stm32Adc1HaveDma.Value = true;
                }
            }
        }

        if ((Symbols.Stm32HaveIpAdcM3m4V1.Value || Symbols.Stm32HaveIpAdcM3m4V2.Value || Symbols.ArchChipStm32l4.Value) && Symbols.Stm32HaveAdc2.Value || Symbols.Stm32CommonF7H7H5.Value)
        {
            Stm32Adc2 = this.Config<bool>("STM32_ADC2")
                .Prompt("ADC2");
            if (Symbols.Stm32Adc2.Value)
            {
                Symbols.Stm32Adc.Value = true;
                if ((Symbols.Stm32HaveIpAdcM3m4V1.Value || Symbols.Stm32HaveIpAdcM3m4V2.Value) && Symbols.Stm32HaveAdc2.Value && (Stm32Dma2.Value || Stm32Dmamux.Value))
                {
                    Symbols.Stm32Adc2HaveDma.Value = true;
                }
                if (Symbols.ArchChipStm32f7.Value)
                {
                    Symbols.Stm32Adc2HaveDma.Value = true;
                }
                if (Symbols.Stm32Stm32f302.Value || Symbols.Stm32Stm32f303.Value || Symbols.Stm32Stm32f33xx.Value)
                {
                    Symbols.Stm32Adc2HaveDma.Value = true;
                }
            }
        }

        if ((Symbols.Stm32HaveIpAdcM3m4V1.Value || Symbols.Stm32HaveIpAdcM3m4V2.Value || Symbols.ArchChipStm32l4.Value) && Symbols.Stm32HaveAdc3.Value || Symbols.Stm32CommonF7H7.Value)
        {
            Stm32Adc3 = this.Config<bool>("STM32_ADC3")
                .Prompt("ADC3");
            if (Symbols.Stm32Adc3.Value)
            {
                Symbols.Stm32Adc.Value = true;
                if ((Symbols.Stm32HaveIpAdcM3m4V1.Value || Symbols.Stm32HaveIpAdcM3m4V2.Value) && Symbols.Stm32HaveAdc3.Value && (Stm32Dma2.Value || Stm32Dmamux.Value))
                {
                    Symbols.Stm32Adc3HaveDma.Value = true;
                }
                if (Symbols.ArchChipStm32f7.Value)
                {
                    Symbols.Stm32Adc3HaveDma.Value = true;
                }
            }
        }

        if ((Symbols.Stm32HaveIpAdcM3m4V1.Value || Symbols.Stm32HaveIpAdcM3m4V2.Value) && Symbols.Stm32HaveAdc4.Value || Symbols.ArchChipStm32u5.Value)
        {
            Stm32Adc4 = this.Config<bool>("STM32_ADC4")
                .Prompt("ADC4");
            if (Symbols.Stm32Adc4.Value)
            {
                if (Symbols.Stm32HaveIpAdcM3m4V1.Value || Symbols.Stm32HaveIpAdcM3m4V2.Value)
                {
                    Symbols.Stm32Adc.Value = true;
                }
                if ((Symbols.Stm32HaveIpAdcM3m4V1.Value || Symbols.Stm32HaveIpAdcM3m4V2.Value) && Symbols.Stm32HaveAdc4.Value && (Stm32Dma2.Value || Stm32Dmamux.Value))
                {
                    Symbols.Stm32Adc4HaveDma.Value = true;
                }
            }
        }

        if (Symbols.Stm32HaveAdc5.Value)
        {
            Stm32Adc5 = this.Config<bool>("STM32_ADC5")
                .Prompt("ADC5")
                .Default(false);
            if (Symbols.Stm32Adc5.Value)
            {
                Symbols.Stm32Adc.Value = true;
                if (Stm32Dma2.Value)
                {
                    Symbols.Stm32Adc5HaveDma.Value = true;
                }
                if (Stm32Dmamux.Value)
                {
                    Symbols.Stm32Adc5HaveDma.Value = true;
                }
            }
        }

        if (Symbols.Stm32HaveSdadc1.Value)
        {
            Stm32Sdadc1 = this.Config<bool>("STM32_SDADC1")
                .Prompt("SDADC1")
                .Default(false);
            if (Symbols.Stm32Sdadc1.Value)
            {
                Symbols.Stm32Sdadc.Value = true;
                if (Stm32Dma2.Value)
                {
                    Symbols.Stm32Sdadc1HaveDma.Value = true;
                }
            }
        }

        if (Symbols.Stm32HaveSdadc2.Value)
        {
            Stm32Sdadc2 = this.Config<bool>("STM32_SDADC2")
                .Prompt("SDADC2")
                .Default(false);
            if (Symbols.Stm32Sdadc2.Value)
            {
                Symbols.Stm32Sdadc.Value = true;
                if (Stm32Dma2.Value)
                {
                    Symbols.Stm32Sdadc2HaveDma.Value = true;
                }
            }
        }

        if (Symbols.Stm32HaveSdadc3.Value)
        {
            Stm32Sdadc3 = this.Config<bool>("STM32_SDADC3")
                .Prompt("SDADC3")
                .Default(false);
            if (Symbols.Stm32Sdadc3.Value)
            {
                Symbols.Stm32Sdadc.Value = true;
                if (Stm32Dma2.Value)
                {
                    Symbols.Stm32Sdadc3HaveDma.Value = true;
                }
            }
        }

        if (Symbols.Stm32HaveDac1.Value)
        {
            Stm32Dac1 = this.Config<bool>("STM32_DAC1")
                .Prompt("DAC1");
            if (Symbols.Stm32Dac1.Value)
            {
                if (!Symbols.ArchChipStm32u5.Value)
                {
                    Symbols.Stm32Dac.Value = true;
                }
            }
        }

        if (Symbols.Stm32HaveDac2.Value)
        {
            Stm32Dac2 = this.Config<bool>("STM32_DAC2")
                .Prompt("DAC2");
            if (Symbols.Stm32Dac2.Value)
            {
                Symbols.Stm32Dac.Value = true;
            }
        }

        if (Stm32Dac1.Value)
        {
            Stm32Dac1ch1 = this.Config<bool>("STM32_DAC1CH1")
                .Prompt("DAC1CH1")
                .Default(false);
        }

        if (Stm32Dac1.Value)
        {
            Stm32Dac1ch2 = this.Config<bool>("STM32_DAC1CH2")
                .Prompt("DAC1CH2")
                .Default(false);
        }

        if (Stm32Dac2.Value)
        {
            Stm32Dac2ch1 = this.Config<bool>("STM32_DAC2CH1")
                .Prompt("DAC2CH1")
                .Default(false);
        }

        if (Symbols.Stm32HaveDac3.Value)
        {
            Stm32Dac3 = this.Config<bool>("STM32_DAC3")
                .Prompt("DAC3")
                .Default(false);
            if (Symbols.Stm32Dac3.Value)
            {
                Symbols.Stm32Dac.Value = true;
            }
        }

        if (Stm32Dac3.Value)
        {
            Stm32Dac3ch1 = this.Config<bool>("STM32_DAC3CH1")
                .Prompt("DAC3CH1 Internal")
                .Default(false);
        }

        if (Stm32Dac3.Value)
        {
            Stm32Dac3ch2 = this.Config<bool>("STM32_DAC3CH2")
                .Prompt("DAC3CH2 Internal")
                .Default(false);
        }

        if (Symbols.Stm32HaveDac4.Value)
        {
            Stm32Dac4 = this.Config<bool>("STM32_DAC4")
                .Prompt("DAC4")
                .Default(false);
            if (Symbols.Stm32Dac4.Value)
            {
                Symbols.Stm32Dac.Value = true;
            }
        }

        if (Stm32Dac4.Value)
        {
            Stm32Dac4ch1 = this.Config<bool>("STM32_DAC4CH1")
                .Prompt("DAC4CH1 Internal")
                .Default(false);
        }

        if (Stm32Dac4.Value)
        {
            Stm32Dac4ch2 = this.Config<bool>("STM32_DAC4CH2")
                .Prompt("DAC4CH2 Internal")
                .Default(false);
        }

        if (Symbols.Stm32HaveMdf1.Value)
        {
            Stm32Mdf1 = this.Config<bool>("STM32_MDF1")
                .Prompt("MDF1")
                .Default(false);
        }

        if (Symbols.Stm32HaveAdf1.Value)
        {
            Stm32Adf1 = this.Config<bool>("STM32_ADF1")
                .Prompt("ADF1")
                .Default(false);
        }

        if ((Symbols.ArchChipStm32f7.Value || Symbols.ArchChipStm32l4.Value) && Symbols.Stm32HaveDfsdm1.Value)
        {
            Stm32Dfsdm1 = this.Config<bool>("STM32_DFSDM1")
                .Prompt("DFSDM1");
            if (Symbols.Stm32Dfsdm1.Value)
            {
                if (Symbols.ArchChipStm32f7.Value && Symbols.Stm32HaveDfsdm1.Value)
                {
                    Symbols.ArchHaveDfsdm1.Raw = "y";
                }
            }
        }

        if (Symbols.Stm32HaveCan1.Value)
        {
            Stm32Can1 = this.Config<bool>("STM32_CAN1")
                .Prompt("CAN1");
            if (Symbols.Stm32Can1.Value)
            {
                Symbols.Stm32Can.Value = true;
                Symbols.Can.Value = true;
            }
        }

        if (Symbols.Stm32HaveCan2.Value)
        {
            Stm32Can2 = this.Config<bool>("STM32_CAN2")
                .Prompt("CAN2");
            if (Symbols.Stm32Can2.Value)
            {
                Symbols.Stm32Can.Value = true;
                Symbols.Can.Value = true;
            }
        }

        if (Symbols.Stm32HaveCan3.Value)
        {
            Stm32Can3 = this.Config<bool>("STM32_CAN3")
                .Prompt("CAN3");
            if (Symbols.Stm32Can3.Value)
            {
                Symbols.Stm32Can.Value = true;
                Symbols.Can.Value = true;
            }
        }

        if (Symbols.Stm32HaveFdcan1.Value)
        {
            Stm32Fdcan1 = this.Config<bool>("STM32_FDCAN1")
                .Prompt("FDCAN1");
            if (Symbols.Stm32Fdcan1.Value)
            {
                if (!Symbols.ArchChipStm32u5.Value)
                {
                    Symbols.Stm32Fdcan.Value = true;
                }
            }
        }

        if (Symbols.Stm32HaveFdcan2.Value)
        {
            Stm32Fdcan2 = this.Config<bool>("STM32_FDCAN2")
                .Prompt("FDCAN2");
            if (Symbols.Stm32Fdcan2.Value)
            {
                Symbols.Stm32Fdcan.Value = true;
            }
        }

        if (Symbols.Stm32HaveFdcan3.Value)
        {
            Stm32Fdcan3 = this.Config<bool>("STM32_FDCAN3")
                .Prompt("FDCAN3");
            if (Symbols.Stm32Fdcan3.Value)
            {
                Symbols.Stm32Fdcan.Value = true;
            }
        }

        if (Symbols.Stm32HaveI2c5.Raw & (Symbols.Stm32Stm32u59xx.Raw | Symbols.Stm32Stm32u59axx.Raw | Symbols.Stm32Stm32u5a5xx.Raw | Symbols.Stm32Stm32u5a9xx.Raw))
        {
            Stm32I2c5 = this.Config<bool>("STM32_I2C5")
                .Prompt("I2C5")
                .Default(false);
            if (Symbols.Stm32I2c5.Value)
            {
                Symbols.Stm32I2c.Value = true;
            }
        }

        if (Symbols.Stm32HaveI2c6.Raw & (Symbols.Stm32Stm32u59xx.Raw | Symbols.Stm32Stm32u59axx.Raw | Symbols.Stm32Stm32u5a5xx.Raw | Symbols.Stm32Stm32u5a9xx.Raw))
        {
            Stm32I2c6 = this.Config<bool>("STM32_I2C6")
                .Prompt("I2C6")
                .Default(false);
            if (Symbols.Stm32I2c6.Value)
            {
                Symbols.Stm32I2c.Value = true;
            }
        }

        if (Symbols.Stm32HaveI2c1.Value)
        {
            Stm32I2c1 = this.Config<bool>("STM32_I2C1")
                .Prompt("I2C1");
            if (Symbols.Stm32I2c1.Value)
            {
                Symbols.Stm32I2c.Value = true;
                if (Symbols.ArchChipStm32wb.Value)
                {
                    Symbols.I2c.Value = true;
                }
            }
        }

        if (Symbols.Stm32HaveI2c2.Value)
        {
            Stm32I2c2 = this.Config<bool>("STM32_I2C2")
                .Prompt("I2C2");
            if (Symbols.Stm32I2c2.Value)
            {
                Symbols.Stm32I2c.Value = true;
            }
        }

        if (Symbols.Stm32HaveI2c3.Value)
        {
            Stm32I2c3 = this.Config<bool>("STM32_I2C3")
                .Prompt("I2C3");
            if (Symbols.Stm32I2c3.Value)
            {
                Symbols.Stm32I2c.Value = true;
                if (Symbols.ArchChipStm32wb.Value && Symbols.Stm32HaveI2c3.Value)
                {
                    Symbols.I2c.Value = true;
                }
            }
        }

        if (Symbols.Stm32HaveI2c4.Value)
        {
            Stm32I2c4 = this.Config<bool>("STM32_I2C4")
                .Prompt("I2C4");
            if (Symbols.Stm32I2c4.Value)
            {
                Symbols.Stm32I2c.Value = true;
            }
        }

        if (!Stm32I2c1.Value && Symbols.I2cSlave.Value)
        {
            Stm32I2c1Slave = this.Config<bool>("STM32_I2C1_SLAVE")
                .Prompt("I2C1 Slave")
                .Default(false);
            if (Symbols.Stm32I2c1Slave.Value)
            {
                Symbols.Stm32I2cSlave.Value = true;
            }
        }

        if (Symbols.Stm32HaveI2c2.Value && !Stm32I2c2.Value && Symbols.I2cSlave.Value)
        {
            Stm32I2c2Slave = this.Config<bool>("STM32_I2C2_SLAVE")
                .Prompt("I2C2 Slave")
                .Default(false);
            if (Symbols.Stm32I2c2Slave.Value)
            {
                Symbols.Stm32I2cSlave.Value = true;
            }
        }

        if (Symbols.Stm32HaveI2c3.Value && !Stm32I2c3.Value && Symbols.I2cSlave.Value)
        {
            Stm32I2c3Slave = this.Config<bool>("STM32_I2C3_SLAVE")
                .Prompt("I2C3 Slave")
                .Default(false);
            if (Symbols.Stm32I2c3Slave.Value)
            {
                Symbols.Stm32I2cSlave.Value = true;
            }
        }

        if (Symbols.Stm32HaveSpi1.Value)
        {
            Stm32Spi1 = this.Config<bool>("STM32_SPI1")
                .Prompt("SPI1");
            if (Symbols.Stm32Spi1.Value)
            {
                if (!Symbols.ArchChipStm32wl5.Value)
                {
                    Symbols.Spi.Value = true;
                }
                Symbols.Stm32Spi.Value = true;
            }
        }

        if (Symbols.Stm32HaveSpi2.Value)
        {
            Stm32Spi2 = this.Config<bool>("STM32_SPI2")
                .Prompt("SPI2");
            if (Symbols.Stm32Spi2.Value)
            {
                Symbols.Spi.Value = true;
                Symbols.Stm32Spi.Value = true;
            }
        }

        if (Symbols.Stm32HaveSpi3.Value)
        {
            Stm32Spi3 = this.Config<bool>("STM32_SPI3")
                .Prompt("SPI3");
            if (Symbols.Stm32Spi3.Value)
            {
                Symbols.Spi.Value = true;
                Symbols.Stm32Spi.Value = true;
            }
        }

        if (Symbols.Stm32HaveSpi4.Value)
        {
            Stm32Spi4 = this.Config<bool>("STM32_SPI4")
                .Prompt("SPI4");
            if (Symbols.Stm32Spi4.Value)
            {
                Symbols.Spi.Value = true;
                Symbols.Stm32Spi.Value = true;
            }
        }

        if (Symbols.Stm32HaveSpi5.Value)
        {
            Stm32Spi5 = this.Config<bool>("STM32_SPI5")
                .Prompt("SPI5");
            if (Symbols.Stm32Spi5.Value)
            {
                Symbols.Spi.Value = true;
                Symbols.Stm32Spi.Value = true;
            }
        }

        if (Symbols.Stm32HaveSpi6.Value)
        {
            Stm32Spi6 = this.Config<bool>("STM32_SPI6")
                .Prompt("SPI6");
            if (Symbols.Stm32Spi6.Value)
            {
                Symbols.Spi.Value = true;
                Symbols.Stm32Spi.Value = true;
            }
        }

        if (Symbols.Stm32HaveUart9.Value)
        {
            Stm32Uart9 = this.Config<bool>("STM32_UART9")
                .Prompt("UART9")
                .Default(false);
            if (Symbols.Stm32Uart9.Value)
            {
                Symbols.ArchHaveSerialTermios.Value = true;
                Symbols.Stm32Usart.Value = true;
            }
        }

        if (Symbols.Stm32HaveUart12.Value)
        {
            Stm32Uart12 = this.Config<bool>("STM32_UART12")
                .Prompt("UART12")
                .Default(false);
            if (Symbols.Stm32Uart12.Value)
            {
                Symbols.ArchHaveSerialTermios.Value = true;
                Symbols.Stm32Usart.Value = true;
            }
        }

        if (Symbols.Stm32HaveUsart10.Value)
        {
            Stm32Usart10 = this.Config<bool>("STM32_USART10")
                .Prompt("USART10")
                .Default(false);
            if (Symbols.Stm32Usart10.Value)
            {
                Symbols.ArchHaveSerialTermios.Value = true;
                Symbols.Stm32Usart.Value = true;
            }
        }

        if (Symbols.Stm32HaveUsart11.Value)
        {
            Stm32Usart11 = this.Config<bool>("STM32_USART11")
                .Prompt("USART11")
                .Default(false);
            if (Symbols.Stm32Usart11.Value)
            {
                Symbols.ArchHaveSerialTermios.Value = true;
                Symbols.Stm32Usart.Value = true;
            }
        }

        if (Symbols.Stm32HaveSwpmi.Value)
        {
            Stm32Swpmi = this.Config<bool>("STM32_SWPMI")
                .Prompt("SWPMI")
                .Default(false);
        }

        if (Symbols.Stm32HaveLpuart1.Value)
        {
            Stm32Lpuart1 = this.Config<bool>("STM32_LPUART1")
                .Prompt("LPUART1");
            if (Symbols.Stm32Lpuart1.Value)
            {
                if (Symbols.ArchChipStm32l4.Value && Symbols.Stm32HaveLpuart1.Value)
                {
                    Symbols.Lpuart1Serialdriver.Value = true;
                }
                Symbols.Stm32Usart.Value = true;
                if (!Symbols.Stm32HaveIpUsart.Value)
                {
                    Symbols.ArchHaveSerialTermios.Value = true;
                }
                if (Symbols.ArchChipStm32l4.Value && Symbols.Stm32HaveLpuart1.Value || Symbols.ArchChipStm32wb.Value && Symbols.Stm32HaveLpuart.Value)
                {
                    Symbols.ArchHaveLpuart1.Raw = "y";
                }
            }
        }

        if (Symbols.Stm32HaveUsart4.Value)
        {
            Stm32Usart4 = this.Config<bool>("STM32_USART4")
                .Prompt("USART4");
            if (Symbols.Stm32Usart4.Value)
            {
                Symbols.Stm32Usart.Value = true;
            }
        }

        if (Symbols.Stm32HaveUsart5.Value)
        {
            Stm32Usart5 = this.Config<bool>("STM32_USART5")
                .Prompt("USART5");
            if (Symbols.Stm32Usart5.Value)
            {
                Symbols.Stm32Usart.Value = true;
            }
        }

        if (Symbols.Stm32HaveUsart7.Value)
        {
            Stm32Usart7 = this.Config<bool>("STM32_USART7")
                .Prompt("USART7");
            if (Symbols.Stm32Usart7.Value)
            {
                Symbols.Stm32Usart.Value = true;
            }
        }

        if (Symbols.Stm32HaveUsart8.Value)
        {
            Stm32Usart8 = this.Config<bool>("STM32_USART8")
                .Prompt("USART8");
            if (Symbols.Stm32Usart8.Value)
            {
                Symbols.Stm32Usart.Value = true;
            }
        }

        if (Symbols.Stm32HaveUsart1.Value)
        {
            Stm32Usart1 = this.Config<bool>("STM32_USART1")
                .Prompt("USART1");
            if (Symbols.Stm32Usart1.Value)
            {
                Symbols.Stm32Usart.Value = true;
                if (!Symbols.Stm32HaveIpUsart.Value)
                {
                    Symbols.ArchHaveSerialTermios.Value = true;
                }
                if (Symbols.Stm32CommonF7H7.Value)
                {
                    Symbols.Usart1Serialdriver.Value = true;
                }
            }
        }

        if (Symbols.Stm32HaveUsart2.Value)
        {
            Stm32Usart2 = this.Config<bool>("STM32_USART2")
                .Prompt("USART2");
            if (Symbols.Stm32Usart2.Value)
            {
                Symbols.Stm32Usart.Value = true;
                if (!Symbols.Stm32HaveIpUsart.Value)
                {
                    Symbols.ArchHaveSerialTermios.Value = true;
                }
                if (Symbols.Stm32CommonF7H7.Value)
                {
                    Symbols.Usart2Serialdriver.Value = true;
                }
            }
        }

        if (Symbols.Stm32HaveUsart3.Value)
        {
            Stm32Usart3 = this.Config<bool>("STM32_USART3")
                .Prompt("USART3");
            if (Symbols.Stm32Usart3.Value)
            {
                Symbols.Stm32Usart.Value = true;
                if (!Symbols.Stm32HaveIpUsart.Value)
                {
                    Symbols.ArchHaveSerialTermios.Value = true;
                }
                if (Symbols.Stm32CommonF7H7.Value)
                {
                    Symbols.Usart3Serialdriver.Value = true;
                }
            }
        }

        if (Symbols.Stm32HaveUart4.Value)
        {
            Stm32Uart4 = this.Config<bool>("STM32_UART4")
                .Prompt("UART4");
            if (Symbols.Stm32Uart4.Value)
            {
                Symbols.Stm32Usart.Value = true;
                if (!Symbols.Stm32HaveIpUsart.Value)
                {
                    Symbols.ArchHaveSerialTermios.Value = true;
                }
                if (Symbols.Stm32CommonF7H7.Value)
                {
                    Symbols.Uart4Serialdriver.Value = true;
                }
            }
        }

        if (Symbols.Stm32HaveUart5.Value)
        {
            Stm32Uart5 = this.Config<bool>("STM32_UART5")
                .Prompt("UART5");
            if (Symbols.Stm32Uart5.Value)
            {
                Symbols.Stm32Usart.Value = true;
                if (!Symbols.Stm32HaveIpUsart.Value)
                {
                    Symbols.ArchHaveSerialTermios.Value = true;
                }
                if (Symbols.Stm32CommonF7H7.Value)
                {
                    Symbols.Uart5Serialdriver.Value = true;
                }
            }
        }

        if (Symbols.Stm32HaveUsart6.Value)
        {
            Stm32Usart6 = this.Config<bool>("STM32_USART6")
                .Prompt("USART6");
            if (Symbols.Stm32Usart6.Value)
            {
                Symbols.Stm32Usart.Value = true;
                if (!Symbols.Stm32HaveIpUsart.Value)
                {
                    Symbols.ArchHaveSerialTermios.Value = true;
                }
                if (Symbols.Stm32CommonF7H7.Value)
                {
                    Symbols.Usart6Serialdriver.Value = true;
                }
            }
        }

        if (Symbols.Stm32HaveUart7.Value)
        {
            Stm32Uart7 = this.Config<bool>("STM32_UART7")
                .Prompt("UART7");
            if (Symbols.Stm32Uart7.Value)
            {
                Symbols.Stm32Usart.Value = true;
                if (!Symbols.Stm32HaveIpUsart.Value)
                {
                    Symbols.ArchHaveSerialTermios.Value = true;
                }
                if (Symbols.Stm32CommonF7H7.Value)
                {
                    Symbols.Uart7Serialdriver.Value = true;
                }
            }
        }

        if (Symbols.Stm32HaveUart8.Value)
        {
            Stm32Uart8 = this.Config<bool>("STM32_UART8")
                .Prompt("UART8");
            if (Symbols.Stm32Uart8.Value)
            {
                Symbols.Stm32Usart.Value = true;
                if (!Symbols.Stm32HaveIpUsart.Value)
                {
                    Symbols.ArchHaveSerialTermios.Value = true;
                }
                if (Symbols.Stm32CommonF7H7.Value)
                {
                    Symbols.Uart8Serialdriver.Value = true;
                }
            }
        }

        if (Symbols.Stm32HaveLptim1.Value)
        {
            Stm32Lptim1 = this.Config<bool>("STM32_LPTIM1")
                .Prompt("LPTIM1");
            if (Symbols.Stm32Lptim1.Value)
            {
                if (Symbols.ArchChipStm32h7.Raw | Symbols.ArchChipStm32l4.Raw | Symbols.ArchChipStm32wb.Raw)
                {
                    Symbols.Stm32Lptim.Value = true;
                }
            }
        }

        if (Symbols.Stm32HaveTim1.Value)
        {
            Stm32Tim1 = this.Config<bool>("STM32_TIM1")
                .Prompt("TIM1");
            if (Symbols.Stm32Tim1.Value)
            {
                Symbols.Stm32Tim.Value = true;
            }
        }

        if (Symbols.Stm32HaveTim2.Value)
        {
            Stm32Tim2 = this.Config<bool>("STM32_TIM2")
                .Prompt("TIM2");
            if (Symbols.Stm32Tim2.Value)
            {
                Symbols.Stm32Tim.Value = true;
            }
        }

        if (Symbols.Stm32HaveTim3.Value)
        {
            Stm32Tim3 = this.Config<bool>("STM32_TIM3")
                .Prompt("TIM3");
            if (Symbols.Stm32Tim3.Value)
            {
                Symbols.Stm32Tim.Value = true;
            }
        }

        if (Symbols.Stm32HaveTim4.Value)
        {
            Stm32Tim4 = this.Config<bool>("STM32_TIM4")
                .Prompt("TIM4");
            if (Symbols.Stm32Tim4.Value)
            {
                Symbols.Stm32Tim.Value = true;
            }
        }

        if (Symbols.Stm32HaveTim5.Value)
        {
            Stm32Tim5 = this.Config<bool>("STM32_TIM5")
                .Prompt("TIM5");
            if (Symbols.Stm32Tim5.Value)
            {
                Symbols.Stm32Tim.Value = true;
            }
        }

        if (Symbols.Stm32HaveTim6.Value)
        {
            Stm32Tim6 = this.Config<bool>("STM32_TIM6")
                .Prompt("TIM6");
            if (Symbols.Stm32Tim6.Value)
            {
                Symbols.Stm32Tim.Value = true;
            }
        }

        if (Symbols.Stm32HaveTim7.Value)
        {
            Stm32Tim7 = this.Config<bool>("STM32_TIM7")
                .Prompt("TIM7");
            if (Symbols.Stm32Tim7.Value)
            {
                Symbols.Stm32Tim.Value = true;
            }
        }

        if (Symbols.Stm32HaveTim8.Value)
        {
            Stm32Tim8 = this.Config<bool>("STM32_TIM8")
                .Prompt("TIM8");
            if (Symbols.Stm32Tim8.Value)
            {
                Symbols.Stm32Tim.Value = true;
            }
        }

        if (Symbols.Stm32HaveTim9.Value)
        {
            Stm32Tim9 = this.Config<bool>("STM32_TIM9")
                .Prompt("TIM9");
            if (Symbols.Stm32Tim9.Value)
            {
                Symbols.Stm32Tim.Value = true;
            }
        }

        if (Symbols.Stm32HaveTim10.Value)
        {
            Stm32Tim10 = this.Config<bool>("STM32_TIM10")
                .Prompt("TIM10");
            if (Symbols.Stm32Tim10.Value)
            {
                Symbols.Stm32Tim.Value = true;
            }
        }

        if (Symbols.Stm32HaveTim11.Value)
        {
            Stm32Tim11 = this.Config<bool>("STM32_TIM11")
                .Prompt("TIM11");
            if (Symbols.Stm32Tim11.Value)
            {
                Symbols.Stm32Tim.Value = true;
            }
        }

        if (Symbols.Stm32HaveTim12.Value)
        {
            Stm32Tim12 = this.Config<bool>("STM32_TIM12")
                .Prompt("TIM12");
            if (Symbols.Stm32Tim12.Value)
            {
                Symbols.Stm32Tim.Value = true;
            }
        }

        if (Symbols.Stm32HaveTim13.Value)
        {
            Stm32Tim13 = this.Config<bool>("STM32_TIM13")
                .Prompt("TIM13");
            if (Symbols.Stm32Tim13.Value)
            {
                Symbols.Stm32Tim.Value = true;
            }
        }

        if (Symbols.Stm32HaveTim14.Value)
        {
            Stm32Tim14 = this.Config<bool>("STM32_TIM14")
                .Prompt("TIM14");
            if (Symbols.Stm32Tim14.Value)
            {
                Symbols.Stm32Tim.Value = true;
            }
        }

        if (Symbols.Stm32HaveTim15.Value)
        {
            Stm32Tim15 = this.Config<bool>("STM32_TIM15")
                .Prompt("TIM15");
            if (Symbols.Stm32Tim15.Value)
            {
                Symbols.Stm32Tim.Value = true;
            }
        }

        if (Symbols.Stm32HaveTim16.Value)
        {
            Stm32Tim16 = this.Config<bool>("STM32_TIM16")
                .Prompt("TIM16");
            if (Symbols.Stm32Tim16.Value)
            {
                Symbols.Stm32Tim.Value = true;
            }
        }

        if (Symbols.Stm32HaveTim17.Value)
        {
            Stm32Tim17 = this.Config<bool>("STM32_TIM17")
                .Prompt("TIM17");
            if (Symbols.Stm32Tim17.Value)
            {
                Symbols.Stm32Tim.Value = true;
            }
        }

        if (Symbols.ArchChipStm32h7.Raw | Symbols.ArchChipStm32u5.Raw | Symbols.ArchChipStm32wb.Raw | (RuleValue)(Symbols.ArchChipStm32l4.Value && Symbols.Stm32HaveLptim2.Value))
        {
            Stm32Lptim2 = this.Config<bool>("STM32_LPTIM2")
                .Prompt("LPTIM2");
            if (Symbols.Stm32Lptim2.Value)
            {
                if (Symbols.ArchChipStm32h7.Raw | Symbols.ArchChipStm32l4.Raw | Symbols.ArchChipStm32wb.Raw)
                {
                    Symbols.Stm32Lptim.Value = true;
                }
            }
        }

        if (Symbols.Stm32HaveLptim3.Value)
        {
            Stm32Lptim3 = this.Config<bool>("STM32_LPTIM3")
                .Prompt("LPTIM3");
            if (Symbols.Stm32Lptim3.Value)
            {
                if (Symbols.ArchChipStm32h7.Raw)
                {
                    Symbols.Stm32Lptim.Value = true;
                }
            }
        }

        if (Symbols.Stm32HaveLptim4.Value)
        {
            Stm32Lptim4 = this.Config<bool>("STM32_LPTIM4")
                .Prompt("LPTIM4");
            if (Symbols.Stm32Lptim4.Value)
            {
                if (Symbols.ArchChipStm32h7.Raw)
                {
                    Symbols.Stm32Lptim.Value = true;
                }
            }
        }

        if (Symbols.ArchChipStm32h7.Raw)
        {
            Stm32Lptim5 = this.Config<bool>("STM32_LPTIM5")
                .Prompt("LPTIM5");
            if (Symbols.Stm32Lptim5.Value)
            {
                Symbols.Stm32Lptim.Value = true;
            }
        }

        if (Symbols.Stm32HaveHrtim1.Value)
        {
            Stm32Hrtim1 = this.Config<bool>("STM32_HRTIM1")
                .Prompt("HRTIM1")
                .Default(false);
            if (Symbols.Stm32Hrtim1.Value)
            {
                Symbols.Stm32Hrtim.Value = true;
            }
        }

        if (Stm32Hrtim1.Value)
        {
            Stm32HrtimMaster = this.Config<bool>("STM32_HRTIM_MASTER")
                .Prompt("HRTIM MASTER")
                .Default(false)
                .Help("Enable HRTIM Master Timer");
        }

        if (Stm32Hrtim1.Value)
        {
            Stm32HrtimTima = this.Config<bool>("STM32_HRTIM_TIMA")
                .Prompt("HRTIM TIMA")
                .Default(false)
                .Help("Enable HRTIM Timer A");
        }

        if (Stm32Hrtim1.Value)
        {
            Stm32HrtimTimb = this.Config<bool>("STM32_HRTIM_TIMB")
                .Prompt("HRTIM TIMB")
                .Default(false)
                .Help("Enable HRTIM Timer B");
        }

        if (Stm32Hrtim1.Value)
        {
            Stm32HrtimTimc = this.Config<bool>("STM32_HRTIM_TIMC")
                .Prompt("HRTIM TIMC")
                .Default(false)
                .Help("Enable HRTIM Timer C");
        }

        if (Stm32Hrtim1.Value)
        {
            Stm32HrtimTimd = this.Config<bool>("STM32_HRTIM_TIMD")
                .Prompt("HRTIM TIMD")
                .Default(false)
                .Help("Enable HRTIM Timer D");
        }

        if (Stm32Hrtim1.Value)
        {
            Stm32HrtimTime = this.Config<bool>("STM32_HRTIM_TIME")
                .Prompt("HRTIM TIME")
                .Default(false)
                .Help("Enable HRTIM Timer E");
        }

        if (Symbols.Stm32HaveUsbfsMode.Value && Symbols.Stm32HaveUsbfs.Value)
        {
            SelectedStm32UsbfsMode = this.Choice<Stm32UsbfsMode>("STM32_USBFS_MODE", choice =>
            {
                choice.Prompt("USB FS Mode");
                choice.Default(Stm32UsbfsMode.None);
                choice.Help("Select the operating mode for the USB_DRD_FS peripheral.\nThe hardware supports Device or Host, but not simultaneously.");

                choice.Option(Stm32UsbfsMode.None, "STM32_USBFS_NONE", "Disabled");

                choice.Option(Stm32UsbfsMode.Device, "STM32_USBFS_DEVICE", "USB Device");
                if (choice.Is(Stm32UsbfsMode.Device))
                {
                    Symbols.Stm32Usbfs.Value = true;
                    Symbols.Usbdev.Value = true;
                }

                choice.Option(Stm32UsbfsMode.Host, "STM32_USBFS_HOST", "USB Host")
                    .Help("Enable USB host mode for USB_DRD_FS peripheral.");
                if (choice.Is(Stm32UsbfsMode.Host))
                {
                    Symbols.UsbhostHaveAsynch.Value = true;
                    Symbols.Usbhost.Value = true;
                }
            });
        }

        if (Symbols.Stm32HaveOtgfs.Value)
        {
            Stm32Otgfs = this.Config<bool>("STM32_OTGFS")
                .Prompt("OTG FS");
            if (Symbols.Stm32Otgfs.Value)
            {
                if (!Symbols.ArchChipStm32u5.Value && Symbols.Usbhost.Value)
                {
                    Symbols.UsbhostHaveAsynch.Value = true;
                }
            }
        }

        if (Symbols.Stm32HaveOtghs.Raw & (!Symbols.ArchChipStm32h7.Raw | Symbols.Experimental.Raw))
        {
            Stm32Otghs = this.Config<bool>("STM32_OTGHS")
                .Prompt("OTG HS");
            if (Symbols.Stm32Otghs.Value)
            {
                if (!Symbols.ArchChipStm32u5.Value && Symbols.Usbhost.Value)
                {
                    Symbols.UsbhostHaveAsynch.Value = true;
                }
            }
        }

        if (Symbols.ArchChipStm32f7.Value)
        {
            Stm32Otgfshs = this.Config<bool>("STM32_OTGFSHS")
                .Prompt("OTG FS/HS")
                .Default(false);
            if (Symbols.Stm32Otgfshs.Value)
            {
                if (Symbols.Usbhost.Value)
                {
                    Symbols.UsbhostHaveAsynch.Value = true;
                }
            }
        }

        if (Symbols.Stm32HaveUsbdev.Value)
        {
            Stm32Usb = this.Config<bool>("STM32_USB")
                .Prompt("USB Device");
            if (Symbols.Stm32Usb.Value)
            {
                Symbols.Usbdev.Value = true;
            }
        }

        if (Symbols.Stm32HaveUsbfs.Value)
        {
            Stm32Usbfs = this.Config<bool>("STM32_USBFS")
                .Prompt("USB Full Speed Device");
            if (Symbols.Stm32Usbfs.Value)
            {
                Symbols.Usbdev.Value = true;
                if (Symbols.Stm32CommonLegacy.Value || Symbols.ArchChipStm32l4.Value)
                {
                    Symbols.Usbdev.Value = true;
                }
            }
        }

        if (Symbols.Stm32CommonLegacy.Value && (Stm32Otgfs.Value || Stm32Otghs.Value))
        {
            Stm32Usbhost = this.Config<bool>("STM32_USBHOST")
                .Prompt("Enable USB Host Support")
                .Default(false);
            if (Symbols.Stm32Usbhost.Value)
            {
                Symbols.Usbhost.Value = true;
            }
        }

        if (Symbols.Stm32HaveUcpd.Value)
        {
            Stm32Ucpd = this.Config<bool>("STM32_UCPD")
                .Prompt("UCPD (USB Type C Power Delivery)")
                .Default(false);
            if (Symbols.Stm32Ucpd.Value)
            {
                Symbols.Usbdev.Value = true;
            }
        }

        if (Symbols.Stm32HaveUcpd1.Value)
        {
            Stm32Ucpd1 = this.Config<bool>("STM32_UCPD1")
                .Prompt("UCPD1")
                .Default(false);
        }

        if (Symbols.Stm32HaveCec.Value)
        {
            Stm32Cec = this.Config<bool>("STM32_CEC")
                .Prompt("CEC");
        }

        if (Symbols.Stm32CommonLegacy.Raw & !Symbols.Stm32f1Connectivityline.Raw & !Symbols.Stm32f1Valueline.Raw)
        {
            Stm32Sdio = this.Config<bool>("STM32_SDIO")
                .Prompt("SDIO");
            if (Symbols.Stm32Sdio.Value)
            {
                Symbols.ArchHaveSdio.Value = true;
                Symbols.ArchHaveSdiowaitWrcomplete.Value = true;
                Symbols.ArchHaveSdioPreflight.Value = true;
            }
        }

        if (Symbols.Stm32HaveSdmmc1.Value)
        {
            Stm32Sdmmc1 = this.Config<bool>("STM32_SDMMC1")
                .Prompt("SDMMC1");
            if (Symbols.Stm32Sdmmc1.Value)
            {
                if (!Symbols.ArchChipStm32u5.Value)
                {
                    Symbols.Stm32Sdmmc.Value = true;
                }
                if (!Symbols.ArchChipStm32u5.Value)
                {
                    Symbols.ArchHaveSdio.Value = true;
                }
                if (!Symbols.ArchChipStm32u5.Value)
                {
                    Symbols.ArchHaveSdiowaitWrcomplete.Value = true;
                }
                if (!Symbols.ArchChipStm32u5.Value)
                {
                    Symbols.ArchHaveSdioPreflight.Value = true;
                }
                if (Symbols.Stm32CommonF7H7.Value)
                {
                    Symbols.SdioBlocksetup.Value = true;
                }
                if (Symbols.ArchChipStm32l4.Value)
                {
                    Symbols.SchedHpwork.Value = true;
                }
                if (Symbols.ArchChipStm32l4.Value)
                {
                    Symbols.Stm32Sai1pll.Value = true;
                }
            }
        }

        if (Symbols.Stm32HaveSdmmc2.Value)
        {
            Stm32Sdmmc2 = this.Config<bool>("STM32_SDMMC2")
                .Prompt("SDMMC2");
            if (Symbols.Stm32Sdmmc2.Value)
            {
                if (!Symbols.ArchChipStm32u5.Value)
                {
                    Symbols.Stm32Sdmmc.Value = true;
                }
                if (!Symbols.ArchChipStm32u5.Value)
                {
                    Symbols.ArchHaveSdio.Value = true;
                }
                if (!Symbols.ArchChipStm32u5.Value)
                {
                    Symbols.ArchHaveSdiowaitWrcomplete.Value = true;
                }
                if (!Symbols.ArchChipStm32u5.Value)
                {
                    Symbols.ArchHaveSdioPreflight.Value = true;
                }
                if (!Symbols.ArchChipStm32u5.Value)
                {
                    Symbols.SdioBlocksetup.Value = true;
                }
            }
        }

        if (Symbols.ArchChipStm32f7.Value)
        {
            Stm32Spdifrx = this.Config<bool>("STM32_SPDIFRX")
                .Prompt("SPDIFRX");
        }

        if (Symbols.ArchChipStm32f7.Value && !Stm32Spi1.Value)
        {
            Stm32I2s1 = this.Config<bool>("STM32_I2S1")
                .Prompt("I2S1");
            if (Symbols.Stm32I2s1.Value)
            {
                Symbols.Stm32I2s.Value = true;
            }
        }

        if (Symbols.ArchChipStm32f7.Value && !Stm32Spi2.Value)
        {
            Stm32I2s2 = this.Config<bool>("STM32_I2S2")
                .Prompt("I2S2");
            if (Symbols.Stm32I2s2.Value)
            {
                Symbols.Stm32I2s.Value = true;
            }
        }

        if (Symbols.Stm32HaveI2s3.Value)
        {
            Stm32I2s3 = this.Config<bool>("STM32_I2S3")
                .Prompt("I2S3");
            if (Symbols.Stm32I2s3.Value)
            {
                if (Symbols.Stm32CommonLegacy.Value)
                {
                    Symbols.I2s.Value = true;
                }
                Symbols.Stm32I2s.Value = true;
            }
        }

        if (Symbols.Stm32HaveSpi2s2.Value)
        {
            Stm32Spi2s2 = this.Config<bool>("STM32_SPI2S2")
                .Prompt("SPI2S2");
            if (Symbols.Stm32Spi2s2.Value)
            {
                Symbols.Stm32Spi.Value = true;
            }
        }

        if (Symbols.Stm32HaveSai1.Value)
        {
            Stm32Sai1 = this.Config<bool>("STM32_SAI1")
                .Prompt("SAI1");
        }

        if ((Symbols.ArchChipStm32f7.Value || Symbols.ArchChipStm32l4.Value) && Stm32Sai1.Value)
        {
            Stm32Sai1A = this.Config<bool>("STM32_SAI1_A")
                .Prompt("SAI1 Block A");
            if (Symbols.Stm32Sai1A.Value)
            {
                Symbols.Audio.Value = true;
                Symbols.I2s.Value = true;
                Symbols.SchedHpwork.Value = true;
                Symbols.Stm32Sai.Value = true;
            }
        }

        if ((Symbols.ArchChipStm32f7.Value || Symbols.ArchChipStm32l4.Value) && Stm32Sai1.Value)
        {
            Stm32Sai1B = this.Config<bool>("STM32_SAI1_B")
                .Prompt("SAI1 Block B");
            if (Symbols.Stm32Sai1B.Value)
            {
                Symbols.Audio.Value = true;
                Symbols.I2s.Value = true;
                Symbols.SchedHpwork.Value = true;
                Symbols.Stm32Sai.Value = true;
            }
        }

        if (Symbols.Stm32HaveSai2.Value)
        {
            Stm32Sai2 = this.Config<bool>("STM32_SAI2")
                .Prompt("SAI2");
        }

        if ((Symbols.ArchChipStm32f7.Value || Symbols.ArchChipStm32l4.Value) && Stm32Sai2.Value)
        {
            Stm32Sai2A = this.Config<bool>("STM32_SAI2_A")
                .Prompt("SAI2 Block A");
            if (Symbols.Stm32Sai2A.Value)
            {
                Symbols.Audio.Value = true;
                Symbols.I2s.Value = true;
                Symbols.SchedHpwork.Value = true;
                Symbols.Stm32Sai.Value = true;
            }
        }

        if ((Symbols.ArchChipStm32f7.Value || Symbols.ArchChipStm32l4.Value) && Stm32Sai2.Value)
        {
            Stm32Sai2B = this.Config<bool>("STM32_SAI2_B")
                .Prompt("SAI2 Block B");
            if (Symbols.Stm32Sai2B.Value)
            {
                Symbols.Audio.Value = true;
                Symbols.I2s.Value = true;
                Symbols.SchedHpwork.Value = true;
                Symbols.Stm32Sai.Value = true;
            }
        }

        if (Symbols.Stm32HaveQspi1.Value)
        {
            Stm32Qspi1 = this.Config<bool>("STM32_QSPI1")
                .Prompt("QSPI1")
                .Default(false);
        }

        if (Symbols.Stm32HaveOctospim.Value)
        {
            Stm32Octospim = this.Config<bool>("STM32_OCTOSPIM")
                .Prompt("OCTOSPIM")
                .Default(false);
        }

        if (Symbols.Stm32HaveOctospi1.Value)
        {
            Stm32Octospi1 = this.Config<bool>("STM32_OCTOSPI1")
                .Prompt("OCTOSPI1")
                .Default(false);
        }

        if (Symbols.Stm32HaveOctospi2.Value)
        {
            Stm32Octospi2 = this.Config<bool>("STM32_OCTOSPI2")
                .Prompt("OCTOSPI2")
                .Default(false);
        }

        if (Symbols.Stm32HaveQspi.Value || Symbols.Stm32CommonF7H7.Value)
        {
            Stm32Qspi = this.Config<bool>("STM32_QSPI")
                .Prompt("QSPI (QUADSPI)")
                .Help("The STM32L4 QSPI block is intended to support one serial NOR flash device");
        }

        if (Symbols.Stm32HaveEthernet.Value)
        {
            Stm32Ethmac = this.Config<bool>("STM32_ETHMAC")
                .Prompt("Ethernet MAC");
            if (Symbols.Stm32Ethmac.Value)
            {
                Symbols.Netdevices.Value = true;
                Symbols.ArchHavePhy.Value = true;
                if (!Symbols.Stm32CommonLegacy.Value)
                {
                    Symbols.Stm32PhyHavePolled.Value = true;
                }
            }
        }

        if (Symbols.Stm32HaveIpCordicM3m4V1.Value && Symbols.MathCordicUseQ31.Value)
        {
            Stm32Cordic = this.Config<bool>("STM32_CORDIC")
                .Prompt("CORDIC Accelerator");
        }

        if (Symbols.Stm32HaveFmac.Value)
        {
            Stm32Fmac = this.Config<bool>("STM32_FMAC")
                .Prompt("FMAC (Filter Math Accelerator)");
        }

        if (Symbols.Stm32HaveDts.Value)
        {
            Stm32Dts = this.Config<bool>("STM32_DTS")
                .Prompt("DTS")
                .Default(false)
                .Help("Enable support for the on\u2011die digital temperature sensor (DTS)\nbuilt into STM32H5 devices.  When enabled, the driver will register\na `/dev/sensor_tempX` device using the common NuttX sensor framework.");
        }

        if (Symbols.Stm32HaveDcmiPssi.Value)
        {
            Stm32DcmiPssi = this.Config<bool>("STM32_DCMI_PSSI")
                .Prompt("DCMI_PSSI")
                .Default(false);
        }

        if (Symbols.Stm32HaveDcmi.Value)
        {
            Stm32Dcmi = this.Config<bool>("STM32_DCMI")
                .Prompt("DCMI")
                .Help("The devices embed a camera interface that can connect with camera\nmodules and CMOS sensors through an 8-bit to 14-bit parallel interface,\nto receive video data.");
        }

        if (Symbols.Stm32HaveIocompensation.Value)
        {
            Stm32SyscfgIocompensation = this.Config<bool>("STM32_SYSCFG_IOCOMPENSATION")
                .Prompt("SYSCFG I/O Compensation")
                .Help("By default the I/O compensation cell is not used. However when the I/O\noutput buffer speed is configured in 50 MHz or 100 MHz mode, it is\nrecommended to use the compensation cell for slew rate control on I/O\ntf(IO)out)/tr(IO)out commutation to reduce the I/O noise on power supply.\n\nThe I/O compensation cell can be used only when the supply voltage ranges\nfrom 2.4 to 3.6 V.");
            if (Symbols.Stm32SyscfgIocompensation.Value)
            {
                if (Symbols.ArchChipStm32h7.Raw)
                {
                    Symbols.Stm32Csi.Value = true;
                }
            }
        }

        if (Symbols.Stm32HaveJpeg.Value)
        {
            Stm32Jpeg = this.Config<bool>("STM32_JPEG")
                .Prompt("JPEG")
                .Help("The JPEG codec provides a hardware compressor and decompressor of JPEG\nimages with full management of JPEG headers.");
        }

        if (Symbols.Stm32HaveTsc.Value)
        {
            Stm32Tsc = this.Config<bool>("STM32_TSC")
                .Prompt("TSC");
        }

        if (Symbols.Stm32HaveComp1.Value)
        {
            Stm32Comp1 = this.Config<bool>("STM32_COMP1")
                .Prompt("COMP1");
            if (Symbols.Stm32Comp1.Value)
            {
                Symbols.Stm32Comp.Value = true;
            }
        }

        if (Symbols.Stm32HaveComp2.Value)
        {
            Stm32Comp2 = this.Config<bool>("STM32_COMP2")
                .Prompt("COMP2");
            if (Symbols.Stm32Comp2.Value)
            {
                Symbols.Stm32Comp.Value = true;
            }
        }

        if (Symbols.Stm32HaveComp3.Value)
        {
            Stm32Comp3 = this.Config<bool>("STM32_COMP3")
                .Prompt("COMP3")
                .Default(false);
            if (Symbols.Stm32Comp3.Value)
            {
                Symbols.Stm32Comp.Value = true;
            }
        }

        if (Symbols.Stm32HaveComp4.Value)
        {
            Stm32Comp4 = this.Config<bool>("STM32_COMP4")
                .Prompt("COMP4")
                .Default(false);
            if (Symbols.Stm32Comp4.Value)
            {
                Symbols.Stm32Comp.Value = true;
            }
        }

        if (Symbols.Stm32HaveComp5.Value)
        {
            Stm32Comp5 = this.Config<bool>("STM32_COMP5")
                .Prompt("COMP5")
                .Default(false);
            if (Symbols.Stm32Comp5.Value)
            {
                Symbols.Stm32Comp.Value = true;
            }
        }

        if (Symbols.Stm32HaveComp6.Value)
        {
            Stm32Comp6 = this.Config<bool>("STM32_COMP6")
                .Prompt("COMP6")
                .Default(false);
            if (Symbols.Stm32Comp6.Value)
            {
                Symbols.Stm32Comp.Value = true;
            }
        }

        if (Symbols.Stm32HaveComp7.Value)
        {
            Stm32Comp7 = this.Config<bool>("STM32_COMP7")
                .Prompt("COMP7")
                .Default(false);
            if (Symbols.Stm32Comp7.Value)
            {
                Symbols.Stm32Comp.Value = true;
            }
        }

        if (Symbols.Stm32HaveOpamp1.Value)
        {
            Stm32Opamp1 = this.Config<bool>("STM32_OPAMP1")
                .Prompt("OPAMP1")
                .Default(false);
            if (Symbols.Stm32Opamp1.Value)
            {
                Symbols.Stm32Opamp.Value = true;
            }
        }

        if (Symbols.Stm32HaveOpamp2.Value)
        {
            Stm32Opamp2 = this.Config<bool>("STM32_OPAMP2")
                .Prompt("OPAMP2")
                .Default(false);
            if (Symbols.Stm32Opamp2.Value)
            {
                Symbols.Stm32Opamp.Value = true;
            }
        }

        if (Symbols.Stm32HaveOpamp3.Value)
        {
            Stm32Opamp3 = this.Config<bool>("STM32_OPAMP3")
                .Prompt("OPAMP3")
                .Default(false);
            if (Symbols.Stm32Opamp3.Value)
            {
                Symbols.Stm32Opamp.Value = true;
            }
        }

        if (Symbols.Stm32HaveOpamp4.Value)
        {
            Stm32Opamp4 = this.Config<bool>("STM32_OPAMP4")
                .Prompt("OPAMP4")
                .Default(false);
            if (Symbols.Stm32Opamp4.Value)
            {
                Symbols.Stm32Opamp.Value = true;
            }
        }

        if (Symbols.Stm32HaveIpcc.Value)
        {
            Stm32Ipcc = this.Config<bool>("STM32_IPCC")
                .Prompt("IPCC")
                .Help("IPCC - Inter Processor Communication Controller. A very simple\ncharacter device stream driver to exchange data between\nCM0 and CM4.");
            if (Symbols.Stm32Ipcc.Value)
            {
                if (Symbols.ArchChipStm32wl5.Value)
                {
                    Symbols.Ipcc.Value = true;
                }
            }
        }

        if (Symbols.Stm32HaveHsem.Value)
        {
            Stm32Hsem = this.Config<bool>("STM32_HSEM")
                .Prompt("Hardware semaphore")
                .Default(false);
        }

        if (Symbols.Stm32HaveLcd.Value)
        {
            Stm32Lcd = this.Config<bool>("STM32_LCD")
                .Prompt("Segment LCD");
            if (Symbols.Stm32Lcd.Value)
            {
                if (Symbols.Stm32CommonF0L0G0C0.Value && Symbols.Stm32HaveLcd.Value)
                {
                    Symbols.Usbdev.Value = true;
                }
            }
        }

        if (Symbols.Stm32HaveDsihost.Value)
        {
            Stm32Dsihost = this.Config<bool>("STM32_DSIHOST")
                .Prompt("DSIHOST")
                .Help("The DSI Host is a dedicated peripheral for interfacing with MIPI DSI\ncompliant displays.");
        }

        if (Symbols.Stm32HaveLtdc.Value)
        {
            Stm32Ltdc = this.Config<bool>("STM32_LTDC")
                .Prompt("LTDC")
                .Help("The STM32 LTDC is an LCD-TFT Display Controller available on\nthe STM32F429 and STM32F439 devices.  It is a standard parallel\nvideo interface (HSYNC, VSYNC, etc.) for controlling TFT\nLCD displays.");
            if (Symbols.Stm32Ltdc.Value)
            {
                Symbols.Fb.Raw = "y";
            }
        }
    }
}
