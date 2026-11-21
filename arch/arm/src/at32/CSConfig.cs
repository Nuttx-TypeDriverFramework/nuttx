using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Arch.Arm.Src.At32;

internal sealed class At32Menu : Menu
{
    public enum At32ChipSelection { At32f437vm, At32f437rm, At32f437vg, At32f437rg, At32f435vm, At32f435rm, At32f435vg, At32f435rg }
    public enum OverrideFlashSizeDesignator { Default, Value8, B, C, E, G, I, M }
    public enum JtagConfiguration { Disable, FullEnable, NojntrstEnable, SwEnable }
    public Choice<At32ChipSelection> SelectedAt32ChipSelection { get; private set; } = null!;
    public Choice<OverrideFlashSizeDesignator> SelectedOverrideFlashSizeDesignator { get; private set; } = null!;
    public Config<bool> At32At32f43xx { get; private set; } = null!;
    public Config<bool> At32At32f435 { get; private set; } = null!;
    public Config<bool> At32At32f437 { get; private set; } = null!;
    public At32PeripheralSupportMenu PeripheralSupport { get; private set; } = null!;
    public Config<bool> At32Adc { get; private set; } = null!;
    public Config<bool> At32Dac { get; private set; } = null!;
    public Config<bool> At32Dma { get; private set; } = null!;
    public Config<bool> At32Dmamux { get; private set; } = null!;
    public Config<bool> At32Spi { get; private set; } = null!;
    public Config<bool> At32SpiDma { get; private set; } = null!;
    public Config<bool> At32I2s { get; private set; } = null!;
    public Config<bool> At32I2c { get; private set; } = null!;
    public Config<bool> At32Can { get; private set; } = null!;
    public Config<bool> At32Tim { get; private set; } = null!;
    public Config<bool> At32Pwm { get; private set; } = null!;
    public Config<bool> At32Cap { get; private set; } = null!;
    public Config<bool> At32NoextVectors { get; private set; } = null!;
    public Choice<JtagConfiguration> SelectedJtagConfiguration { get; private set; } = null!;
    public Config<bool> At32DisableIdleSleepDuringDebug { get; private set; } = null!;
    public Config<bool> At32Forcepower { get; private set; } = null!;
    public Config<bool> ArchBoardAt32CustomClockconfig { get; private set; } = null!;
    public Config<bool> At32Dmacapable { get; private set; } = null!;
    public Config<bool> At32ExternalRam { get; private set; } = null!;
    public Config<bool> At32TicklessSystick { get; private set; } = null!;
    public At32TimerConfigurationMenu TimerConfiguration { get; private set; } = null!;
    public At32AdcConfigurationMenu AdcConfiguration { get; private set; } = null!;
    public Config<bool> At32Usart { get; private set; } = null!;
    public Config<bool> At32UsartRxdma { get; private set; } = null!;
    public Config<bool> At32Serialdriver { get; private set; } = null!;
    public Config<bool> At321wiredriver { get; private set; } = null!;
    public Config<bool> At32Hciuart { get; private set; } = null!;
    public Config<bool> At32HciuartRxdma { get; private set; } = null!;
    public At32USArtConfigurationMenu USArtConfiguration { get; private set; } = null!;
    public At32SpiConfigurationMenu SpiConfiguration { get; private set; } = null!;
    public At32I2cConfigurationMenu I2cConfiguration { get; private set; } = null!;
    public At32SdioConfigurationMenu SdioConfiguration { get; private set; } = null!;
    public Config<bool> At32HaveRtcCounter { get; private set; } = null!;
    public Config<bool> At32HaveRtcSubseconds { get; private set; } = null!;
    public At32RtcConfigurationMenu RtcConfiguration { get; private set; } = null!;
    public At32EthernetMacConfigurationMenu EthernetMacConfiguration { get; private set; } = null!;
    public Config<bool> At32Usbhost { get; private set; } = null!;
    public At32UsbFsHostConfigurationMenu UsbFsHostConfiguration { get; private set; } = null!;
    public At32UsbFs2HostConfigurationMenu UsbFs2HostConfiguration { get; private set; } = null!;
    public At32UsbHostDebugConfigurationMenu UsbHostDebugConfiguration { get; private set; } = null!;
    public At32UsbFullSpeedDebugConfigurationMenu UsbFullSpeedDebugConfiguration { get; private set; } = null!;
    public At32OtgConfigurationMenu OtgConfiguration { get; private set; } = null!;
    public At32CanDriverConfigurationMenu CanDriverConfiguration { get; private set; } = null!;
    public At32QEncoderDriverMenu QEncoderDriver { get; private set; } = null!;

    internal At32Menu()
    {
        this.Comment("AT32 Configuration Options");

        if (Symbols.ArchChipAt32.Value)
        {
            SelectedAt32ChipSelection = this.Choice<At32ChipSelection>(choice =>
            {
                choice.Prompt("AT32 Chip Selection");
                choice.Default(At32ChipSelection.At32f437vm);

                choice.Option(At32ChipSelection.At32f437vm, "ARCH_CHIP_AT32F437VM", "AT32F437VM")
                    .Help("AT32F43X 100-pin , 4032KB FLASH, 384KB SRAM");
                if (choice.Is(At32ChipSelection.At32f437vm))
                {
                    Symbols.At32At32f43xx.Value = true;
                    Symbols.At32At32f437.Value = true;
                }

                choice.Option(At32ChipSelection.At32f437rm, "ARCH_CHIP_AT32F437RM", "AT32F437RM")
                    .Help("AT32F43X 64-pin , 4032KB FLASH, 384KB SRAM");
                if (choice.Is(At32ChipSelection.At32f437rm))
                {
                    Symbols.At32At32f43xx.Value = true;
                    Symbols.At32At32f437.Value = true;
                }

                choice.Option(At32ChipSelection.At32f437vg, "ARCH_CHIP_AT32F437VG", "AT32F437VG")
                    .Help("AT32F43X 100-pin , 1024KB FLASH, 384KB SRAM");
                if (choice.Is(At32ChipSelection.At32f437vg))
                {
                    Symbols.At32At32f43xx.Value = true;
                    Symbols.At32At32f437.Value = true;
                }

                choice.Option(At32ChipSelection.At32f437rg, "ARCH_CHIP_AT32F437RG", "AT32F437RG")
                    .Help("AT32F43X 64-pin , 1024KB FLASH, 384KB SRAM");
                if (choice.Is(At32ChipSelection.At32f437rg))
                {
                    Symbols.At32At32f43xx.Value = true;
                    Symbols.At32At32f437.Value = true;
                }

                choice.Option(At32ChipSelection.At32f435vm, "ARCH_CHIP_AT32F435VM", "AT32F435VM")
                    .Help("AT32F43X 100-pin , 4032KB FLASH, 384KB SRAM");
                if (choice.Is(At32ChipSelection.At32f435vm))
                {
                    Symbols.At32At32f43xx.Value = true;
                    Symbols.At32At32f435.Value = true;
                }

                choice.Option(At32ChipSelection.At32f435rm, "ARCH_CHIP_AT32F435RM", "AT32F435RM")
                    .Help("AT32F43X 64-pin , 4032KB FLASH, 384KB SRAM");
                if (choice.Is(At32ChipSelection.At32f435rm))
                {
                    Symbols.At32At32f43xx.Value = true;
                    Symbols.At32At32f435.Value = true;
                }

                choice.Option(At32ChipSelection.At32f435vg, "ARCH_CHIP_AT32F435VG", "AT32F435VG")
                    .Help("AT32F43X 100-pin , 1024KB FLASH, 384KB SRAM");
                if (choice.Is(At32ChipSelection.At32f435vg))
                {
                    Symbols.At32At32f43xx.Value = true;
                    Symbols.At32At32f435.Value = true;
                }

                choice.Option(At32ChipSelection.At32f435rg, "ARCH_CHIP_AT32F435RG", "AT32F435RG")
                    .Help("AT32F43X 64-pin , 1024KB FLASH, 384KB SRAM");
                if (choice.Is(At32ChipSelection.At32f435rg))
                {
                    Symbols.At32At32f43xx.Value = true;
                    Symbols.At32At32f435.Value = true;
                }
            });
        }

        if (Symbols.ArchChipAt32.Value)
        {
            SelectedOverrideFlashSizeDesignator = this.Choice<OverrideFlashSizeDesignator>(choice =>
            {
                choice.Prompt("Override Flash Size Designator");
                choice.Default(OverrideFlashSizeDesignator.Default);
                choice.Help("AT32F series parts numbering (sans the package type)\nends with a number or letter that designates the FLASH size.\n\n                Designator  Size in KiB\n                   8    64\n                   B    128\n                   C    256\n                   E    512\n                   G    1024\n                   I    2048\n                   M    4032\n\nThis configuration option defaults to using the configuration based\non that designator or the default smaller size if there is no last\ncharacter designator is present in the AT32 Chip Selection.\n\nExamples:\n   If the AT32F437VM is chosen, the Flash configuration would be\n   'M', if a variant of the part with a 4032 KiB Flash is released\n   in the future one could simply select the 'M' designator here.");

                choice.Option(OverrideFlashSizeDesignator.Default, "AT32_FLASH_CONFIG_DEFAULT", "Default");

                choice.Option(OverrideFlashSizeDesignator.Value8, "AT32_FLASH_CONFIG_8", "8 64KiB");

                choice.Option(OverrideFlashSizeDesignator.B, "AT32_FLASH_CONFIG_B", "B 128KiB");

                choice.Option(OverrideFlashSizeDesignator.C, "AT32_FLASH_CONFIG_C", "C 256KiB");

                choice.Option(OverrideFlashSizeDesignator.E, "AT32_FLASH_CONFIG_E", "E 512KiB");

                choice.Option(OverrideFlashSizeDesignator.G, "AT32_FLASH_CONFIG_G", "G 1024KiB");

                choice.Option(OverrideFlashSizeDesignator.I, "AT32_FLASH_CONFIG_I", "I 2048KiB");

                choice.Option(OverrideFlashSizeDesignator.M, "AT32_FLASH_CONFIG_M", "M 4032KiB");
            });
        }

        At32At32f43xx = this.Config<bool>("AT32_AT32F43XX")
            .Default(false);
        if (Symbols.At32At32f43xx.Value)
        {
            Symbols.ArchCortexm4.Value = true;
            Symbols.ArchHaveFpu.Value = true;
            Symbols.At32HaveFlashIcache.Raw = "y";
            Symbols.At32HaveFlashDcache.Raw = "y";
            Symbols.At32HaveSpi2.Value = true;
            Symbols.At32HaveI2c2.Value = true;
            Symbols.At32HaveIocompensation.Raw = "y";
            Symbols.At32HaveIpDbgmcuV2.Value = true;
            Symbols.At32HaveIpTimersV1.Value = true;
            Symbols.At32HaveIpAdcV1.Value = true;
            Symbols.At32HaveIpDacV1.Value = true;
            Symbols.At32HaveIpDmaV1.Value = true;
            Symbols.At32HaveDmamux.Value = true;
        }

        At32At32f435 = this.Config<bool>("AT32_AT32F435")
            .Default(false);
        if (Symbols.At32At32f435.Value)
        {
            Symbols.At32HaveFsmc.Value = true;
            Symbols.At32HaveUsart3.Value = true;
            Symbols.At32HaveUart4.Value = true;
            Symbols.At32HaveUart5.Value = true;
            Symbols.At32HaveUart7.Value = true;
            Symbols.At32HaveUart8.Value = true;
            Symbols.At32HaveUsart6.Value = true;
            Symbols.At32HaveTim1.Value = true;
            Symbols.At32HaveTim3.Value = true;
            Symbols.At32HaveTim4.Value = true;
            Symbols.At32HaveTim5.Value = true;
            Symbols.At32HaveTim6.Value = true;
            Symbols.At32HaveTim7.Value = true;
            Symbols.At32HaveTim8.Value = true;
            Symbols.At32HaveTim9.Value = true;
            Symbols.At32HaveTim10.Value = true;
            Symbols.At32HaveTim11.Value = true;
            Symbols.At32HaveTim12.Value = true;
            Symbols.At32HaveTim13.Value = true;
            Symbols.At32HaveTim14.Value = true;
            Symbols.At32HaveTim20.Value = true;
            Symbols.At32HaveAdc2.Value = true;
            Symbols.At32HaveAdc3.Value = true;
            Symbols.At32HaveCan1.Value = true;
            Symbols.At32HaveCan2.Value = true;
            Symbols.At32HaveDac1.Value = true;
            Symbols.At32HaveDac2.Value = true;
            Symbols.At32HaveSpi3.Value = true;
            Symbols.At32HaveI2s3.Value = true;
            Symbols.At32HaveI2c3.Value = true;
            Symbols.At32HaveOtgfs.Value = true;
            Symbols.At32HaveOtgfs2.Value = true;
        }

        At32At32f437 = this.Config<bool>("AT32_AT32F437")
            .Default(false);
        if (Symbols.At32At32f437.Value)
        {
            Symbols.At32HaveFsmc.Value = true;
            Symbols.At32HaveUsart3.Value = true;
            Symbols.At32HaveUart4.Value = true;
            Symbols.At32HaveUart5.Value = true;
            Symbols.At32HaveUsart6.Value = true;
            Symbols.At32HaveUart7.Value = true;
            Symbols.At32HaveUart8.Value = true;
            Symbols.At32HaveTim1.Value = true;
            Symbols.At32HaveTim2.Value = true;
            Symbols.At32HaveTim3.Value = true;
            Symbols.At32HaveTim4.Value = true;
            Symbols.At32HaveTim5.Value = true;
            Symbols.At32HaveTim6.Value = true;
            Symbols.At32HaveTim7.Value = true;
            Symbols.At32HaveTim8.Value = true;
            Symbols.At32HaveTim9.Value = true;
            Symbols.At32HaveTim10.Value = true;
            Symbols.At32HaveTim11.Value = true;
            Symbols.At32HaveTim12.Value = true;
            Symbols.At32HaveTim13.Value = true;
            Symbols.At32HaveTim14.Value = true;
            Symbols.At32HaveTim20.Value = true;
            Symbols.At32HaveAdc2.Value = true;
            Symbols.At32HaveAdc3.Value = true;
            Symbols.At32HaveCan1.Value = true;
            Symbols.At32HaveCan2.Value = true;
            Symbols.At32HaveDac1.Value = true;
            Symbols.At32HaveSpi3.Value = true;
            Symbols.At32HaveI2s3.Value = true;
            Symbols.At32HaveI2c3.Value = true;
            Symbols.At32HaveEthmac.Value = true;
            Symbols.At32HaveOtgfs.Value = true;
            Symbols.At32HaveOtgfs2.Value = true;
            Symbols.At32HaveSdio.Raw = "y";
            Symbols.At32HaveSdio2.Raw = "y";
        }

        PeripheralSupport = this.Add(new At32PeripheralSupportMenu());

        At32Adc = this.Config<bool>("AT32_ADC")
            .Default(false);

        At32Dac = this.Config<bool>("AT32_DAC")
            .Default(false);

        At32Dma = this.Config<bool>("AT32_DMA")
            .Default(false);

        At32Dmamux = this.Config<bool>("AT32_DMAMUX")
            .Default(false);

        At32Spi = this.Config<bool>("AT32_SPI")
            .Default(false);

        At32SpiDma = this.Config<bool>("AT32_SPI_DMA")
            .Default(false);

        At32I2s = this.Config<bool>("AT32_I2S")
            .Default(false);
        if (Symbols.At32I2s.Value)
        {
            Symbols.At32SpiDma.Value = true;
        }

        At32I2c = this.Config<bool>("AT32_I2C")
            .Default(false);

        At32Can = this.Config<bool>("AT32_CAN")
            .Default(false);

        At32Tim = this.Config<bool>("AT32_TIM")
            .Default(false);

        At32Pwm = this.Config<bool>("AT32_PWM")
            .Default(false);

        At32Cap = this.Config<bool>("AT32_CAP")
            .Default(false);

        At32NoextVectors = this.Config<bool>("AT32_NOEXT_VECTORS")
            .Prompt("Disable the ARMv7-M EXT vectors")
            .Default(false)
            .Help("Sometimes you may not need any Vector support beyond SysTick\nand wish to save memory. This applies only to ARMv7-M architectures.");

        SelectedJtagConfiguration = this.Choice<JtagConfiguration>(choice =>
        {
            choice.Prompt("JTAG Configuration");
            choice.Default(JtagConfiguration.Disable);
            choice.Help("JTAG Enable settings (by default JTAG-DP and SW-DP are disabled)");

            choice.Option(JtagConfiguration.Disable, "AT32_JTAG_DISABLE", "Disable all JTAG clocking");

            choice.Option(JtagConfiguration.FullEnable, "AT32_JTAG_FULL_ENABLE", "Enable full SWJ (JTAG-DP + SW-DP)");

            choice.Option(JtagConfiguration.NojntrstEnable, "AT32_JTAG_NOJNTRST_ENABLE", "Enable full SWJ (JTAG-DP + SW-DP) but without JNTRST");

            choice.Option(JtagConfiguration.SwEnable, "AT32_JTAG_SW_ENABLE", "Set JTAG-DP disabled and SW-DP enabled");
        });

        At32DisableIdleSleepDuringDebug = this.Config<bool>("AT32_DISABLE_IDLE_SLEEP_DURING_DEBUG")
            .Prompt("Disable IDLE Sleep (WFI) in debug mode")
            .Default(false)
            .Help("In debug configuration, disables the WFI instruction in the IDLE loop\nto prevent the JTAG from disconnecting.  With some JTAG debuggers, such\nas the ST-LINK2 with OpenOCD, if the ARM is put to sleep via the WFI\ninstruction, the debugger will disconnect, terminating the debug session.");

        At32Forcepower = this.Config<bool>("AT32_FORCEPOWER")
            .Prompt("Force power")
            .Default(false)
            .Help("Timer and I2C devices may need to the following to force power to be applied\nunconditionally at power up.  (Otherwise, the device is powered when it is\ninitialized).");

        ArchBoardAt32CustomClockconfig = this.Config<bool>("ARCH_BOARD_AT32_CUSTOM_CLOCKCONFIG")
            .Prompt("Custom clock configuration")
            .Default(false)
            .Help("Enables special, board-specific AT32 clock configuration.");

        if (Symbols.ArchDma.Value)
        {
            At32Dmacapable = this.Config<bool>("AT32_DMACAPABLE")
                .Prompt("Workaround non-DMA capable memory")
                .Default(true, when: () => (RuleValue)(At32At32f43xx.Value) & !Symbols.At32Ccmexclude.Raw)
                .Help("This option enables the DMA interface at32_dmacapable that can be\nused to check if it is possible to do DMA from the selected address.\nDrivers then may use this information to determine if they should\nattempt the DMA or fall back to a different transfer method.");
        }

        if (Symbols.At32Fsmc.Value || Symbols.At32Fmc.Value)
        {
            At32ExternalRam = this.Config<bool>("AT32_EXTERNAL_RAM")
                .Prompt("External RAM on FSMC/FMC")
                .Default(false)
                .Help("In addition to internal SRAM, external RAM may be available through the FSMC/FMC.");
            if (Symbols.At32ExternalRam.Value)
            {
                Symbols.ArchHaveHeap2.Value = true;
            }
        }

        if (Symbols.SchedTickless.Value)
        {
            At32TicklessSystick = this.Config<bool>("AT32_TICKLESS_SYSTICK")
                .Prompt("Tickless via SysTick")
                .Default(false)
                .Help("Use SysTick as Tickless clock.");
        }

        if (At32Tim.Value)
        {
            TimerConfiguration = this.Add(new At32TimerConfigurationMenu());
        }

        if (At32Adc.Value)
        {
            AdcConfiguration = this.Add(new At32AdcConfigurationMenu());
        }

        At32Usart = this.Config<bool>("AT32_USART")
            .Default(false);

        At32UsartRxdma = this.Config<bool>("AT32_USART_RXDMA")
            .Default(false);

        At32Serialdriver = this.Config<bool>("AT32_SERIALDRIVER")
            .Default(false);

        At321wiredriver = this.Config<bool>("AT32_1WIREDRIVER")
            .Default(false);

        At32Hciuart = this.Config<bool>("AT32_HCIUART")
            .Default(false);

        At32HciuartRxdma = this.Config<bool>("AT32_HCIUART_RXDMA")
            .Default(false);

        if (At32Usart.Value)
        {
            USArtConfiguration = this.Add(new At32USArtConfigurationMenu());
        }

        if (At32Spi.Value)
        {
            SpiConfiguration = this.Add(new At32SpiConfigurationMenu());
        }

        if (At32I2c.Value)
        {
            I2cConfiguration = this.Add(new At32I2cConfigurationMenu());
        }

        if (Symbols.At32Sdio.Value || Symbols.At32Sdio2.Value)
        {
            SdioConfiguration = this.Add(new At32SdioConfigurationMenu());
        }

        At32HaveRtcCounter = this.Config<bool>("AT32_HAVE_RTC_COUNTER")
            .Default(false);

        At32HaveRtcSubseconds = this.Config<bool>("AT32_HAVE_RTC_SUBSECONDS")
            .Default(false);
        if (Symbols.At32HaveRtcSubseconds.Value)
        {
            Symbols.ArchHaveRtcSubseconds.Value = true;
        }

        if (Symbols.At32Rtc.Value)
        {
            RtcConfiguration = this.Add(new At32RtcConfigurationMenu());
        }

        if (Symbols.At32Ethmac.Value)
        {
            EthernetMacConfiguration = this.Add(new At32EthernetMacConfigurationMenu());
        }

        if (Symbols.At32Otgfs.Value || Symbols.At32Otgfs2.Value)
        {
            At32Usbhost = this.Config<bool>("AT32_USBHOST")
                .Prompt("Enable USB Host Support")
                .Default(false);
            if (Symbols.At32Usbhost.Value)
            {
                Symbols.Usbhost.Value = true;
            }
        }

        if (Symbols.At32Otgfs.Value && At32Usbhost.Value)
        {
            UsbFsHostConfiguration = this.Add(new At32UsbFsHostConfigurationMenu());
        }

        if (Symbols.At32Otgfs2.Value && At32Usbhost.Value)
        {
            UsbFs2HostConfiguration = this.Add(new At32UsbFs2HostConfigurationMenu());
        }

        if (At32Usbhost.Value)
        {
            UsbHostDebugConfiguration = this.Add(new At32UsbHostDebugConfigurationMenu());
        }

        this.Comment("USB Device Configuration");

        if (Symbols.At32Usbfs.Value)
        {
            UsbFullSpeedDebugConfiguration = this.Add(new At32UsbFullSpeedDebugConfigurationMenu());
        }

        if (Symbols.At32Otgfs.Value || Symbols.At32Otgfs2.Value)
        {
            OtgConfiguration = this.Add(new At32OtgConfigurationMenu());
        }

        if (At32Can.Value)
        {
            CanDriverConfiguration = this.Add(new At32CanDriverConfigurationMenu());
        }

        if (Symbols.SensorsQencoder.Value)
        {
            if (Symbols.At32Tim1.Value || Symbols.At32Tim2.Value || Symbols.At32Tim3.Value || Symbols.At32Tim4.Value || Symbols.At32Tim5.Value || Symbols.At32Tim8.Value)
            {
                QEncoderDriver = this.Add(new At32QEncoderDriverMenu());
            }
        }
    }
}

internal sealed class At32PeripheralSupportMenu : Menu
{
    public Config<bool> At32HaveOverdrive { get; private set; } = null!;
    public Config<bool> At32HaveAes { get; private set; } = null!;
    public Config<bool> At32HaveDma1Chan8 { get; private set; } = null!;
    public Config<bool> At32HaveDma2Chan678 { get; private set; } = null!;
    public Config<bool> At32HaveDmamux { get; private set; } = null!;
    public Config<bool> At32HaveUsbdev { get; private set; } = null!;
    public Config<bool> At32HaveUsbfs { get; private set; } = null!;
    public Config<bool> At32HaveOtgfs { get; private set; } = null!;
    public Config<bool> At32HaveOtgfs2 { get; private set; } = null!;
    public Config<bool> At32HaveFmc { get; private set; } = null!;
    public Config<bool> At32HaveFmac { get; private set; } = null!;
    public Config<bool> At32HaveFsmc { get; private set; } = null!;
    public Config<bool> At32HaveUsart3 { get; private set; } = null!;
    public Config<bool> At32HaveUart4 { get; private set; } = null!;
    public Config<bool> At32HaveUart5 { get; private set; } = null!;
    public Config<bool> At32HaveUsart6 { get; private set; } = null!;
    public Config<bool> At32HaveUart7 { get; private set; } = null!;
    public Config<bool> At32HaveUart8 { get; private set; } = null!;
    public Config<bool> At32HaveTim1 { get; private set; } = null!;
    public Config<bool> At32HaveTim2 { get; private set; } = null!;
    public Config<bool> At32HaveTim3 { get; private set; } = null!;
    public Config<bool> At32HaveTim4 { get; private set; } = null!;
    public Config<bool> At32HaveTim5 { get; private set; } = null!;
    public Config<bool> At32HaveTim6 { get; private set; } = null!;
    public Config<bool> At32HaveTim7 { get; private set; } = null!;
    public Config<bool> At32HaveTim8 { get; private set; } = null!;
    public Config<bool> At32HaveTim9 { get; private set; } = null!;
    public Config<bool> At32HaveTim10 { get; private set; } = null!;
    public Config<bool> At32HaveTim11 { get; private set; } = null!;
    public Config<bool> At32HaveTim12 { get; private set; } = null!;
    public Config<bool> At32HaveTim13 { get; private set; } = null!;
    public Config<bool> At32HaveTim14 { get; private set; } = null!;
    public Config<bool> At32HaveTim15 { get; private set; } = null!;
    public Config<bool> At32HaveTim16 { get; private set; } = null!;
    public Config<bool> At32HaveTim17 { get; private set; } = null!;
    public Config<bool> At32HaveTim18 { get; private set; } = null!;
    public Config<bool> At32HaveTim19 { get; private set; } = null!;
    public Config<bool> At32HaveTim20 { get; private set; } = null!;
    public Config<bool> At32HaveAdc1 { get; private set; } = null!;
    public Config<bool> At32HaveAdc2 { get; private set; } = null!;
    public Config<bool> At32HaveAdc3 { get; private set; } = null!;
    public Config<bool> At32HaveAdc4 { get; private set; } = null!;
    public Config<bool> At32HaveAdc5 { get; private set; } = null!;
    public Config<bool> At32HaveAdc1Dma { get; private set; } = null!;
    public Config<bool> At32HaveAdc2Dma { get; private set; } = null!;
    public Config<bool> At32HaveAdc3Dma { get; private set; } = null!;
    public Config<bool> At32HaveAdc4Dma { get; private set; } = null!;
    public Config<bool> At32HaveAdc5Dma { get; private set; } = null!;
    public Config<bool> At32HaveCan1 { get; private set; } = null!;
    public Config<bool> At32HaveCan2 { get; private set; } = null!;
    public Config<bool> At32HaveDac1 { get; private set; } = null!;
    public Config<bool> At32HaveDac2 { get; private set; } = null!;
    public Config<bool> At32HaveDac3 { get; private set; } = null!;
    public Config<bool> At32HaveDac4 { get; private set; } = null!;
    public Config<bool> At32HaveQspi { get; private set; } = null!;
    public Config<bool> At32HaveEthmac { get; private set; } = null!;
    public Config<bool> At32HaveI2c2 { get; private set; } = null!;
    public Config<bool> At32HaveI2c3 { get; private set; } = null!;
    public Config<bool> At32HaveSpi2 { get; private set; } = null!;
    public Config<bool> At32HaveSpi3 { get; private set; } = null!;
    public Config<bool> At32HaveI2s3 { get; private set; } = null!;
    public Config<bool> At32HaveSpi4 { get; private set; } = null!;
    public Config<bool> At32HaveI2spll { get; private set; } = null!;
    public Config<bool> At32HaveIpDbgmcuV1 { get; private set; } = null!;
    public Config<bool> At32HaveIpDbgmcuV2 { get; private set; } = null!;
    public Config<bool> At32HaveIpDbgmcuV3 { get; private set; } = null!;
    public Config<bool> At32HaveIpDmaV1 { get; private set; } = null!;
    public Config<bool> At32HaveIpDmaV2 { get; private set; } = null!;
    public Config<bool> At32HaveIpTimersV1 { get; private set; } = null!;
    public Config<bool> At32HaveIpTimersV2 { get; private set; } = null!;
    public Config<bool> At32HaveIpTimersV3 { get; private set; } = null!;
    public Config<bool> At32HaveIpAdcV1 { get; private set; } = null!;
    public Config<bool> At32HaveIpAdcV1Basic { get; private set; } = null!;
    public Config<bool> At32HaveIpAdcV2 { get; private set; } = null!;
    public Config<bool> At32HaveIpAdcV2Basic { get; private set; } = null!;
    public Config<bool> At32HaveIpDacV1 { get; private set; } = null!;
    public Config<bool> At32HaveIpDacV2 { get; private set; } = null!;
    public Config<bool> At32Adc1 { get; private set; } = null!;
    public Config<bool> At32Adc2 { get; private set; } = null!;
    public Config<bool> At32Adc3 { get; private set; } = null!;
    public Config<bool> At32Adc4 { get; private set; } = null!;
    public Config<bool> At32Adc5 { get; private set; } = null!;
    public Config<bool> At32Can1 { get; private set; } = null!;
    public Config<bool> At32Can2 { get; private set; } = null!;
    public Config<bool> At32Ccmdataram { get; private set; } = null!;
    public Config<bool> At32Aes { get; private set; } = null!;
    public Config<bool> At32Cec { get; private set; } = null!;
    public Config<bool> At32Crc { get; private set; } = null!;
    public Config<bool> At32Crs { get; private set; } = null!;
    public Config<bool> At32Dma1 { get; private set; } = null!;
    public Config<bool> At32Dma2 { get; private set; } = null!;
    public Config<bool> At32Dmamux1 { get; private set; } = null!;
    public Config<bool> At32Dmamux2 { get; private set; } = null!;
    public Config<bool> At32Dac1 { get; private set; } = null!;
    public Config<bool> At32Dac1ch1 { get; private set; } = null!;
    public Config<bool> At32Dac1ch2 { get; private set; } = null!;
    public Config<bool> At32Dac2 { get; private set; } = null!;
    public Config<bool> At32Dac2ch1 { get; private set; } = null!;
    public Config<bool> At32Dac3 { get; private set; } = null!;
    public Config<bool> At32Dac3ch1 { get; private set; } = null!;
    public Config<bool> At32Dac3ch2 { get; private set; } = null!;
    public Config<bool> At32Dac4 { get; private set; } = null!;
    public Config<bool> At32Dac4ch1 { get; private set; } = null!;
    public Config<bool> At32Dac4ch2 { get; private set; } = null!;
    public Config<bool> At32Dcmi { get; private set; } = null!;
    public Config<bool> At32Ethmac { get; private set; } = null!;
    public Config<bool> At32Fsmc { get; private set; } = null!;
    public Config<bool> At32Fmc { get; private set; } = null!;
    public Config<bool> At32Fmac { get; private set; } = null!;
    public Config<bool> At32I2c1 { get; private set; } = null!;
    public Config<bool> At32I2c2 { get; private set; } = null!;
    public Config<bool> At32I2c3 { get; private set; } = null!;
    public Config<bool> At32Rtc { get; private set; } = null!;
    public Config<bool> At32Otgfs { get; private set; } = null!;
    public Config<bool> At32Otgfs2 { get; private set; } = null!;
    public Config<bool> At32Pwr { get; private set; } = null!;
    public Config<bool> At32Qspi { get; private set; } = null!;
    public Config<bool> At32Sdio { get; private set; } = null!;
    public Config<bool> At32Sdio2 { get; private set; } = null!;
    public Config<bool> At32Spi1 { get; private set; } = null!;
    public Config<bool> At32Spi2 { get; private set; } = null!;
    public Config<bool> At32Spi3 { get; private set; } = null!;
    public Config<bool> At32I2s3 { get; private set; } = null!;
    public Config<bool> At32Spi4 { get; private set; } = null!;
    public Config<bool> At32Syscfg { get; private set; } = null!;
    public Config<bool> At32Tim1 { get; private set; } = null!;
    public Config<bool> At32Tim2 { get; private set; } = null!;
    public Config<bool> At32Tim3 { get; private set; } = null!;
    public Config<bool> At32Tim4 { get; private set; } = null!;
    public Config<bool> At32Tim5 { get; private set; } = null!;
    public Config<bool> At32Tim6 { get; private set; } = null!;
    public Config<bool> At32Tim7 { get; private set; } = null!;
    public Config<bool> At32Tim8 { get; private set; } = null!;
    public Config<bool> At32Tim9 { get; private set; } = null!;
    public Config<bool> At32Tim10 { get; private set; } = null!;
    public Config<bool> At32Tim11 { get; private set; } = null!;
    public Config<bool> At32Tim12 { get; private set; } = null!;
    public Config<bool> At32Tim13 { get; private set; } = null!;
    public Config<bool> At32Tim14 { get; private set; } = null!;
    public Config<bool> At32Tim15 { get; private set; } = null!;
    public Config<bool> At32Tim16 { get; private set; } = null!;
    public Config<bool> At32Tim17 { get; private set; } = null!;
    public Config<bool> At32Tim20 { get; private set; } = null!;
    public Config<bool> At32Usart1 { get; private set; } = null!;
    public Config<bool> At32Usart2 { get; private set; } = null!;
    public Config<bool> At32Usart3 { get; private set; } = null!;
    public Config<bool> At32Uart4 { get; private set; } = null!;
    public Config<bool> At32Uart5 { get; private set; } = null!;
    public Config<bool> At32Usart6 { get; private set; } = null!;
    public Config<bool> At32Uart7 { get; private set; } = null!;
    public Config<bool> At32Uart8 { get; private set; } = null!;
    public Config<bool> At32Usb { get; private set; } = null!;
    public Config<bool> At32Usbfs { get; private set; } = null!;
    public Config<bool> At32Ucpd { get; private set; } = null!;
    public Config<bool> At32Iwdg { get; private set; } = null!;
    public Config<bool> At32Wwdg { get; private set; } = null!;

    internal At32PeripheralSupportMenu() : base("AT32 Peripheral Support")
    {
        At32HaveOverdrive = this.Config<bool>("AT32_HAVE_OVERDRIVE")
            .Default(false);

        At32HaveAes = this.Config<bool>("AT32_HAVE_AES")
            .Default(false);

        At32HaveDma1Chan8 = this.Config<bool>("AT32_HAVE_DMA1_CHAN8")
            .Default(false);

        At32HaveDma2Chan678 = this.Config<bool>("AT32_HAVE_DMA2_CHAN678")
            .Default(false);

        At32HaveDmamux = this.Config<bool>("AT32_HAVE_DMAMUX")
            .Default(false);

        At32HaveUsbdev = this.Config<bool>("AT32_HAVE_USBDEV")
            .Default(false);

        At32HaveUsbfs = this.Config<bool>("AT32_HAVE_USBFS")
            .Default(false);

        At32HaveOtgfs = this.Config<bool>("AT32_HAVE_OTGFS")
            .Default(false);

        At32HaveOtgfs2 = this.Config<bool>("AT32_HAVE_OTGFS2")
            .Default(false);

        At32HaveFmc = this.Config<bool>("AT32_HAVE_FMC")
            .Default(false);

        At32HaveFmac = this.Config<bool>("AT32_HAVE_FMAC")
            .Default(false);

        At32HaveFsmc = this.Config<bool>("AT32_HAVE_FSMC")
            .Default(false);

        At32HaveUsart3 = this.Config<bool>("AT32_HAVE_USART3")
            .Default(false);

        At32HaveUart4 = this.Config<bool>("AT32_HAVE_UART4")
            .Default(false);

        At32HaveUart5 = this.Config<bool>("AT32_HAVE_UART5")
            .Default(false);

        At32HaveUsart6 = this.Config<bool>("AT32_HAVE_USART6")
            .Default(false);

        At32HaveUart7 = this.Config<bool>("AT32_HAVE_UART7")
            .Default(false);

        At32HaveUart8 = this.Config<bool>("AT32_HAVE_UART8")
            .Default(false);

        At32HaveTim1 = this.Config<bool>("AT32_HAVE_TIM1")
            .Default(false);

        At32HaveTim2 = this.Config<bool>("AT32_HAVE_TIM2")
            .Default(false);

        At32HaveTim3 = this.Config<bool>("AT32_HAVE_TIM3")
            .Default(false);

        At32HaveTim4 = this.Config<bool>("AT32_HAVE_TIM4")
            .Default(false);

        At32HaveTim5 = this.Config<bool>("AT32_HAVE_TIM5")
            .Default(false);

        At32HaveTim6 = this.Config<bool>("AT32_HAVE_TIM6")
            .Default(false);

        At32HaveTim7 = this.Config<bool>("AT32_HAVE_TIM7")
            .Default(false);

        At32HaveTim8 = this.Config<bool>("AT32_HAVE_TIM8")
            .Default(false);

        At32HaveTim9 = this.Config<bool>("AT32_HAVE_TIM9")
            .Default(false);

        At32HaveTim10 = this.Config<bool>("AT32_HAVE_TIM10")
            .Default(false);

        At32HaveTim11 = this.Config<bool>("AT32_HAVE_TIM11")
            .Default(false);

        At32HaveTim12 = this.Config<bool>("AT32_HAVE_TIM12")
            .Default(false);

        At32HaveTim13 = this.Config<bool>("AT32_HAVE_TIM13")
            .Default(false);

        At32HaveTim14 = this.Config<bool>("AT32_HAVE_TIM14")
            .Default(false);

        At32HaveTim15 = this.Config<bool>("AT32_HAVE_TIM15")
            .Default(false);

        At32HaveTim16 = this.Config<bool>("AT32_HAVE_TIM16")
            .Default(false);

        At32HaveTim17 = this.Config<bool>("AT32_HAVE_TIM17")
            .Default(false);

        At32HaveTim18 = this.Config<bool>("AT32_HAVE_TIM18")
            .Default(false);

        At32HaveTim19 = this.Config<bool>("AT32_HAVE_TIM19")
            .Default(false);

        At32HaveTim20 = this.Config<bool>("AT32_HAVE_TIM20")
            .Default(false);

        At32HaveAdc1 = this.Config<bool>("AT32_HAVE_ADC1")
            .Default(true);

        At32HaveAdc2 = this.Config<bool>("AT32_HAVE_ADC2")
            .Default(false);

        At32HaveAdc3 = this.Config<bool>("AT32_HAVE_ADC3")
            .Default(false);

        At32HaveAdc4 = this.Config<bool>("AT32_HAVE_ADC4")
            .Default(false);

        At32HaveAdc5 = this.Config<bool>("AT32_HAVE_ADC5")
            .Default(false);

        At32HaveAdc1Dma = this.Config<bool>("AT32_HAVE_ADC1_DMA")
            .Default(false);

        At32HaveAdc2Dma = this.Config<bool>("AT32_HAVE_ADC2_DMA")
            .Default(false);

        At32HaveAdc3Dma = this.Config<bool>("AT32_HAVE_ADC3_DMA")
            .Default(false);

        At32HaveAdc4Dma = this.Config<bool>("AT32_HAVE_ADC4_DMA")
            .Default(false);

        At32HaveAdc5Dma = this.Config<bool>("AT32_HAVE_ADC5_DMA")
            .Default(false);

        At32HaveCan1 = this.Config<bool>("AT32_HAVE_CAN1")
            .Default(false);

        At32HaveCan2 = this.Config<bool>("AT32_HAVE_CAN2")
            .Default(false);

        At32HaveDac1 = this.Config<bool>("AT32_HAVE_DAC1")
            .Default(false);

        At32HaveDac2 = this.Config<bool>("AT32_HAVE_DAC2")
            .Default(false);

        At32HaveDac3 = this.Config<bool>("AT32_HAVE_DAC3")
            .Default(false);

        At32HaveDac4 = this.Config<bool>("AT32_HAVE_DAC4")
            .Default(false);

        At32HaveQspi = this.Config<bool>("AT32_HAVE_QSPI")
            .Default(false);

        At32HaveEthmac = this.Config<bool>("AT32_HAVE_ETHMAC")
            .Default(false);

        At32HaveI2c2 = this.Config<bool>("AT32_HAVE_I2C2")
            .Default(false);

        At32HaveI2c3 = this.Config<bool>("AT32_HAVE_I2C3")
            .Default(false);

        At32HaveSpi2 = this.Config<bool>("AT32_HAVE_SPI2")
            .Default(false);

        At32HaveSpi3 = this.Config<bool>("AT32_HAVE_SPI3")
            .Default(false);

        At32HaveI2s3 = this.Config<bool>("AT32_HAVE_I2S3")
            .Default(false);

        At32HaveSpi4 = this.Config<bool>("AT32_HAVE_SPI4")
            .Default(false);

        At32HaveI2spll = this.Config<bool>("AT32_HAVE_I2SPLL")
            .Default(false);

        At32HaveIpDbgmcuV1 = this.Config<bool>("AT32_HAVE_IP_DBGMCU_V1")
            .Default(false);

        At32HaveIpDbgmcuV2 = this.Config<bool>("AT32_HAVE_IP_DBGMCU_V2")
            .Default(false);

        At32HaveIpDbgmcuV3 = this.Config<bool>("AT32_HAVE_IP_DBGMCU_V3")
            .Default(false);

        At32HaveIpDmaV1 = this.Config<bool>("AT32_HAVE_IP_DMA_V1")
            .Default(false);

        At32HaveIpDmaV2 = this.Config<bool>("AT32_HAVE_IP_DMA_V2")
            .Default(false);

        At32HaveIpTimersV1 = this.Config<bool>("AT32_HAVE_IP_TIMERS_V1")
            .Default(false);

        At32HaveIpTimersV2 = this.Config<bool>("AT32_HAVE_IP_TIMERS_V2")
            .Default(false);

        At32HaveIpTimersV3 = this.Config<bool>("AT32_HAVE_IP_TIMERS_V3")
            .Default(false);

        At32HaveIpAdcV1 = this.Config<bool>("AT32_HAVE_IP_ADC_V1")
            .Default(false);

        At32HaveIpAdcV1Basic = this.Config<bool>("AT32_HAVE_IP_ADC_V1_BASIC")
            .Default(false);
        if (Symbols.At32HaveIpAdcV1Basic.Value)
        {
            Symbols.At32HaveIpAdcV1.Value = true;
        }

        At32HaveIpAdcV2 = this.Config<bool>("AT32_HAVE_IP_ADC_V2")
            .Default(false);

        At32HaveIpAdcV2Basic = this.Config<bool>("AT32_HAVE_IP_ADC_V2_BASIC")
            .Default(false);
        if (Symbols.At32HaveIpAdcV2Basic.Value)
        {
            Symbols.At32HaveIpAdcV2.Value = true;
        }

        At32HaveIpDacV1 = this.Config<bool>("AT32_HAVE_IP_DAC_V1")
            .Default(false);

        At32HaveIpDacV2 = this.Config<bool>("AT32_HAVE_IP_DAC_V2")
            .Default(false);

        At32Adc1 = this.Config<bool>("AT32_ADC1")
            .Prompt("ADC1")
            .Default(false);
        if (Symbols.At32Adc1.Value)
        {
            Symbols.At32Adc.Value = true;
            if (Symbols.At32Dmamux.Value && (Symbols.At32Dma1.Value || Symbols.At32Dma2.Value))
            {
                Symbols.At32HaveAdc1Dma.Value = true;
            }
        }

        if (At32HaveAdc2.Value)
        {
            At32Adc2 = this.Config<bool>("AT32_ADC2")
                .Prompt("ADC2")
                .Default(false);
            if (Symbols.At32Adc2.Value)
            {
                Symbols.At32Adc.Value = true;
                if (Symbols.At32Dma2.Value)
                {
                    Symbols.At32HaveAdc2Dma.Value = true;
                }
                if (Symbols.At32Dmamux.Value)
                {
                    Symbols.At32HaveAdc2Dma.Value = true;
                }
            }
        }

        if (At32HaveAdc3.Value)
        {
            At32Adc3 = this.Config<bool>("AT32_ADC3")
                .Prompt("ADC3")
                .Default(false);
            if (Symbols.At32Adc3.Value)
            {
                Symbols.At32Adc.Value = true;
                if (Symbols.At32Dma2.Value)
                {
                    Symbols.At32HaveAdc3Dma.Value = true;
                }
                if (Symbols.At32Dmamux.Value)
                {
                    Symbols.At32HaveAdc3Dma.Value = true;
                }
            }
        }

        if (At32HaveAdc4.Value)
        {
            At32Adc4 = this.Config<bool>("AT32_ADC4")
                .Prompt("ADC4")
                .Default(false);
            if (Symbols.At32Adc4.Value)
            {
                Symbols.At32Adc.Value = true;
                if (Symbols.At32Dma2.Value)
                {
                    Symbols.At32HaveAdc4Dma.Value = true;
                }
                if (Symbols.At32Dmamux.Value)
                {
                    Symbols.At32HaveAdc4Dma.Value = true;
                }
            }
        }

        if (At32HaveAdc5.Value)
        {
            At32Adc5 = this.Config<bool>("AT32_ADC5")
                .Prompt("ADC5")
                .Default(false);
            if (Symbols.At32Adc5.Value)
            {
                Symbols.At32Adc.Value = true;
                if (Symbols.At32Dma2.Value)
                {
                    Symbols.At32HaveAdc5Dma.Value = true;
                }
                if (Symbols.At32Dmamux.Value)
                {
                    Symbols.At32HaveAdc5Dma.Value = true;
                }
            }
        }

        if (At32HaveCan1.Value)
        {
            At32Can1 = this.Config<bool>("AT32_CAN1")
                .Prompt("CAN1")
                .Default(false);
            if (Symbols.At32Can1.Value)
            {
                Symbols.At32Can.Value = true;
            }
        }

        if (At32HaveCan2.Value)
        {
            At32Can2 = this.Config<bool>("AT32_CAN2")
                .Prompt("CAN2")
                .Default(false);
            if (Symbols.At32Can2.Value)
            {
                Symbols.At32Can.Value = true;
            }
        }

        if (Symbols.At32At32f43xx.Value)
        {
            At32Ccmdataram = this.Config<bool>("AT32_CCMDATARAM")
                .Prompt("CMD/DATA RAM")
                .Default(false);
        }

        if (At32HaveAes.Value)
        {
            At32Aes = this.Config<bool>("AT32_AES")
                .Prompt("128-bit AES")
                .Default(false);
            if (Symbols.At32Aes.Value)
            {
                if (Symbols.CryptoAlgtest.Value)
                {
                    Symbols.CryptoAes192Disable.Value = true;
                }
                if (Symbols.CryptoAlgtest.Value)
                {
                    Symbols.CryptoAes256Disable.Value = true;
                }
            }
        }

        if (Symbols.At32Valueline.Raw)
        {
            At32Cec = this.Config<bool>("AT32_CEC")
                .Prompt("CEC")
                .Default(false);
        }

        At32Crc = this.Config<bool>("AT32_CRC")
            .Prompt("CRC")
            .Default(false);

        if (Symbols.At32HaveCrs.Raw)
        {
            At32Crs = this.Config<bool>("AT32_CRS")
                .Prompt("CRS (Clock Recovery System)")
                .Default(false);
        }

        At32Dma1 = this.Config<bool>("AT32_DMA1")
            .Prompt("DMA1")
            .Default(false);
        if (Symbols.At32Dma1.Value)
        {
            Symbols.At32Dma.Value = true;
            Symbols.ArchDma.Value = true;
        }

        if (!Symbols.At32Valueline.Raw | Symbols.At32Valueline.Raw & Symbols.At32Highdensity.Raw)
        {
            At32Dma2 = this.Config<bool>("AT32_DMA2")
                .Prompt("DMA2")
                .Default(false);
            if (Symbols.At32Dma2.Value)
            {
                Symbols.At32Dma.Value = true;
                Symbols.ArchDma.Value = true;
            }
        }

        if (At32HaveDmamux.Value)
        {
            At32Dmamux1 = this.Config<bool>("AT32_DMAMUX1")
                .Prompt("DMAMUX1")
                .Default(false);
            if (Symbols.At32Dmamux1.Value)
            {
                Symbols.At32Dmamux.Value = true;
            }
        }

        if (At32HaveDmamux.Value)
        {
            At32Dmamux2 = this.Config<bool>("AT32_DMAMUX2")
                .Prompt("DMAMUX2")
                .Default(false);
            if (Symbols.At32Dmamux2.Value)
            {
                Symbols.At32Dmamux.Value = true;
            }
        }

        if (At32HaveDac1.Value)
        {
            At32Dac1 = this.Config<bool>("AT32_DAC1")
                .Prompt("DAC1")
                .Default(false);
            if (Symbols.At32Dac1.Value)
            {
                Symbols.At32Dac.Value = true;
            }
        }

        if (At32Dac1.Value)
        {
            At32Dac1ch1 = this.Config<bool>("AT32_DAC1CH1")
                .Prompt("DAC1CH1")
                .Default(false);

            At32Dac1ch2 = this.Config<bool>("AT32_DAC1CH2")
                .Prompt("DAC1CH2")
                .Default(false);
        }

        if (At32HaveDac2.Value)
        {
            At32Dac2 = this.Config<bool>("AT32_DAC2")
                .Prompt("DAC2")
                .Default(false);
            if (Symbols.At32Dac2.Value)
            {
                Symbols.At32Dac.Value = true;
            }
        }

        if (At32Dac2.Value)
        {
            At32Dac2ch1 = this.Config<bool>("AT32_DAC2CH1")
                .Prompt("DAC2CH1")
                .Default(false);
        }

        if (At32HaveDac3.Value)
        {
            At32Dac3 = this.Config<bool>("AT32_DAC3")
                .Prompt("DAC3")
                .Default(false);
            if (Symbols.At32Dac3.Value)
            {
                Symbols.At32Dac.Value = true;
            }
        }

        if (At32Dac3.Value)
        {
            At32Dac3ch1 = this.Config<bool>("AT32_DAC3CH1")
                .Prompt("DAC3CH1 Internal")
                .Default(false);

            At32Dac3ch2 = this.Config<bool>("AT32_DAC3CH2")
                .Prompt("DAC3CH2 Internal")
                .Default(false);
        }

        if (At32HaveDac4.Value)
        {
            At32Dac4 = this.Config<bool>("AT32_DAC4")
                .Prompt("DAC4")
                .Default(false);
            if (Symbols.At32Dac4.Value)
            {
                Symbols.At32Dac.Value = true;
            }
        }

        if (At32Dac4.Value)
        {
            At32Dac4ch1 = this.Config<bool>("AT32_DAC4CH1")
                .Prompt("DAC4CH1 Internal")
                .Default(false);

            At32Dac4ch2 = this.Config<bool>("AT32_DAC4CH2")
                .Prompt("DAC4CH2 Internal")
                .Default(false);
        }

        if (Symbols.At32At32f43xx.Value)
        {
            At32Dcmi = this.Config<bool>("AT32_DCMI")
                .Prompt("DCMI")
                .Default(false);
        }

        if (At32HaveEthmac.Value)
        {
            At32Ethmac = this.Config<bool>("AT32_ETHMAC")
                .Prompt("Ethernet MAC")
                .Default(false);
            if (Symbols.At32Ethmac.Value)
            {
                Symbols.Netdevices.Value = true;
                Symbols.ArchHavePhy.Value = true;
            }
        }

        if (At32HaveFsmc.Value)
        {
            At32Fsmc = this.Config<bool>("AT32_FSMC")
                .Prompt("FSMC")
                .Default(false);
        }

        if (At32HaveFmc.Value)
        {
            At32Fmc = this.Config<bool>("AT32_FMC")
                .Prompt("FMC")
                .Default(false);
        }

        if (At32HaveFmac.Value)
        {
            At32Fmac = this.Config<bool>("AT32_FMAC")
                .Prompt("FMAC (Filter Math Accelerator)")
                .Default(false);
        }

        At32I2c1 = this.Config<bool>("AT32_I2C1")
            .Prompt("I2C1")
            .Default(false);
        if (Symbols.At32I2c1.Value)
        {
            Symbols.At32I2c.Value = true;
        }

        if (At32HaveI2c2.Value)
        {
            At32I2c2 = this.Config<bool>("AT32_I2C2")
                .Prompt("I2C2")
                .Default(false);
            if (Symbols.At32I2c2.Value)
            {
                Symbols.At32I2c.Value = true;
            }
        }

        if (At32HaveI2c3.Value)
        {
            At32I2c3 = this.Config<bool>("AT32_I2C3")
                .Prompt("I2C3")
                .Default(false);
            if (Symbols.At32I2c3.Value)
            {
                Symbols.At32I2c.Value = true;
            }
        }

        At32Rtc = this.Config<bool>("AT32_RTC")
            .Prompt("RTC")
            .Default(false);
        if (Symbols.At32Rtc.Value)
        {
            Symbols.Rtc.Value = true;
        }

        if (At32HaveOtgfs.Value)
        {
            At32Otgfs = this.Config<bool>("AT32_OTGFS")
                .Prompt("OTG FS")
                .Default(false);
            if (Symbols.At32Otgfs.Value)
            {
                if (Symbols.At32Usbhost.Value)
                {
                    Symbols.UsbhostHaveAsynch.Value = true;
                }
            }
        }

        if (Symbols.At32At32f43xx.Value)
        {
            At32Otgfs2 = this.Config<bool>("AT32_OTGFS2")
                .Prompt("OTG FS2")
                .Default(false);
            if (Symbols.At32Otgfs2.Value)
            {
                if (Symbols.At32Usbhost.Value)
                {
                    Symbols.UsbhostHaveAsynch.Value = true;
                }
            }
        }

        At32Pwr = this.Config<bool>("AT32_PWR")
            .Prompt("PWR")
            .Default(false);

        if (At32HaveQspi.Value)
        {
            At32Qspi = this.Config<bool>("AT32_QSPI")
                .Prompt("QSPI (QUADSPI)")
                .Default(false);
        }

        if (!Symbols.At32Connectivityline.Raw & !Symbols.At32Valueline.Raw)
        {
            At32Sdio = this.Config<bool>("AT32_SDIO")
                .Prompt("SDIO")
                .Default(false);
            if (Symbols.At32Sdio.Value)
            {
                Symbols.ArchHaveSdio.Value = true;
                Symbols.ArchHaveSdiowaitWrcomplete.Value = true;
                Symbols.ArchHaveSdioPreflight.Value = true;
            }
        }

        if (!Symbols.At32Connectivityline.Raw & !Symbols.At32Valueline.Raw)
        {
            At32Sdio2 = this.Config<bool>("AT32_SDIO2")
                .Prompt("SDIO2")
                .Default(false);
            if (Symbols.At32Sdio2.Value)
            {
                Symbols.ArchHaveSdio.Value = true;
                Symbols.ArchHaveSdiowaitWrcomplete.Value = true;
                Symbols.ArchHaveSdioPreflight.Value = true;
            }
        }

        At32Spi1 = this.Config<bool>("AT32_SPI1")
            .Prompt("SPI1")
            .Default(false);
        if (Symbols.At32Spi1.Value)
        {
            Symbols.Spi.Value = true;
            Symbols.At32Spi.Value = true;
        }

        if (At32HaveSpi2.Value)
        {
            At32Spi2 = this.Config<bool>("AT32_SPI2")
                .Prompt("SPI2")
                .Default(false);
            if (Symbols.At32Spi2.Value)
            {
                Symbols.Spi.Value = true;
                Symbols.At32Spi.Value = true;
            }
        }

        if (At32HaveSpi3.Value)
        {
            At32Spi3 = this.Config<bool>("AT32_SPI3")
                .Prompt("SPI3")
                .Default(false);
            if (Symbols.At32Spi3.Value)
            {
                Symbols.Spi.Value = true;
                Symbols.At32Spi.Value = true;
            }
        }

        if (At32HaveI2s3.Value)
        {
            At32I2s3 = this.Config<bool>("AT32_I2S3")
                .Prompt("I2S3")
                .Default(false);
            if (Symbols.At32I2s3.Value)
            {
                Symbols.I2s.Value = true;
                Symbols.At32I2s.Value = true;
            }
        }

        if (At32HaveSpi4.Value)
        {
            At32Spi4 = this.Config<bool>("AT32_SPI4")
                .Prompt("SPI4")
                .Default(false);
            if (Symbols.At32Spi4.Value)
            {
                Symbols.Spi.Value = true;
                Symbols.At32Spi.Value = true;
            }
        }

        if (Symbols.At32At32f43xx.Raw | Symbols.At32Connectivityline.Raw)
        {
            At32Syscfg = this.Config<bool>("AT32_SYSCFG")
                .Prompt("SYSCFG")
                .Default(true);
        }

        if (At32HaveTim1.Value)
        {
            At32Tim1 = this.Config<bool>("AT32_TIM1")
                .Prompt("TIM1")
                .Default(false);
            if (Symbols.At32Tim1.Value)
            {
                Symbols.At32Tim.Value = true;
            }
        }

        At32Tim2 = this.Config<bool>("AT32_TIM2")
            .Prompt("TIM2")
            .Default(false);
        if (Symbols.At32Tim2.Value)
        {
            Symbols.At32Tim.Value = true;
        }

        if (At32HaveTim3.Value)
        {
            At32Tim3 = this.Config<bool>("AT32_TIM3")
                .Prompt("TIM3")
                .Default(false);
            if (Symbols.At32Tim3.Value)
            {
                Symbols.At32Tim.Value = true;
            }
        }

        if (At32HaveTim4.Value)
        {
            At32Tim4 = this.Config<bool>("AT32_TIM4")
                .Prompt("TIM4")
                .Default(false);
            if (Symbols.At32Tim4.Value)
            {
                Symbols.At32Tim.Value = true;
            }
        }

        if (At32HaveTim5.Value)
        {
            At32Tim5 = this.Config<bool>("AT32_TIM5")
                .Prompt("TIM5")
                .Default(false);
            if (Symbols.At32Tim5.Value)
            {
                Symbols.At32Tim.Value = true;
            }
        }

        if (At32HaveTim6.Value)
        {
            At32Tim6 = this.Config<bool>("AT32_TIM6")
                .Prompt("TIM6")
                .Default(false);
            if (Symbols.At32Tim6.Value)
            {
                Symbols.At32Tim.Value = true;
            }
        }

        if (At32HaveTim7.Value)
        {
            At32Tim7 = this.Config<bool>("AT32_TIM7")
                .Prompt("TIM7")
                .Default(false);
            if (Symbols.At32Tim7.Value)
            {
                Symbols.At32Tim.Value = true;
            }
        }

        if (At32HaveTim8.Value)
        {
            At32Tim8 = this.Config<bool>("AT32_TIM8")
                .Prompt("TIM8")
                .Default(false);
            if (Symbols.At32Tim8.Value)
            {
                Symbols.At32Tim.Value = true;
            }
        }

        if (At32HaveTim9.Value)
        {
            At32Tim9 = this.Config<bool>("AT32_TIM9")
                .Prompt("TIM9")
                .Default(false);
            if (Symbols.At32Tim9.Value)
            {
                Symbols.At32Tim.Value = true;
            }
        }

        if (At32HaveTim10.Value)
        {
            At32Tim10 = this.Config<bool>("AT32_TIM10")
                .Prompt("TIM10")
                .Default(false);
            if (Symbols.At32Tim10.Value)
            {
                Symbols.At32Tim.Value = true;
            }
        }

        if (At32HaveTim11.Value)
        {
            At32Tim11 = this.Config<bool>("AT32_TIM11")
                .Prompt("TIM11")
                .Default(false);
            if (Symbols.At32Tim11.Value)
            {
                Symbols.At32Tim.Value = true;
            }
        }

        if (At32HaveTim12.Value)
        {
            At32Tim12 = this.Config<bool>("AT32_TIM12")
                .Prompt("TIM12")
                .Default(false);
            if (Symbols.At32Tim12.Value)
            {
                Symbols.At32Tim.Value = true;
            }
        }

        if (At32HaveTim13.Value)
        {
            At32Tim13 = this.Config<bool>("AT32_TIM13")
                .Prompt("TIM13")
                .Default(false);
            if (Symbols.At32Tim13.Value)
            {
                Symbols.At32Tim.Value = true;
            }
        }

        if (At32HaveTim14.Value)
        {
            At32Tim14 = this.Config<bool>("AT32_TIM14")
                .Prompt("TIM14")
                .Default(false);
            if (Symbols.At32Tim14.Value)
            {
                Symbols.At32Tim.Value = true;
            }
        }

        if (At32HaveTim15.Value)
        {
            At32Tim15 = this.Config<bool>("AT32_TIM15")
                .Prompt("TIM15")
                .Default(false);
            if (Symbols.At32Tim15.Value)
            {
                Symbols.At32Tim.Value = true;
            }
        }

        if (At32HaveTim16.Value)
        {
            At32Tim16 = this.Config<bool>("AT32_TIM16")
                .Prompt("TIM16")
                .Default(false);
            if (Symbols.At32Tim16.Value)
            {
                Symbols.At32Tim.Value = true;
            }
        }

        if (At32HaveTim17.Value)
        {
            At32Tim17 = this.Config<bool>("AT32_TIM17")
                .Prompt("TIM17")
                .Default(false);
            if (Symbols.At32Tim17.Value)
            {
                Symbols.At32Tim.Value = true;
            }
        }

        if (At32HaveTim20.Value)
        {
            At32Tim20 = this.Config<bool>("AT32_TIM20")
                .Prompt("TIM20")
                .Default(false);
            if (Symbols.At32Tim20.Value)
            {
                Symbols.At32Tim.Value = true;
            }
        }

        At32Usart1 = this.Config<bool>("AT32_USART1")
            .Prompt("USART1")
            .Default(false);
        if (Symbols.At32Usart1.Value)
        {
            Symbols.At32Usart.Value = true;
        }

        At32Usart2 = this.Config<bool>("AT32_USART2")
            .Prompt("USART2")
            .Default(false);
        if (Symbols.At32Usart2.Value)
        {
            Symbols.At32Usart.Value = true;
        }

        if (At32HaveUsart3.Value)
        {
            At32Usart3 = this.Config<bool>("AT32_USART3")
                .Prompt("USART3")
                .Default(false);
            if (Symbols.At32Usart3.Value)
            {
                Symbols.At32Usart.Value = true;
            }
        }

        if (At32HaveUart4.Value)
        {
            At32Uart4 = this.Config<bool>("AT32_UART4")
                .Prompt("UART4")
                .Default(false);
            if (Symbols.At32Uart4.Value)
            {
                Symbols.At32Usart.Value = true;
            }
        }

        if (At32HaveUart5.Value)
        {
            At32Uart5 = this.Config<bool>("AT32_UART5")
                .Prompt("UART5")
                .Default(false);
            if (Symbols.At32Uart5.Value)
            {
                Symbols.At32Usart.Value = true;
            }
        }

        if (At32HaveUsart6.Value)
        {
            At32Usart6 = this.Config<bool>("AT32_USART6")
                .Prompt("USART6")
                .Default(false);
            if (Symbols.At32Usart6.Value)
            {
                Symbols.At32Usart.Value = true;
            }
        }

        if (At32HaveUart7.Value)
        {
            At32Uart7 = this.Config<bool>("AT32_UART7")
                .Prompt("UART7")
                .Default(false);
            if (Symbols.At32Uart7.Value)
            {
                Symbols.At32Usart.Value = true;
            }
        }

        if (At32HaveUart8.Value)
        {
            At32Uart8 = this.Config<bool>("AT32_UART8")
                .Prompt("UART8")
                .Default(false);
            if (Symbols.At32Uart8.Value)
            {
                Symbols.At32Usart.Value = true;
            }
        }

        if (At32HaveUsbdev.Value)
        {
            At32Usb = this.Config<bool>("AT32_USB")
                .Prompt("USB Device")
                .Default(false);
            if (Symbols.At32Usb.Value)
            {
                Symbols.Usbdev.Value = true;
            }
        }

        if (At32HaveUsbfs.Value)
        {
            At32Usbfs = this.Config<bool>("AT32_USBFS")
                .Prompt("USB Full Speed Device")
                .Default(false);
            if (Symbols.At32Usbfs.Value)
            {
                Symbols.Usbdev.Value = true;
            }
        }

        if (Symbols.At32HaveUcpd.Raw)
        {
            At32Ucpd = this.Config<bool>("AT32_UCPD")
                .Prompt("UCPD (USB Type C Power Delivery)")
                .Default(false);
            if (Symbols.At32Ucpd.Value)
            {
                Symbols.Usbdev.Value = true;
            }
        }

        At32Iwdg = this.Config<bool>("AT32_IWDG")
            .Prompt("IWDG")
            .Default(false);
        if (Symbols.At32Iwdg.Value)
        {
            Symbols.Watchdog.Value = true;
        }

        At32Wwdg = this.Config<bool>("AT32_WWDG")
            .Prompt("WWDG")
            .Default(false);
        if (Symbols.At32Wwdg.Value)
        {
            Symbols.Watchdog.Value = true;
        }
    }
}

internal sealed class At32TimerConfigurationMenu : Menu
{
    public enum SelectTim1AdcChannel { Adc1, Adc2, Adc3 }
    public enum SelectTim2AdcChannel { Adc1, Adc2, Adc3 }
    public enum SelectTim3AdcChannel { Adc1, Adc2, Adc3 }
    public enum SelectTim4AdcChannel { Adc1, Adc2, Adc3 }
    public enum SelectTim5AdcChannel { Adc1, Adc2, Adc3 }
    public enum SelectTim8AdcChannel { Adc1, Adc2, Adc3 }
    public enum SelectTim1DacChannel { Dac1, Dac2 }
    public enum SelectTim2DacChannel { Dac1, Dac2 }
    public enum SelectTim3DacChannel { Dac1, Dac2 }
    public enum SelectTim4DacChannel { Dac1, Dac2 }
    public enum SelectTim5DacChannel { Dac1, Dac2 }
    public enum SelectTim6DacChannel { Dac1, Dac2 }
    public enum SelectTim7DacChannel { Dac1, Dac2 }
    public enum SelectTim8DacChannel { Dac1, Dac2 }
    public enum SelectTim9DacChannel { Dac1, Dac2 }
    public enum SelectTim10DacChannel { Dac1, Dac2 }
    public enum SelectTim11DacChannel { Dac1, Dac2 }
    public enum SelectTim12DacChannel { Dac1, Dac2 }
    public enum SelectTim13DacChannel { Dac1, Dac2 }
    public enum SelectTim14DacChannel { Dac1, Dac2 }
    public Config<int> At32TicklessTimer { get; private set; } = null!;
    public Config<int> At32TicklessChannel { get; private set; } = null!;
    public Config<bool> At32Oneshot { get; private set; } = null!;
    public Config<bool> At32Freerun { get; private set; } = null!;
    public Config<int> At32OneshotMaxtimers { get; private set; } = null!;
    public Config<bool> At32PwmLlOps { get; private set; } = null!;
    public Config<bool> At32Tim1Pwm { get; private set; } = null!;
    public Config<int> At32Tim1Mode { get; private set; } = null!;
    public Config<int> At32Tim1Lock { get; private set; } = null!;
    public Config<int> At32Tim1Tdts { get; private set; } = null!;
    public Config<int> At32Tim1Deadtime { get; private set; } = null!;
    public Config<bool> At32Tim1Channel1 { get; private set; } = null!;
    public Config<int> At32Tim1Ch1mode { get; private set; } = null!;
    public Config<bool> At32Tim1Ch1out { get; private set; } = null!;
    public Config<bool> At32Tim1Ch1nout { get; private set; } = null!;
    public Config<bool> At32Tim1Channel2 { get; private set; } = null!;
    public Config<int> At32Tim1Ch2mode { get; private set; } = null!;
    public Config<bool> At32Tim1Ch2out { get; private set; } = null!;
    public Config<bool> At32Tim1Ch2nout { get; private set; } = null!;
    public Config<bool> At32Tim1Channel3 { get; private set; } = null!;
    public Config<int> At32Tim1Ch3mode { get; private set; } = null!;
    public Config<bool> At32Tim1Ch3out { get; private set; } = null!;
    public Config<bool> At32Tim1Ch3nout { get; private set; } = null!;
    public Config<bool> At32Tim1Channel4 { get; private set; } = null!;
    public Config<int> At32Tim1Ch4mode { get; private set; } = null!;
    public Config<bool> At32Tim1Ch4out { get; private set; } = null!;
    public Config<bool> At32Tim1Channel5 { get; private set; } = null!;
    public Config<int> At32Tim1Ch5mode { get; private set; } = null!;
    public Config<bool> At32Tim1Ch5out { get; private set; } = null!;
    public Config<bool> At32Tim1Channel6 { get; private set; } = null!;
    public Config<int> At32Tim1Ch6mode { get; private set; } = null!;
    public Config<bool> At32Tim1Ch6out { get; private set; } = null!;
    public Config<int> At32Tim1Channel { get; private set; } = null!;
    public Config<bool> At32Tim1Ch1out2 { get; private set; } = null!;
    public Config<bool> At32Tim1Ch1nout2 { get; private set; } = null!;
    public Config<bool> At32Tim1Ch2out2 { get; private set; } = null!;
    public Config<bool> At32Tim1Ch2nout2 { get; private set; } = null!;
    public Config<bool> At32Tim1Ch3out2 { get; private set; } = null!;
    public Config<bool> At32Tim1Ch3nout2 { get; private set; } = null!;
    public Config<bool> At32Tim1Ch4out2 { get; private set; } = null!;
    public Config<int> At32Tim1Chmode { get; private set; } = null!;
    public Config<bool> At32Tim2Pwm { get; private set; } = null!;
    public Config<int> At32Tim2Mode { get; private set; } = null!;
    public Config<bool> At32Tim2Channel1 { get; private set; } = null!;
    public Config<int> At32Tim2Ch1mode { get; private set; } = null!;
    public Config<bool> At32Tim2Ch1out { get; private set; } = null!;
    public Config<bool> At32Tim2Channel2 { get; private set; } = null!;
    public Config<int> At32Tim2Ch2mode { get; private set; } = null!;
    public Config<bool> At32Tim2Ch2out { get; private set; } = null!;
    public Config<bool> At32Tim2Channel3 { get; private set; } = null!;
    public Config<int> At32Tim2Ch3mode { get; private set; } = null!;
    public Config<bool> At32Tim2Ch3out { get; private set; } = null!;
    public Config<bool> At32Tim2Channel4 { get; private set; } = null!;
    public Config<int> At32Tim2Ch4mode { get; private set; } = null!;
    public Config<bool> At32Tim2Ch4out { get; private set; } = null!;
    public Config<int> At32Tim2Channel { get; private set; } = null!;
    public Config<bool> At32Tim2Ch1out2 { get; private set; } = null!;
    public Config<bool> At32Tim2Ch2out2 { get; private set; } = null!;
    public Config<bool> At32Tim2Ch3out2 { get; private set; } = null!;
    public Config<bool> At32Tim2Ch4out2 { get; private set; } = null!;
    public Config<int> At32Tim2Chmode { get; private set; } = null!;
    public Config<bool> At32Tim3Pwm { get; private set; } = null!;
    public Config<int> At32Tim3Mode { get; private set; } = null!;
    public Config<bool> At32Tim3Channel1 { get; private set; } = null!;
    public Config<int> At32Tim3Ch1mode { get; private set; } = null!;
    public Config<bool> At32Tim3Ch1out { get; private set; } = null!;
    public Config<bool> At32Tim3Channel2 { get; private set; } = null!;
    public Config<int> At32Tim3Ch2mode { get; private set; } = null!;
    public Config<bool> At32Tim3Ch2out { get; private set; } = null!;
    public Config<bool> At32Tim3Channel3 { get; private set; } = null!;
    public Config<int> At32Tim3Ch3mode { get; private set; } = null!;
    public Config<bool> At32Tim3Ch3out { get; private set; } = null!;
    public Config<bool> At32Tim3Channel4 { get; private set; } = null!;
    public Config<int> At32Tim3Ch4mode { get; private set; } = null!;
    public Config<bool> At32Tim3Ch4out { get; private set; } = null!;
    public Config<int> At32Tim3Channel { get; private set; } = null!;
    public Config<bool> At32Tim3Ch1out2 { get; private set; } = null!;
    public Config<bool> At32Tim3Ch2out2 { get; private set; } = null!;
    public Config<bool> At32Tim3Ch3out2 { get; private set; } = null!;
    public Config<bool> At32Tim3Ch4out2 { get; private set; } = null!;
    public Config<int> At32Tim3Chmode { get; private set; } = null!;
    public Config<bool> At32Tim4Pwm { get; private set; } = null!;
    public Config<int> At32Tim4Mode { get; private set; } = null!;
    public Config<bool> At32Tim4Channel1 { get; private set; } = null!;
    public Config<int> At32Tim4Ch1mode { get; private set; } = null!;
    public Config<bool> At32Tim4Ch1out { get; private set; } = null!;
    public Config<bool> At32Tim4Channel2 { get; private set; } = null!;
    public Config<int> At32Tim4Ch2mode { get; private set; } = null!;
    public Config<bool> At32Tim4Ch2out { get; private set; } = null!;
    public Config<bool> At32Tim4Channel3 { get; private set; } = null!;
    public Config<int> At32Tim4Ch3mode { get; private set; } = null!;
    public Config<bool> At32Tim4Ch3out { get; private set; } = null!;
    public Config<bool> At32Tim4Channel4 { get; private set; } = null!;
    public Config<int> At32Tim4Ch4mode { get; private set; } = null!;
    public Config<bool> At32Tim4Ch4out { get; private set; } = null!;
    public Config<int> At32Tim4Channel { get; private set; } = null!;
    public Config<bool> At32Tim4Ch1out2 { get; private set; } = null!;
    public Config<bool> At32Tim4Ch2out2 { get; private set; } = null!;
    public Config<bool> At32Tim4Ch3out2 { get; private set; } = null!;
    public Config<bool> At32Tim4Ch4out2 { get; private set; } = null!;
    public Config<int> At32Tim4Chmode { get; private set; } = null!;
    public Config<bool> At32Tim5Pwm { get; private set; } = null!;
    public Config<int> At32Tim5Mode { get; private set; } = null!;
    public Config<bool> At32Tim5Channel1 { get; private set; } = null!;
    public Config<int> At32Tim5Ch1mode { get; private set; } = null!;
    public Config<bool> At32Tim5Ch1out { get; private set; } = null!;
    public Config<bool> At32Tim5Channel2 { get; private set; } = null!;
    public Config<int> At32Tim5Ch2mode { get; private set; } = null!;
    public Config<bool> At32Tim5Ch2out { get; private set; } = null!;
    public Config<bool> At32Tim5Channel3 { get; private set; } = null!;
    public Config<int> At32Tim5Ch3mode { get; private set; } = null!;
    public Config<bool> At32Tim5Ch3out { get; private set; } = null!;
    public Config<bool> At32Tim5Channel4 { get; private set; } = null!;
    public Config<int> At32Tim5Ch4mode { get; private set; } = null!;
    public Config<bool> At32Tim5Ch4out { get; private set; } = null!;
    public Config<int> At32Tim5Channel { get; private set; } = null!;
    public Config<bool> At32Tim5Ch1out2 { get; private set; } = null!;
    public Config<bool> At32Tim5Ch2out2 { get; private set; } = null!;
    public Config<bool> At32Tim5Ch3out2 { get; private set; } = null!;
    public Config<bool> At32Tim5Ch4out2 { get; private set; } = null!;
    public Config<int> At32Tim5Chmode { get; private set; } = null!;
    public Config<bool> At32Tim8Pwm { get; private set; } = null!;
    public Config<int> At32Tim8Mode { get; private set; } = null!;
    public Config<int> At32Tim8Lock { get; private set; } = null!;
    public Config<int> At32Tim8Deadtime { get; private set; } = null!;
    public Config<int> At32Tim8Tdts { get; private set; } = null!;
    public Config<bool> At32Tim8Channel1 { get; private set; } = null!;
    public Config<int> At32Tim8Ch1mode { get; private set; } = null!;
    public Config<bool> At32Tim8Ch1out { get; private set; } = null!;
    public Config<bool> At32Tim8Ch1nout { get; private set; } = null!;
    public Config<bool> At32Tim8Channel2 { get; private set; } = null!;
    public Config<int> At32Tim8Ch2mode { get; private set; } = null!;
    public Config<bool> At32Tim8Ch2out { get; private set; } = null!;
    public Config<bool> At32Tim8Ch2nout { get; private set; } = null!;
    public Config<bool> At32Tim8Channel3 { get; private set; } = null!;
    public Config<int> At32Tim8Ch3mode { get; private set; } = null!;
    public Config<bool> At32Tim8Ch3out { get; private set; } = null!;
    public Config<bool> At32Tim8Ch3nout { get; private set; } = null!;
    public Config<bool> At32Tim8Channel4 { get; private set; } = null!;
    public Config<int> At32Tim8Ch4mode { get; private set; } = null!;
    public Config<bool> At32Tim8Ch4out { get; private set; } = null!;
    public Config<bool> At32Tim8Channel5 { get; private set; } = null!;
    public Config<int> At32Tim8Ch5mode { get; private set; } = null!;
    public Config<bool> At32Tim8Ch5out { get; private set; } = null!;
    public Config<bool> At32Tim8Channel6 { get; private set; } = null!;
    public Config<int> At32Tim8Ch6mode { get; private set; } = null!;
    public Config<bool> At32Tim8Ch6out { get; private set; } = null!;
    public Config<int> At32Tim8Channel { get; private set; } = null!;
    public Config<bool> At32Tim8Ch1out2 { get; private set; } = null!;
    public Config<bool> At32Tim8Ch1nout2 { get; private set; } = null!;
    public Config<bool> At32Tim8Ch2out2 { get; private set; } = null!;
    public Config<bool> At32Tim8Ch2nout2 { get; private set; } = null!;
    public Config<bool> At32Tim8Ch3out2 { get; private set; } = null!;
    public Config<bool> At32Tim8Ch3nout2 { get; private set; } = null!;
    public Config<bool> At32Tim8Ch4out2 { get; private set; } = null!;
    public Config<int> At32Tim8Chmode { get; private set; } = null!;
    public Config<bool> At32Tim9Pwm { get; private set; } = null!;
    public Config<bool> At32Tim9Channel1 { get; private set; } = null!;
    public Config<int> At32Tim9Ch1mode { get; private set; } = null!;
    public Config<bool> At32Tim9Ch1out { get; private set; } = null!;
    public Config<bool> At32Tim9Channel2 { get; private set; } = null!;
    public Config<int> At32Tim9Ch2mode { get; private set; } = null!;
    public Config<bool> At32Tim9Ch2out { get; private set; } = null!;
    public Config<int> At32Tim9Channel { get; private set; } = null!;
    public Config<bool> At32Tim9Ch1out2 { get; private set; } = null!;
    public Config<bool> At32Tim9Ch2out2 { get; private set; } = null!;
    public Config<int> At32Tim9Chmode { get; private set; } = null!;
    public Config<bool> At32Tim10Pwm { get; private set; } = null!;
    public Config<bool> At32Tim10Channel1 { get; private set; } = null!;
    public Config<int> At32Tim10Ch1mode { get; private set; } = null!;
    public Config<bool> At32Tim10Ch1out { get; private set; } = null!;
    public Config<int> At32Tim10Channel { get; private set; } = null!;
    public Config<bool> At32Tim10Ch1out2 { get; private set; } = null!;
    public Config<int> At32Tim10Chmode { get; private set; } = null!;
    public Config<bool> At32Tim11Pwm { get; private set; } = null!;
    public Config<bool> At32Tim11Channel1 { get; private set; } = null!;
    public Config<int> At32Tim11Ch1mode { get; private set; } = null!;
    public Config<bool> At32Tim11Ch1out { get; private set; } = null!;
    public Config<int> At32Tim11Channel { get; private set; } = null!;
    public Config<bool> At32Tim11Ch1out2 { get; private set; } = null!;
    public Config<int> At32Tim11Chmode { get; private set; } = null!;
    public Config<bool> At32Tim12Pwm { get; private set; } = null!;
    public Config<bool> At32Tim12Channel1 { get; private set; } = null!;
    public Config<int> At32Tim12Ch1mode { get; private set; } = null!;
    public Config<bool> At32Tim12Ch1out { get; private set; } = null!;
    public Config<bool> At32Tim12Channel2 { get; private set; } = null!;
    public Config<int> At32Tim12Ch2mode { get; private set; } = null!;
    public Config<bool> At32Tim12Ch2out { get; private set; } = null!;
    public Config<int> At32Tim12Channel { get; private set; } = null!;
    public Config<bool> At32Tim12Ch1out2 { get; private set; } = null!;
    public Config<bool> At32Tim12Ch2out2 { get; private set; } = null!;
    public Config<int> At32Tim12Chmode { get; private set; } = null!;
    public Config<bool> At32Tim13Pwm { get; private set; } = null!;
    public Config<bool> At32Tim13Channel1 { get; private set; } = null!;
    public Config<int> At32Tim13Ch1mode { get; private set; } = null!;
    public Config<bool> At32Tim13Ch1out { get; private set; } = null!;
    public Config<int> At32Tim13Channel { get; private set; } = null!;
    public Config<bool> At32Tim13Ch1out2 { get; private set; } = null!;
    public Config<int> At32Tim13Chmode { get; private set; } = null!;
    public Config<bool> At32Tim14Pwm { get; private set; } = null!;
    public Config<bool> At32Tim14Channel1 { get; private set; } = null!;
    public Config<int> At32Tim14Ch1mode { get; private set; } = null!;
    public Config<bool> At32Tim14Ch1out { get; private set; } = null!;
    public Config<int> At32Tim14Channel { get; private set; } = null!;
    public Config<bool> At32Tim14Ch1out2 { get; private set; } = null!;
    public Config<int> At32Tim14Chmode { get; private set; } = null!;
    public Config<bool> At32Tim15Pwm { get; private set; } = null!;
    public Config<int> At32Tim15Lock { get; private set; } = null!;
    public Config<int> At32Tim15Tdts { get; private set; } = null!;
    public Config<int> At32Tim15Deadtime { get; private set; } = null!;
    public Config<bool> At32Tim15Channel1 { get; private set; } = null!;
    public Config<int> At32Tim15Ch1mode { get; private set; } = null!;
    public Config<bool> At32Tim15Ch1out { get; private set; } = null!;
    public Config<bool> At32Tim15Ch1nout { get; private set; } = null!;
    public Config<bool> At32Tim15Channel2 { get; private set; } = null!;
    public Config<int> At32Tim15Ch2mode { get; private set; } = null!;
    public Config<bool> At32Tim15Ch2out { get; private set; } = null!;
    public Config<int> At32Tim15Channel { get; private set; } = null!;
    public Config<bool> At32Tim15Ch1out2 { get; private set; } = null!;
    public Config<bool> At32Tim15Ch1nout2 { get; private set; } = null!;
    public Config<bool> At32Tim15Ch2out2 { get; private set; } = null!;
    public Config<bool> At32Tim15Ch2nout { get; private set; } = null!;
    public Config<int> At32Tim15Chmode { get; private set; } = null!;
    public Config<bool> At32Tim16Pwm { get; private set; } = null!;
    public Config<int> At32Tim16Lock { get; private set; } = null!;
    public Config<int> At32Tim16Tdts { get; private set; } = null!;
    public Config<int> At32Tim16Deadtime { get; private set; } = null!;
    public Config<bool> At32Tim16Channel1 { get; private set; } = null!;
    public Config<int> At32Tim16Ch1mode { get; private set; } = null!;
    public Config<bool> At32Tim16Ch1out { get; private set; } = null!;
    public Config<int> At32Tim16Channel { get; private set; } = null!;
    public Config<bool> At32Tim16Ch1out2 { get; private set; } = null!;
    public Config<int> At32Tim16Chmode { get; private set; } = null!;
    public Config<bool> At32Tim17Pwm { get; private set; } = null!;
    public Config<int> At32Tim17Lock { get; private set; } = null!;
    public Config<int> At32Tim17Tdts { get; private set; } = null!;
    public Config<int> At32Tim17Deadtime { get; private set; } = null!;
    public Config<bool> At32Tim17Channel1 { get; private set; } = null!;
    public Config<int> At32Tim17Ch1mode { get; private set; } = null!;
    public Config<bool> At32Tim17Ch1out { get; private set; } = null!;
    public Config<int> At32Tim17Channel { get; private set; } = null!;
    public Config<bool> At32Tim17Ch1out2 { get; private set; } = null!;
    public Config<int> At32Tim17Chmode { get; private set; } = null!;
    public Config<bool> At32Tim20Pwm { get; private set; } = null!;
    public Config<int> At32Tim20Mode { get; private set; } = null!;
    public Config<int> At32Tim20Lock { get; private set; } = null!;
    public Config<int> At32Tim20Tdts { get; private set; } = null!;
    public Config<int> At32Tim20Deadtime { get; private set; } = null!;
    public Config<bool> At32Tim20Channel1 { get; private set; } = null!;
    public Config<int> At32Tim20Ch1mode { get; private set; } = null!;
    public Config<bool> At32Tim20Ch1out { get; private set; } = null!;
    public Config<bool> At32Tim20Ch1nout { get; private set; } = null!;
    public Config<bool> At32Tim20Channel2 { get; private set; } = null!;
    public Config<int> At32Tim20Ch2mode { get; private set; } = null!;
    public Config<bool> At32Tim20Ch2out { get; private set; } = null!;
    public Config<bool> At32Tim20Ch2nout { get; private set; } = null!;
    public Config<bool> At32Tim20Channel3 { get; private set; } = null!;
    public Config<int> At32Tim20Ch3mode { get; private set; } = null!;
    public Config<bool> At32Tim20Ch3out { get; private set; } = null!;
    public Config<bool> At32Tim20Ch3nout { get; private set; } = null!;
    public Config<bool> At32Tim20Channel4 { get; private set; } = null!;
    public Config<int> At32Tim20Ch4mode { get; private set; } = null!;
    public Config<bool> At32Tim20Ch4out { get; private set; } = null!;
    public Config<bool> At32Tim20Channel5 { get; private set; } = null!;
    public Config<int> At32Tim20Ch5mode { get; private set; } = null!;
    public Config<bool> At32Tim20Ch5out { get; private set; } = null!;
    public Config<bool> At32Tim20Channel6 { get; private set; } = null!;
    public Config<int> At32Tim20Ch6mode { get; private set; } = null!;
    public Config<bool> At32Tim20Ch6out { get; private set; } = null!;
    public Config<int> At32Tim20Channel { get; private set; } = null!;
    public Config<bool> At32Tim20Ch1out2 { get; private set; } = null!;
    public Config<bool> At32Tim20Ch1nout2 { get; private set; } = null!;
    public Config<bool> At32Tim20Ch2out2 { get; private set; } = null!;
    public Config<bool> At32Tim20Ch2nout2 { get; private set; } = null!;
    public Config<bool> At32Tim20Ch3out2 { get; private set; } = null!;
    public Config<bool> At32Tim20Ch3nout2 { get; private set; } = null!;
    public Config<bool> At32Tim20Ch4out2 { get; private set; } = null!;
    public Config<int> At32Tim20Chmode { get; private set; } = null!;
    public Config<bool> At32PwmMultichan { get; private set; } = null!;
    public Config<bool> At32PwmTrgo { get; private set; } = null!;
    public Config<bool> At32Pulsecount { get; private set; } = null!;
    public Config<bool> At32Tim1Pulsecount { get; private set; } = null!;
    public Config<int> At32Tim1PulsecountTdts { get; private set; } = null!;
    public Config<int> At32Tim1PulsecountChannel { get; private set; } = null!;
    public Config<int> At32Tim1PulsecountPol { get; private set; } = null!;
    public Config<int> At32Tim1PulsecountIdle { get; private set; } = null!;
    public Config<bool> At32Tim8Pulsecount { get; private set; } = null!;
    public Config<int> At32Tim8PulsecountTdts { get; private set; } = null!;
    public Config<int> At32Tim8PulsecountChannel { get; private set; } = null!;
    public Config<int> At32Tim8PulsecountPol { get; private set; } = null!;
    public Config<int> At32Tim8PulsecountIdle { get; private set; } = null!;
    public Config<bool> At32Tim20Pulsecount { get; private set; } = null!;
    public Config<int> At32Tim20PulsecountTdts { get; private set; } = null!;
    public Config<int> At32Tim20PulsecountChannel { get; private set; } = null!;
    public Config<int> At32Tim20PulsecountPol { get; private set; } = null!;
    public Config<int> At32Tim20PulsecountIdle { get; private set; } = null!;
    public Config<bool> At32Tim1Adc { get; private set; } = null!;
    public Choice<SelectTim1AdcChannel> SelectedSelectTim1AdcChannel { get; private set; } = null!;
    public Config<bool> At32Tim2Adc { get; private set; } = null!;
    public Choice<SelectTim2AdcChannel> SelectedSelectTim2AdcChannel { get; private set; } = null!;
    public Config<bool> At32Tim3Adc { get; private set; } = null!;
    public Choice<SelectTim3AdcChannel> SelectedSelectTim3AdcChannel { get; private set; } = null!;
    public Config<bool> At32Tim4Adc { get; private set; } = null!;
    public Choice<SelectTim4AdcChannel> SelectedSelectTim4AdcChannel { get; private set; } = null!;
    public Config<bool> At32Tim5Adc { get; private set; } = null!;
    public Choice<SelectTim5AdcChannel> SelectedSelectTim5AdcChannel { get; private set; } = null!;
    public Config<bool> At32Tim8Adc { get; private set; } = null!;
    public Choice<SelectTim8AdcChannel> SelectedSelectTim8AdcChannel { get; private set; } = null!;
    public Config<bool> At32HaveAdc1Timer { get; private set; } = null!;
    public Config<bool> At32HaveAdc2Timer { get; private set; } = null!;
    public Config<bool> At32HaveAdc3Timer { get; private set; } = null!;
    public Config<bool> At32HaveAdc4Timer { get; private set; } = null!;
    public Config<bool> At32HaveAdc5Timer { get; private set; } = null!;
    public Config<int> At32Adc1SampleFrequency { get; private set; } = null!;
    public Config<int> At32Adc1Timtrig { get; private set; } = null!;
    public Config<int> At32Adc2SampleFrequency { get; private set; } = null!;
    public Config<int> At32Adc2Timtrig { get; private set; } = null!;
    public Config<int> At32Adc3SampleFrequency { get; private set; } = null!;
    public Config<int> At32Adc3Timtrig { get; private set; } = null!;
    public Config<bool> At32Tim1Dac { get; private set; } = null!;
    public Choice<SelectTim1DacChannel> SelectedSelectTim1DacChannel { get; private set; } = null!;
    public Config<bool> At32Tim2Dac { get; private set; } = null!;
    public Choice<SelectTim2DacChannel> SelectedSelectTim2DacChannel { get; private set; } = null!;
    public Config<bool> At32Tim3Dac { get; private set; } = null!;
    public Choice<SelectTim3DacChannel> SelectedSelectTim3DacChannel { get; private set; } = null!;
    public Config<bool> At32Tim4Dac { get; private set; } = null!;
    public Choice<SelectTim4DacChannel> SelectedSelectTim4DacChannel { get; private set; } = null!;
    public Config<bool> At32Tim5Dac { get; private set; } = null!;
    public Choice<SelectTim5DacChannel> SelectedSelectTim5DacChannel { get; private set; } = null!;
    public Config<bool> At32Tim6Dac { get; private set; } = null!;
    public Choice<SelectTim6DacChannel> SelectedSelectTim6DacChannel { get; private set; } = null!;
    public Config<bool> At32Tim7Dac { get; private set; } = null!;
    public Choice<SelectTim7DacChannel> SelectedSelectTim7DacChannel { get; private set; } = null!;
    public Config<bool> At32Tim8Dac { get; private set; } = null!;
    public Choice<SelectTim8DacChannel> SelectedSelectTim8DacChannel { get; private set; } = null!;
    public Config<bool> At32Tim9Dac { get; private set; } = null!;
    public Choice<SelectTim9DacChannel> SelectedSelectTim9DacChannel { get; private set; } = null!;
    public Config<bool> At32Tim10Dac { get; private set; } = null!;
    public Choice<SelectTim10DacChannel> SelectedSelectTim10DacChannel { get; private set; } = null!;
    public Config<bool> At32Tim11Dac { get; private set; } = null!;
    public Choice<SelectTim11DacChannel> SelectedSelectTim11DacChannel { get; private set; } = null!;
    public Config<bool> At32Tim12Dac { get; private set; } = null!;
    public Choice<SelectTim12DacChannel> SelectedSelectTim12DacChannel { get; private set; } = null!;
    public Config<bool> At32Tim13Dac { get; private set; } = null!;
    public Choice<SelectTim13DacChannel> SelectedSelectTim13DacChannel { get; private set; } = null!;
    public Config<bool> At32Tim14Dac { get; private set; } = null!;
    public Choice<SelectTim14DacChannel> SelectedSelectTim14DacChannel { get; private set; } = null!;
    public Config<bool> At32Tim1Cap { get; private set; } = null!;
    public Config<int> At32Tim1Channel7 { get; private set; } = null!;
    public Config<int> At32Tim1Clock { get; private set; } = null!;
    public Config<bool> At32Tim2Cap { get; private set; } = null!;
    public Config<int> At32Tim2Channel5 { get; private set; } = null!;
    public Config<int> At32Tim2Clock { get; private set; } = null!;
    public Config<bool> At32Tim3Cap { get; private set; } = null!;
    public Config<int> At32Tim3Channel5 { get; private set; } = null!;
    public Config<int> At32Tim3Clock { get; private set; } = null!;
    public Config<bool> At32Tim4Cap { get; private set; } = null!;
    public Config<int> At32Tim4Channel5 { get; private set; } = null!;
    public Config<int> At32Tim4Clock { get; private set; } = null!;
    public Config<bool> At32Tim5Cap { get; private set; } = null!;
    public Config<int> At32Tim5Channel5 { get; private set; } = null!;
    public Config<int> At32Tim5Clock { get; private set; } = null!;
    public Config<bool> At32Tim8Cap { get; private set; } = null!;
    public Config<int> At32Tim8Channel7 { get; private set; } = null!;
    public Config<int> At32Tim8Clock { get; private set; } = null!;
    public Config<bool> At32Tim9Cap { get; private set; } = null!;
    public Config<int> At32Tim9Channel3 { get; private set; } = null!;
    public Config<int> At32Tim9Clock { get; private set; } = null!;
    public Config<bool> At32Tim10Cap { get; private set; } = null!;
    public Config<int> At32Tim10Channel2 { get; private set; } = null!;
    public Config<int> At32Tim10Clock { get; private set; } = null!;
    public Config<bool> At32Tim11Cap { get; private set; } = null!;
    public Config<int> At32Tim11Channel2 { get; private set; } = null!;
    public Config<int> At32Tim11Clock { get; private set; } = null!;
    public Config<bool> At32Tim12Cap { get; private set; } = null!;
    public Config<int> At32Tim12Channel3 { get; private set; } = null!;
    public Config<int> At32Tim12Clock { get; private set; } = null!;
    public Config<bool> At32Tim13Cap { get; private set; } = null!;
    public Config<int> At32Tim13Channel2 { get; private set; } = null!;
    public Config<int> At32Tim13Clock { get; private set; } = null!;
    public Config<bool> At32Tim14Cap { get; private set; } = null!;
    public Config<int> At32Tim14Channel2 { get; private set; } = null!;
    public Config<int> At32Tim14Clock { get; private set; } = null!;
    public At32TIMxOutputsConfigurationMenu TIMxOutputsConfiguration { get; private set; } = null!;

    internal At32TimerConfigurationMenu() : base("Timer Configuration")
    {
        if (Symbols.SchedTickless.Value)
        {
            if (!Symbols.At32TicklessSystick.Value)
            {
                At32TicklessTimer = this.Config<int>("AT32_TICKLESS_TIMER")
                    .Prompt("Tickless hardware timer")
                    .Default(2)
                    .Range(static () => RuleValue.From("1"), static () => RuleValue.From("14"))
                    .Help("If the Tickless OS feature is enabled, then one clock must be\nassigned to provided the timer needed by the OS.");
            }

            At32TicklessChannel = this.Config<int>("AT32_TICKLESS_CHANNEL")
                .Prompt("Tickless timer channel")
                .Default(1)
                .Range(static () => RuleValue.From("1"), static () => RuleValue.From("4"))
                .Help("If the Tickless OS feature is enabled, the one clock must be\nassigned to provided the free-running timer needed by the OS\nand one channel on that clock is needed to handle intervals.");
        }

        At32Oneshot = this.Config<bool>("AT32_ONESHOT")
            .Prompt("TIM one-shot wrapper")
            .Default(false)
            .Help("Enable a wrapper around the low level timer/counter functions to\nsupport one-shot timer.");

        At32Freerun = this.Config<bool>("AT32_FREERUN")
            .Prompt("TIM free-running wrapper")
            .Default(false)
            .Help("Enable a wrapper around the low level timer/counter functions to\nsupport a free-running timer.");

        if (At32Oneshot.Value)
        {
            At32OneshotMaxtimers = this.Config<int>("AT32_ONESHOT_MAXTIMERS")
                .Prompt("Maximum number of oneshot timers")
                .Default(1)
                .Range(static () => RuleValue.From("1"), static () => RuleValue.From("8"))
                .Help("Determines the maximum number of oneshot timers that can be\nsupported.  This setting pre-allocates some minimal support for each\nof the timers and places an upper limit on the number of oneshot\ntimers that you can use.");
        }

        At32PwmLlOps = this.Config<bool>("AT32_PWM_LL_OPS")
            .Prompt("PWM low-level operations")
            .Default(false)
            .Help("Enable low-level PWM ops.");

        if (Symbols.At32Tim1.Value)
        {
            At32Tim1Pwm = this.Config<bool>("AT32_TIM1_PWM")
                .Prompt("TIM1 PWM")
                .Default(false)
                .Help("Reserve timer 1 for use by PWM\n\nTimer devices may be used for different purposes.  One special purpose is\nto generate modulated outputs for such things as motor control.  If AT32_TIM1\nis defined then THIS following may also be defined to indicate that\nthe timer is intended to be used for pulsed output modulation.");
            if (Symbols.At32Tim1Pwm.Value)
            {
                Symbols.At32Pwm.Value = true;
            }
        }

        if (At32Tim1Pwm.Value)
        {
            At32Tim1Mode = this.Config<int>("AT32_TIM1_MODE")
                .Prompt("TIM1 Mode")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("4"))
                .Help("Specifies the timer mode.");

            At32Tim1Lock = this.Config<int>("AT32_TIM1_LOCK")
                .Prompt("TIM1 Lock Level Configuration")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("3"))
                .Help("Timer 1 lock level configuration");

            At32Tim1Tdts = this.Config<int>("AT32_TIM1_TDTS")
                .Prompt("TIM1 t_DTS Division")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("2"))
                .Help("Timer 1 dead-time and sampling clock (t_DTS) division");

            At32Tim1Deadtime = this.Config<int>("AT32_TIM1_DEADTIME")
                .Prompt("TIM1 Initial Dead-time")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("255"))
                .Help("Timer 1 initial dead-time");

            if (Symbols.At32PwmMultichan.Value)
            {
                At32Tim1Channel1 = this.Config<bool>("AT32_TIM1_CHANNEL1")
                    .Prompt("TIM1 Channel 1")
                    .Default(false)
                    .Help("Enables channel 1.");

                if (At32Tim1Channel1.Value)
                {
                    At32Tim1Ch1mode = this.Config<int>("AT32_TIM1_CH1MODE")
                        .Prompt("TIM1 Channel 1 Mode")
                        .Default(6)
                        .Range(static () => RuleValue.From("0"), static () => RuleValue.From("11"), when: static () => Symbols.At32HaveIpTimersV2.Value)
                        .Range(static () => RuleValue.From("0"), static () => RuleValue.From("7"), when: static () => !Symbols.At32HaveIpTimersV2.Value)
                        .Help("Specifies the channel mode. See enum at32_pwm_chanmode_e in at32_pwm.h.");

                    At32Tim1Ch1out = this.Config<bool>("AT32_TIM1_CH1OUT")
                        .Prompt("TIM1 Channel 1 Output")
                        .Default(false)
                        .Help("Enables channel 1 output.");

                    At32Tim1Ch1nout = this.Config<bool>("AT32_TIM1_CH1NOUT")
                        .Prompt("TIM1 Channel 1 Complementary Output")
                        .Default(false)
                        .Help("Enables channel 1 Complementary Output.");
                }

                At32Tim1Channel2 = this.Config<bool>("AT32_TIM1_CHANNEL2")
                    .Prompt("TIM1 Channel 2")
                    .Default(false)
                    .Help("Enables channel 2.");

                if (At32Tim1Channel2.Value)
                {
                    At32Tim1Ch2mode = this.Config<int>("AT32_TIM1_CH2MODE")
                        .Prompt("TIM1 Channel 2 Mode")
                        .Default(6)
                        .Range(static () => RuleValue.From("0"), static () => RuleValue.From("11"), when: static () => Symbols.At32HaveIpTimersV2.Value)
                        .Range(static () => RuleValue.From("0"), static () => RuleValue.From("7"), when: static () => !Symbols.At32HaveIpTimersV2.Value)
                        .Help("Specifies the channel mode. See enum at32_pwm_chanmode_e in at32_pwm.h.");

                    At32Tim1Ch2out = this.Config<bool>("AT32_TIM1_CH2OUT")
                        .Prompt("TIM1 Channel 2 Output")
                        .Default(false)
                        .Help("Enables channel 2 output.");

                    At32Tim1Ch2nout = this.Config<bool>("AT32_TIM1_CH2NOUT")
                        .Prompt("TIM1 Channel 2 Complementary Output")
                        .Default(false)
                        .Help("Enables channel 2 Complementary Output.");
                }

                At32Tim1Channel3 = this.Config<bool>("AT32_TIM1_CHANNEL3")
                    .Prompt("TIM1 Channel 3")
                    .Default(false)
                    .Help("Enables channel 3.");

                if (At32Tim1Channel3.Value)
                {
                    At32Tim1Ch3mode = this.Config<int>("AT32_TIM1_CH3MODE")
                        .Prompt("TIM1 Channel 3 Mode")
                        .Default(6)
                        .Range(static () => RuleValue.From("0"), static () => RuleValue.From("11"), when: static () => Symbols.At32HaveIpTimersV2.Value)
                        .Range(static () => RuleValue.From("0"), static () => RuleValue.From("7"), when: static () => !Symbols.At32HaveIpTimersV2.Value)
                        .Help("Specifies the channel mode. See enum at32_pwm_chanmode_e in at32_pwm.h.");

                    At32Tim1Ch3out = this.Config<bool>("AT32_TIM1_CH3OUT")
                        .Prompt("TIM1 Channel 3 Output")
                        .Default(false)
                        .Help("Enables channel 3 output.");

                    At32Tim1Ch3nout = this.Config<bool>("AT32_TIM1_CH3NOUT")
                        .Prompt("TIM1 Channel 3 Complementary Output")
                        .Default(false)
                        .Help("Enables channel 3 Complementary Output.");
                }

                At32Tim1Channel4 = this.Config<bool>("AT32_TIM1_CHANNEL4")
                    .Prompt("TIM1 Channel 4")
                    .Default(false)
                    .Help("Enables channel 4.");

                if (At32Tim1Channel4.Value)
                {
                    At32Tim1Ch4mode = this.Config<int>("AT32_TIM1_CH4MODE")
                        .Prompt("TIM1 Channel 4 Mode")
                        .Default(6)
                        .Range(static () => RuleValue.From("0"), static () => RuleValue.From("11"), when: static () => Symbols.At32HaveIpTimersV2.Value)
                        .Range(static () => RuleValue.From("0"), static () => RuleValue.From("7"), when: static () => !Symbols.At32HaveIpTimersV2.Value)
                        .Help("Specifies the channel mode. See enum at32_pwm_chanmode_e in at32_pwm.h.");

                    At32Tim1Ch4out = this.Config<bool>("AT32_TIM1_CH4OUT")
                        .Prompt("TIM1 Channel 4 Output")
                        .Default(false)
                        .Help("Enables channel 4 output.");
                }

                if (Symbols.At32HaveIpTimersV2.Value)
                {
                    At32Tim1Channel5 = this.Config<bool>("AT32_TIM1_CHANNEL5")
                        .Prompt("TIM1 Channel 5 (internal)")
                        .Default(false)
                        .Help("Enables channel 5 (not available externally)");
                }

                if (At32Tim1Channel5.Value)
                {
                    At32Tim1Ch5mode = this.Config<int>("AT32_TIM1_CH5MODE")
                        .Prompt("TIM1 Channel 5 Mode")
                        .Default(6)
                        .Range(static () => RuleValue.From("0"), static () => RuleValue.From("11"))
                        .Help("Specifies the channel mode. See enum at32_pwm_chanmode_e in at32_pwm.h.");

                    At32Tim1Ch5out = this.Config<bool>("AT32_TIM1_CH5OUT")
                        .Prompt("TIM1 Channel 5 Output")
                        .Default(false)
                        .Help("Enables channel 5 output.");
                }

                if (Symbols.At32HaveIpTimersV2.Value)
                {
                    At32Tim1Channel6 = this.Config<bool>("AT32_TIM1_CHANNEL6")
                        .Prompt("TIM1 Channel 6 (internal)")
                        .Default(false)
                        .Help("Enables channel 6 (not available externally)");
                }

                if (At32Tim1Channel6.Value)
                {
                    At32Tim1Ch6mode = this.Config<int>("AT32_TIM1_CH6MODE")
                        .Prompt("TIM1 Channel 6 Mode")
                        .Default(6)
                        .Range(static () => RuleValue.From("0"), static () => RuleValue.From("11"))
                        .Help("Specifies the channel mode. See enum at32_pwm_chanmode_e in at32_pwm.h.");

                    At32Tim1Ch6out = this.Config<bool>("AT32_TIM1_CH6OUT")
                        .Prompt("TIM1 Channel 6 Output")
                        .Default(false)
                        .Help("Enables channel 6 output.");
                }
            }

            if (!Symbols.At32PwmMultichan.Value)
            {
                At32Tim1Channel = this.Config<int>("AT32_TIM1_CHANNEL")
                    .Prompt("TIM1 PWM Output Channel")
                    .Default(1)
                    .Range(static () => RuleValue.From("1"), static () => RuleValue.From("4"))
                    .Help("If TIM1 is enabled for PWM usage, you also need specifies the timer output\nchannel {1,..,4}");

                if (Symbols.At32Tim1Channel.Raw == RuleValue.From("1"))
                {
                    At32Tim1Ch1out2 = this.Config<bool>("AT32_TIM1_CH1OUT")
                        .Prompt("TIM1 Channel 1 Output")
                        .Default(false)
                        .Help("Enables channel 1 output.");

                    At32Tim1Ch1nout2 = this.Config<bool>("AT32_TIM1_CH1NOUT")
                        .Prompt("TIM1 Channel 1 Complementary Output")
                        .Default(false)
                        .Help("Enables channel 1 Complementary Output.");
                }

                if (Symbols.At32Tim1Channel.Raw == RuleValue.From("2"))
                {
                    At32Tim1Ch2out2 = this.Config<bool>("AT32_TIM1_CH2OUT")
                        .Prompt("TIM1 Channel 2 Output")
                        .Default(false)
                        .Help("Enables channel 2 output.");

                    At32Tim1Ch2nout2 = this.Config<bool>("AT32_TIM1_CH2NOUT")
                        .Prompt("TIM1 Channel 2 Complementary Output")
                        .Default(false)
                        .Help("Enables channel 2 Complementary Output.");
                }

                if (Symbols.At32Tim1Channel.Raw == RuleValue.From("3"))
                {
                    At32Tim1Ch3out2 = this.Config<bool>("AT32_TIM1_CH3OUT")
                        .Prompt("TIM1 Channel 3 Output")
                        .Default(false)
                        .Help("Enables channel 3 output.");

                    At32Tim1Ch3nout2 = this.Config<bool>("AT32_TIM1_CH3NOUT")
                        .Prompt("TIM1 Channel 3 Complementary Output")
                        .Default(false)
                        .Help("Enables channel 3 Complementary Output.");
                }

                if (Symbols.At32Tim1Channel.Raw == RuleValue.From("4"))
                {
                    At32Tim1Ch4out2 = this.Config<bool>("AT32_TIM1_CH4OUT")
                        .Prompt("TIM1 Channel 4 Output")
                        .Default(false)
                        .Help("Enables channel 4 output.");
                }

                At32Tim1Chmode = this.Config<int>("AT32_TIM1_CHMODE")
                    .Prompt("TIM1 Channel Mode")
                    .Default(6)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("11"), when: static () => Symbols.At32HaveIpTimersV2.Value)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("7"), when: static () => !Symbols.At32HaveIpTimersV2.Value)
                    .Help("Specifies the channel mode. See enum at32_pwm_chanmode_e in at32_pwm.h.");
            }
        }

        if (Symbols.At32Tim2.Value)
        {
            At32Tim2Pwm = this.Config<bool>("AT32_TIM2_PWM")
                .Prompt("TIM2 PWM")
                .Default(false)
                .Help("Reserve timer 2 for use by PWM\n\nTimer devices may be used for different purposes.  One special purpose is\nto generate modulated outputs for such things as motor control.  If AT32_TIM2\nis defined then THIS following may also be defined to indicate that\nthe timer is intended to be used for pulsed output modulation.");
            if (Symbols.At32Tim2Pwm.Value)
            {
                Symbols.At32Pwm.Value = true;
            }
        }

        if (At32Tim2Pwm.Value)
        {
            At32Tim2Mode = this.Config<int>("AT32_TIM2_MODE")
                .Prompt("TIM2 Mode")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("4"))
                .Help("Specifies the timer mode.");

            if (Symbols.At32PwmMultichan.Value)
            {
                At32Tim2Channel1 = this.Config<bool>("AT32_TIM2_CHANNEL1")
                    .Prompt("TIM2 Channel 1")
                    .Default(false)
                    .Help("Enables channel 1.");

                if (At32Tim2Channel1.Value)
                {
                    At32Tim2Ch1mode = this.Config<int>("AT32_TIM2_CH1MODE")
                        .Prompt("TIM2 Channel 1 Mode")
                        .Default(6)
                        .Range(static () => RuleValue.From("0"), static () => RuleValue.From("11"), when: static () => Symbols.At32HaveIpTimersV2.Value)
                        .Range(static () => RuleValue.From("0"), static () => RuleValue.From("7"), when: static () => !Symbols.At32HaveIpTimersV2.Value)
                        .Help("Specifies the channel mode. See enum at32_pwm_chanmode_e in at32_pwm.h.");

                    At32Tim2Ch1out = this.Config<bool>("AT32_TIM2_CH1OUT")
                        .Prompt("TIM2 Channel 1 Output")
                        .Default(false)
                        .Help("Enables channel 1 output.");
                }

                At32Tim2Channel2 = this.Config<bool>("AT32_TIM2_CHANNEL2")
                    .Prompt("TIM2 Channel 2")
                    .Default(false)
                    .Help("Enables channel 2.");

                if (At32Tim2Channel2.Value)
                {
                    At32Tim2Ch2mode = this.Config<int>("AT32_TIM2_CH2MODE")
                        .Prompt("TIM2 Channel 2 Mode")
                        .Default(6)
                        .Range(static () => RuleValue.From("0"), static () => RuleValue.From("11"), when: static () => Symbols.At32HaveIpTimersV2.Value)
                        .Range(static () => RuleValue.From("0"), static () => RuleValue.From("7"), when: static () => !Symbols.At32HaveIpTimersV2.Value)
                        .Help("Specifies the channel mode. See enum at32_pwm_chanmode_e in at32_pwm.h.");

                    At32Tim2Ch2out = this.Config<bool>("AT32_TIM2_CH2OUT")
                        .Prompt("TIM2 Channel 2 Output")
                        .Default(false)
                        .Help("Enables channel 2 output.");
                }

                At32Tim2Channel3 = this.Config<bool>("AT32_TIM2_CHANNEL3")
                    .Prompt("TIM2 Channel 3")
                    .Default(false)
                    .Help("Enables channel 3.");

                if (At32Tim2Channel3.Value)
                {
                    At32Tim2Ch3mode = this.Config<int>("AT32_TIM2_CH3MODE")
                        .Prompt("TIM2 Channel 3 Mode")
                        .Default(6)
                        .Range(static () => RuleValue.From("0"), static () => RuleValue.From("11"), when: static () => Symbols.At32HaveIpTimersV2.Value)
                        .Range(static () => RuleValue.From("0"), static () => RuleValue.From("7"), when: static () => !Symbols.At32HaveIpTimersV2.Value)
                        .Help("Specifies the channel mode. See enum at32_pwm_chanmode_e in at32_pwm.h.");

                    At32Tim2Ch3out = this.Config<bool>("AT32_TIM2_CH3OUT")
                        .Prompt("TIM2 Channel 3 Output")
                        .Default(false)
                        .Help("Enables channel 3 output.");
                }

                At32Tim2Channel4 = this.Config<bool>("AT32_TIM2_CHANNEL4")
                    .Prompt("TIM2 Channel 4")
                    .Default(false)
                    .Help("Enables channel 4.");

                if (At32Tim2Channel4.Value)
                {
                    At32Tim2Ch4mode = this.Config<int>("AT32_TIM2_CH4MODE")
                        .Prompt("TIM2 Channel 4 Mode")
                        .Default(6)
                        .Range(static () => RuleValue.From("0"), static () => RuleValue.From("11"), when: static () => Symbols.At32HaveIpTimersV2.Value)
                        .Range(static () => RuleValue.From("0"), static () => RuleValue.From("7"), when: static () => !Symbols.At32HaveIpTimersV2.Value)
                        .Help("Specifies the channel mode. See enum at32_pwm_chanmode_e in at32_pwm.h.");

                    At32Tim2Ch4out = this.Config<bool>("AT32_TIM2_CH4OUT")
                        .Prompt("TIM2 Channel 4 Output")
                        .Default(false)
                        .Help("Enables channel 4 output.");
                }
            }

            if (!Symbols.At32PwmMultichan.Value)
            {
                At32Tim2Channel = this.Config<int>("AT32_TIM2_CHANNEL")
                    .Prompt("TIM2 PWM Output Channel")
                    .Default(1)
                    .Range(static () => RuleValue.From("1"), static () => RuleValue.From("4"))
                    .Help("If TIM2 is enabled for PWM usage, you also need specifies the timer output\nchannel {1,..,4}");

                if (Symbols.At32Tim2Channel.Raw == RuleValue.From("1"))
                {
                    At32Tim2Ch1out2 = this.Config<bool>("AT32_TIM2_CH1OUT")
                        .Prompt("TIM2 Channel 1 Output")
                        .Default(false)
                        .Help("Enables channel 1 output.");
                }

                if (Symbols.At32Tim2Channel.Raw == RuleValue.From("2"))
                {
                    At32Tim2Ch2out2 = this.Config<bool>("AT32_TIM2_CH2OUT")
                        .Prompt("TIM2 Channel 2 Output")
                        .Default(false)
                        .Help("Enables channel 2 output.");
                }

                if (Symbols.At32Tim2Channel.Raw == RuleValue.From("3"))
                {
                    At32Tim2Ch3out2 = this.Config<bool>("AT32_TIM2_CH3OUT")
                        .Prompt("TIM2 Channel 3 Output")
                        .Default(false)
                        .Help("Enables channel 3 output.");
                }

                if (Symbols.At32Tim2Channel.Raw == RuleValue.From("4"))
                {
                    At32Tim2Ch4out2 = this.Config<bool>("AT32_TIM2_CH4OUT")
                        .Prompt("TIM2 Channel 4 Output")
                        .Default(false)
                        .Help("Enables channel 4 output.");
                }

                At32Tim2Chmode = this.Config<int>("AT32_TIM2_CHMODE")
                    .Prompt("TIM2 Channel Mode")
                    .Default(6)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("11"), when: static () => Symbols.At32HaveIpTimersV2.Value)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("7"), when: static () => !Symbols.At32HaveIpTimersV2.Value)
                    .Help("Specifies the channel mode. See enum at32_pwm_chanmode_e in at32_pwm.h.");
            }
        }

        if (Symbols.At32Tim3.Value)
        {
            At32Tim3Pwm = this.Config<bool>("AT32_TIM3_PWM")
                .Prompt("TIM3 PWM")
                .Default(false)
                .Help("Reserve timer 3 for use by PWM\n\nTimer devices may be used for different purposes.  One special purpose is\nto generate modulated outputs for such things as motor control.  If AT32_TIM3\nis defined then THIS following may also be defined to indicate that\nthe timer is intended to be used for pulsed output modulation.");
            if (Symbols.At32Tim3Pwm.Value)
            {
                Symbols.At32Pwm.Value = true;
            }
        }

        if (At32Tim3Pwm.Value)
        {
            At32Tim3Mode = this.Config<int>("AT32_TIM3_MODE")
                .Prompt("TIM3 Mode")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("4"))
                .Help("Specifies the timer mode.");

            if (Symbols.At32PwmMultichan.Value)
            {
                At32Tim3Channel1 = this.Config<bool>("AT32_TIM3_CHANNEL1")
                    .Prompt("TIM3 Channel 1")
                    .Default(false)
                    .Help("Enables channel 1.");

                if (At32Tim3Channel1.Value)
                {
                    At32Tim3Ch1mode = this.Config<int>("AT32_TIM3_CH1MODE")
                        .Prompt("TIM3 Channel 1 Mode")
                        .Default(6)
                        .Range(static () => RuleValue.From("0"), static () => RuleValue.From("11"), when: static () => Symbols.At32HaveIpTimersV2.Value)
                        .Range(static () => RuleValue.From("0"), static () => RuleValue.From("7"), when: static () => !Symbols.At32HaveIpTimersV2.Value)
                        .Help("Specifies the channel mode. See enum at32_pwm_chanmode_e in at32_pwm.h.");

                    At32Tim3Ch1out = this.Config<bool>("AT32_TIM3_CH1OUT")
                        .Prompt("TIM3 Channel 1 Output")
                        .Default(false)
                        .Help("Enables channel 1 output.");
                }

                At32Tim3Channel2 = this.Config<bool>("AT32_TIM3_CHANNEL2")
                    .Prompt("TIM3 Channel 2")
                    .Default(false)
                    .Help("Enables channel 2.");

                if (At32Tim3Channel2.Value)
                {
                    At32Tim3Ch2mode = this.Config<int>("AT32_TIM3_CH2MODE")
                        .Prompt("TIM3 Channel 2 Mode")
                        .Default(6)
                        .Range(static () => RuleValue.From("0"), static () => RuleValue.From("11"), when: static () => Symbols.At32HaveIpTimersV2.Value)
                        .Range(static () => RuleValue.From("0"), static () => RuleValue.From("7"), when: static () => !Symbols.At32HaveIpTimersV2.Value)
                        .Help("Specifies the channel mode. See enum at32_pwm_chanmode_e in at32_pwm.h.");

                    At32Tim3Ch2out = this.Config<bool>("AT32_TIM3_CH2OUT")
                        .Prompt("TIM3 Channel 2 Output")
                        .Default(false)
                        .Help("Enables channel 2 output.");
                }

                At32Tim3Channel3 = this.Config<bool>("AT32_TIM3_CHANNEL3")
                    .Prompt("TIM3 Channel 3")
                    .Default(false)
                    .Help("Enables channel 3.");

                if (At32Tim3Channel3.Value)
                {
                    At32Tim3Ch3mode = this.Config<int>("AT32_TIM3_CH3MODE")
                        .Prompt("TIM3 Channel 3 Mode")
                        .Default(6)
                        .Range(static () => RuleValue.From("0"), static () => RuleValue.From("11"), when: static () => Symbols.At32HaveIpTimersV2.Value)
                        .Range(static () => RuleValue.From("0"), static () => RuleValue.From("7"), when: static () => !Symbols.At32HaveIpTimersV2.Value)
                        .Help("Specifies the channel mode. See enum at32_pwm_chanmode_e in at32_pwm.h.");

                    At32Tim3Ch3out = this.Config<bool>("AT32_TIM3_CH3OUT")
                        .Prompt("TIM3 Channel 3 Output")
                        .Default(false)
                        .Help("Enables channel 3 output.");
                }

                At32Tim3Channel4 = this.Config<bool>("AT32_TIM3_CHANNEL4")
                    .Prompt("TIM3 Channel 4")
                    .Default(false)
                    .Help("Enables channel 4.");

                if (At32Tim3Channel4.Value)
                {
                    At32Tim3Ch4mode = this.Config<int>("AT32_TIM3_CH4MODE")
                        .Prompt("TIM3 Channel 4 Mode")
                        .Default(6)
                        .Range(static () => RuleValue.From("0"), static () => RuleValue.From("11"), when: static () => Symbols.At32HaveIpTimersV2.Value)
                        .Range(static () => RuleValue.From("0"), static () => RuleValue.From("7"), when: static () => !Symbols.At32HaveIpTimersV2.Value)
                        .Help("Specifies the channel mode. See enum at32_pwm_chanmode_e in at32_pwm.h.");

                    At32Tim3Ch4out = this.Config<bool>("AT32_TIM3_CH4OUT")
                        .Prompt("TIM3 Channel 4 Output")
                        .Default(false)
                        .Help("Enables channel 4 output.");
                }
            }

            if (!Symbols.At32PwmMultichan.Value)
            {
                At32Tim3Channel = this.Config<int>("AT32_TIM3_CHANNEL")
                    .Prompt("TIM3 PWM Output Channel")
                    .Default(1)
                    .Range(static () => RuleValue.From("1"), static () => RuleValue.From("4"))
                    .Help("If TIM3 is enabled for PWM usage, you also need specifies the timer output\nchannel {1,..,4}");

                if (Symbols.At32Tim3Channel.Raw == RuleValue.From("1"))
                {
                    At32Tim3Ch1out2 = this.Config<bool>("AT32_TIM3_CH1OUT")
                        .Prompt("TIM3 Channel 1 Output")
                        .Default(false)
                        .Help("Enables channel 1 output.");
                }

                if (Symbols.At32Tim3Channel.Raw == RuleValue.From("2"))
                {
                    At32Tim3Ch2out2 = this.Config<bool>("AT32_TIM3_CH2OUT")
                        .Prompt("TIM3 Channel 2 Output")
                        .Default(false)
                        .Help("Enables channel 2 output.");
                }

                if (Symbols.At32Tim3Channel.Raw == RuleValue.From("3"))
                {
                    At32Tim3Ch3out2 = this.Config<bool>("AT32_TIM3_CH3OUT")
                        .Prompt("TIM3 Channel 3 Output")
                        .Default(false)
                        .Help("Enables channel 3 output.");
                }

                if (Symbols.At32Tim3Channel.Raw == RuleValue.From("4"))
                {
                    At32Tim3Ch4out2 = this.Config<bool>("AT32_TIM3_CH4OUT")
                        .Prompt("TIM3 Channel 4 Output")
                        .Default(false)
                        .Help("Enables channel 4 output.");
                }

                At32Tim3Chmode = this.Config<int>("AT32_TIM3_CHMODE")
                    .Prompt("TIM3 Channel Mode")
                    .Default(6)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("11"), when: static () => Symbols.At32HaveIpTimersV2.Value)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("7"), when: static () => !Symbols.At32HaveIpTimersV2.Value)
                    .Help("Specifies the channel mode. See enum at32_pwm_chanmode_e in at32_pwm.h.");
            }
        }

        if (Symbols.At32Tim4.Value)
        {
            At32Tim4Pwm = this.Config<bool>("AT32_TIM4_PWM")
                .Prompt("TIM4 PWM")
                .Default(false)
                .Help("Reserve timer 4 for use by PWM\n\nTimer devices may be used for different purposes.  One special purpose is\nto generate modulated outputs for such things as motor control.  If AT32_TIM4\nis defined then THIS following may also be defined to indicate that\nthe timer is intended to be used for pulsed output modulation.");
            if (Symbols.At32Tim4Pwm.Value)
            {
                Symbols.At32Pwm.Value = true;
            }
        }

        if (At32Tim4Pwm.Value)
        {
            At32Tim4Mode = this.Config<int>("AT32_TIM4_MODE")
                .Prompt("TIM4 Mode")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("4"))
                .Help("Specifies the timer mode.");

            if (Symbols.At32PwmMultichan.Value)
            {
                At32Tim4Channel1 = this.Config<bool>("AT32_TIM4_CHANNEL1")
                    .Prompt("TIM4 Channel 1")
                    .Default(false)
                    .Help("Enables channel 1.");

                if (At32Tim4Channel1.Value)
                {
                    At32Tim4Ch1mode = this.Config<int>("AT32_TIM4_CH1MODE")
                        .Prompt("TIM4 Channel 1 Mode")
                        .Default(6)
                        .Range(static () => RuleValue.From("0"), static () => RuleValue.From("11"), when: static () => Symbols.At32HaveIpTimersV2.Value)
                        .Range(static () => RuleValue.From("0"), static () => RuleValue.From("7"), when: static () => !Symbols.At32HaveIpTimersV2.Value)
                        .Help("Specifies the channel mode. See enum at32_pwm_chanmode_e in at32_pwm.h.");

                    At32Tim4Ch1out = this.Config<bool>("AT32_TIM4_CH1OUT")
                        .Prompt("TIM4 Channel 1 Output")
                        .Default(false)
                        .Help("Enables channel 1 output.");
                }

                At32Tim4Channel2 = this.Config<bool>("AT32_TIM4_CHANNEL2")
                    .Prompt("TIM4 Channel 2")
                    .Default(false)
                    .Help("Enables channel 2.");

                if (At32Tim4Channel2.Value)
                {
                    At32Tim4Ch2mode = this.Config<int>("AT32_TIM4_CH2MODE")
                        .Prompt("TIM4 Channel 2 Mode")
                        .Default(6)
                        .Range(static () => RuleValue.From("0"), static () => RuleValue.From("11"), when: static () => Symbols.At32HaveIpTimersV2.Value)
                        .Range(static () => RuleValue.From("0"), static () => RuleValue.From("7"), when: static () => !Symbols.At32HaveIpTimersV2.Value)
                        .Help("Specifies the channel mode. See enum at32_pwm_chanmode_e in at32_pwm.h.");

                    At32Tim4Ch2out = this.Config<bool>("AT32_TIM4_CH2OUT")
                        .Prompt("TIM4 Channel 2 Output")
                        .Default(false)
                        .Help("Enables channel 2 output.");
                }

                At32Tim4Channel3 = this.Config<bool>("AT32_TIM4_CHANNEL3")
                    .Prompt("TIM4 Channel 3")
                    .Default(false)
                    .Help("Enables channel 3.");

                if (At32Tim4Channel3.Value)
                {
                    At32Tim4Ch3mode = this.Config<int>("AT32_TIM4_CH3MODE")
                        .Prompt("TIM4 Channel 3 Mode")
                        .Default(6)
                        .Range(static () => RuleValue.From("0"), static () => RuleValue.From("11"), when: static () => Symbols.At32HaveIpTimersV2.Value)
                        .Range(static () => RuleValue.From("0"), static () => RuleValue.From("7"), when: static () => !Symbols.At32HaveIpTimersV2.Value)
                        .Help("Specifies the channel mode. See enum at32_pwm_chanmode_e in at32_pwm.h.");

                    At32Tim4Ch3out = this.Config<bool>("AT32_TIM4_CH3OUT")
                        .Prompt("TIM4 Channel 3 Output")
                        .Default(false)
                        .Help("Enables channel 3 output.");
                }

                At32Tim4Channel4 = this.Config<bool>("AT32_TIM4_CHANNEL4")
                    .Prompt("TIM4 Channel 4")
                    .Default(false)
                    .Help("Enables channel 4.");

                if (At32Tim4Channel4.Value)
                {
                    At32Tim4Ch4mode = this.Config<int>("AT32_TIM4_CH4MODE")
                        .Prompt("TIM4 Channel 4 Mode")
                        .Default(6)
                        .Range(static () => RuleValue.From("0"), static () => RuleValue.From("11"), when: static () => Symbols.At32HaveIpTimersV2.Value)
                        .Range(static () => RuleValue.From("0"), static () => RuleValue.From("7"), when: static () => !Symbols.At32HaveIpTimersV2.Value)
                        .Help("Specifies the channel mode. See enum at32_pwm_chanmode_e in at32_pwm.h.");

                    At32Tim4Ch4out = this.Config<bool>("AT32_TIM4_CH4OUT")
                        .Prompt("TIM4 Channel 4 Output")
                        .Default(false)
                        .Help("Enables channel 4 output.");
                }
            }

            if (!Symbols.At32PwmMultichan.Value)
            {
                At32Tim4Channel = this.Config<int>("AT32_TIM4_CHANNEL")
                    .Prompt("TIM4 PWM Output Channel")
                    .Default(1)
                    .Range(static () => RuleValue.From("1"), static () => RuleValue.From("4"))
                    .Help("If TIM4 is enabled for PWM usage, you also need specifies the timer output\nchannel {1,..,4}");

                if (Symbols.At32Tim4Channel.Raw == RuleValue.From("1"))
                {
                    At32Tim4Ch1out2 = this.Config<bool>("AT32_TIM4_CH1OUT")
                        .Prompt("TIM4 Channel 1 Output")
                        .Default(false)
                        .Help("Enables channel 1 output.");
                }

                if (Symbols.At32Tim4Channel.Raw == RuleValue.From("2"))
                {
                    At32Tim4Ch2out2 = this.Config<bool>("AT32_TIM4_CH2OUT")
                        .Prompt("TIM4 Channel 2 Output")
                        .Default(false)
                        .Help("Enables channel 2 output.");
                }

                if (Symbols.At32Tim4Channel.Raw == RuleValue.From("3"))
                {
                    At32Tim4Ch3out2 = this.Config<bool>("AT32_TIM4_CH3OUT")
                        .Prompt("TIM4 Channel 3 Output")
                        .Default(false)
                        .Help("Enables channel 3 output.");
                }

                if (Symbols.At32Tim4Channel.Raw == RuleValue.From("4"))
                {
                    At32Tim4Ch4out2 = this.Config<bool>("AT32_TIM4_CH4OUT")
                        .Prompt("TIM4 Channel 4 Output")
                        .Default(false)
                        .Help("Enables channel 4 output.");
                }

                At32Tim4Chmode = this.Config<int>("AT32_TIM4_CHMODE")
                    .Prompt("TIM4 Channel Mode")
                    .Default(6)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("11"), when: static () => Symbols.At32HaveIpTimersV2.Value)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("7"), when: static () => !Symbols.At32HaveIpTimersV2.Value)
                    .Help("Specifies the channel mode. See enum at32_pwm_chanmode_e in at32_pwm.h.");
            }
        }

        if (Symbols.At32Tim5.Value)
        {
            At32Tim5Pwm = this.Config<bool>("AT32_TIM5_PWM")
                .Prompt("TIM5 PWM")
                .Default(false)
                .Help("Reserve timer 5 for use by PWM\n\nTimer devices may be used for different purposes.  One special purpose is\nto generate modulated outputs for such things as motor control.  If AT32_TIM5\nis defined then THIS following may also be defined to indicate that\nthe timer is intended to be used for pulsed output modulation.");
            if (Symbols.At32Tim5Pwm.Value)
            {
                Symbols.At32Pwm.Value = true;
            }
        }

        if (At32Tim5Pwm.Value)
        {
            At32Tim5Mode = this.Config<int>("AT32_TIM5_MODE")
                .Prompt("TIM5 Mode")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("4"))
                .Help("Specifies the timer mode.");

            if (Symbols.At32PwmMultichan.Value)
            {
                At32Tim5Channel1 = this.Config<bool>("AT32_TIM5_CHANNEL1")
                    .Prompt("TIM5 Channel 1")
                    .Default(false)
                    .Help("Enables channel 1.");

                if (At32Tim5Channel1.Value)
                {
                    At32Tim5Ch1mode = this.Config<int>("AT32_TIM5_CH1MODE")
                        .Prompt("TIM5 Channel 1 Mode")
                        .Default(6)
                        .Range(static () => RuleValue.From("0"), static () => RuleValue.From("11"), when: static () => Symbols.At32HaveIpTimersV2.Value)
                        .Range(static () => RuleValue.From("0"), static () => RuleValue.From("7"), when: static () => !Symbols.At32HaveIpTimersV2.Value)
                        .Help("Specifies the channel mode. See enum at32_pwm_chanmode_e in at32_pwm.h.");

                    At32Tim5Ch1out = this.Config<bool>("AT32_TIM5_CH1OUT")
                        .Prompt("TIM5 Channel 1 Output")
                        .Default(false)
                        .Help("Enables channel 1 output.");
                }

                At32Tim5Channel2 = this.Config<bool>("AT32_TIM5_CHANNEL2")
                    .Prompt("TIM5 Channel 2")
                    .Default(false)
                    .Help("Enables channel 2.");

                if (At32Tim5Channel2.Value)
                {
                    At32Tim5Ch2mode = this.Config<int>("AT32_TIM5_CH2MODE")
                        .Prompt("TIM5 Channel 2 Mode")
                        .Default(6)
                        .Range(static () => RuleValue.From("0"), static () => RuleValue.From("11"), when: static () => Symbols.At32HaveIpTimersV2.Value)
                        .Range(static () => RuleValue.From("0"), static () => RuleValue.From("7"), when: static () => !Symbols.At32HaveIpTimersV2.Value)
                        .Help("Specifies the channel mode. See enum at32_pwm_chanmode_e in at32_pwm.h.");

                    At32Tim5Ch2out = this.Config<bool>("AT32_TIM5_CH2OUT")
                        .Prompt("TIM5 Channel 2 Output")
                        .Default(false)
                        .Help("Enables channel 2 output.");
                }

                At32Tim5Channel3 = this.Config<bool>("AT32_TIM5_CHANNEL3")
                    .Prompt("TIM5 Channel 3")
                    .Default(false)
                    .Help("Enables channel 3.");

                if (At32Tim5Channel3.Value)
                {
                    At32Tim5Ch3mode = this.Config<int>("AT32_TIM5_CH3MODE")
                        .Prompt("TIM5 Channel 3 Mode")
                        .Default(6)
                        .Range(static () => RuleValue.From("0"), static () => RuleValue.From("11"), when: static () => Symbols.At32HaveIpTimersV2.Value)
                        .Range(static () => RuleValue.From("0"), static () => RuleValue.From("7"), when: static () => !Symbols.At32HaveIpTimersV2.Value)
                        .Help("Specifies the channel mode. See enum at32_pwm_chanmode_e in at32_pwm.h.");

                    At32Tim5Ch3out = this.Config<bool>("AT32_TIM5_CH3OUT")
                        .Prompt("TIM5 Channel 3 Output")
                        .Default(false)
                        .Help("Enables channel 3 output.");
                }

                At32Tim5Channel4 = this.Config<bool>("AT32_TIM5_CHANNEL4")
                    .Prompt("TIM5 Channel 4")
                    .Default(false)
                    .Help("Enables channel 4.");

                if (At32Tim5Channel4.Value)
                {
                    At32Tim5Ch4mode = this.Config<int>("AT32_TIM5_CH4MODE")
                        .Prompt("TIM5 Channel 4 Mode")
                        .Default(6)
                        .Range(static () => RuleValue.From("0"), static () => RuleValue.From("11"), when: static () => Symbols.At32HaveIpTimersV2.Value)
                        .Range(static () => RuleValue.From("0"), static () => RuleValue.From("7"), when: static () => !Symbols.At32HaveIpTimersV2.Value)
                        .Help("Specifies the channel mode. See enum at32_pwm_chanmode_e in at32_pwm.h.");

                    At32Tim5Ch4out = this.Config<bool>("AT32_TIM5_CH4OUT")
                        .Prompt("TIM5 Channel 4 Output")
                        .Default(false)
                        .Help("Enables channel 4 output.");
                }
            }

            if (!Symbols.At32PwmMultichan.Value)
            {
                At32Tim5Channel = this.Config<int>("AT32_TIM5_CHANNEL")
                    .Prompt("TIM5 PWM Output Channel")
                    .Default(1)
                    .Range(static () => RuleValue.From("1"), static () => RuleValue.From("4"))
                    .Help("If TIM5 is enabled for PWM usage, you also need specifies the timer output\nchannel {1,..,4}");

                if (Symbols.At32Tim5Channel.Raw == RuleValue.From("1"))
                {
                    At32Tim5Ch1out2 = this.Config<bool>("AT32_TIM5_CH1OUT")
                        .Prompt("TIM5 Channel 1 Output")
                        .Default(false)
                        .Help("Enables channel 1 output.");
                }

                if (Symbols.At32Tim5Channel.Raw == RuleValue.From("2"))
                {
                    At32Tim5Ch2out2 = this.Config<bool>("AT32_TIM5_CH2OUT")
                        .Prompt("TIM5 Channel 2 Output")
                        .Default(false)
                        .Help("Enables channel 2 output.");
                }

                if (Symbols.At32Tim5Channel.Raw == RuleValue.From("3"))
                {
                    At32Tim5Ch3out2 = this.Config<bool>("AT32_TIM5_CH3OUT")
                        .Prompt("TIM5 Channel 3 Output")
                        .Default(false)
                        .Help("Enables channel 3 output.");
                }

                if (Symbols.At32Tim5Channel.Raw == RuleValue.From("4"))
                {
                    At32Tim5Ch4out2 = this.Config<bool>("AT32_TIM5_CH4OUT")
                        .Prompt("TIM5 Channel 4 Output")
                        .Default(false)
                        .Help("Enables channel 4 output.");
                }

                At32Tim5Chmode = this.Config<int>("AT32_TIM5_CHMODE")
                    .Prompt("TIM5 Channel Mode")
                    .Default(6)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("11"), when: static () => Symbols.At32HaveIpTimersV2.Value)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("7"), when: static () => !Symbols.At32HaveIpTimersV2.Value)
                    .Help("Specifies the channel mode. See enum at32_pwm_chanmode_e in at32_pwm.h.");
            }
        }

        if (Symbols.At32Tim8.Value)
        {
            At32Tim8Pwm = this.Config<bool>("AT32_TIM8_PWM")
                .Prompt("TIM8 PWM")
                .Default(false)
                .Help("Reserve timer 8 for use by PWM\n\nTimer devices may be used for different purposes.  One special purpose is\nto generate modulated outputs for such things as motor control.  If AT32_TIM8\nis defined then THIS following may also be defined to indicate that\nthe timer is intended to be used for pulsed output modulation.");
            if (Symbols.At32Tim8Pwm.Value)
            {
                Symbols.At32Pwm.Value = true;
            }
        }

        if (At32Tim8Pwm.Value)
        {
            At32Tim8Mode = this.Config<int>("AT32_TIM8_MODE")
                .Prompt("TIM8 Mode")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("4"))
                .Help("Specifies the timer mode.");

            At32Tim8Lock = this.Config<int>("AT32_TIM8_LOCK")
                .Prompt("TIM8 Lock Level Configuration")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("3"))
                .Help("Timer 8 lock level configuration");

            At32Tim8Deadtime = this.Config<int>("AT32_TIM8_DEADTIME")
                .Prompt("TIM8 Initial Dead-time")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("255"))
                .Help("Timer 8 initial dead-time");

            At32Tim8Tdts = this.Config<int>("AT32_TIM8_TDTS")
                .Prompt("TIM8 t_DTS Division")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("2"))
                .Help("Timer 8 dead-time and sampling clock (t_DTS) division");

            if (Symbols.At32PwmMultichan.Value)
            {
                At32Tim8Channel1 = this.Config<bool>("AT32_TIM8_CHANNEL1")
                    .Prompt("TIM8 Channel 1")
                    .Default(false)
                    .Help("Enables channel 1.");

                if (At32Tim8Channel1.Value)
                {
                    At32Tim8Ch1mode = this.Config<int>("AT32_TIM8_CH1MODE")
                        .Prompt("TIM8 Channel 1 Mode")
                        .Default(6)
                        .Range(static () => RuleValue.From("0"), static () => RuleValue.From("11"), when: static () => Symbols.At32HaveIpTimersV2.Value)
                        .Range(static () => RuleValue.From("0"), static () => RuleValue.From("7"), when: static () => !Symbols.At32HaveIpTimersV2.Value)
                        .Help("Specifies the channel mode. See enum at32_pwm_chanmode_e in at32_pwm.h.");

                    At32Tim8Ch1out = this.Config<bool>("AT32_TIM8_CH1OUT")
                        .Prompt("TIM8 Channel 1 Output")
                        .Default(false)
                        .Help("Enables channel 1 output.");

                    At32Tim8Ch1nout = this.Config<bool>("AT32_TIM8_CH1NOUT")
                        .Prompt("TIM8 Channel 1 Complementary Output")
                        .Default(false)
                        .Help("Enables channel 1 Complementary Output.");
                }

                At32Tim8Channel2 = this.Config<bool>("AT32_TIM8_CHANNEL2")
                    .Prompt("TIM8 Channel 2")
                    .Default(false)
                    .Help("Enables channel 2.");

                if (At32Tim8Channel2.Value)
                {
                    At32Tim8Ch2mode = this.Config<int>("AT32_TIM8_CH2MODE")
                        .Prompt("TIM8 Channel 2 Mode")
                        .Default(6)
                        .Range(static () => RuleValue.From("0"), static () => RuleValue.From("11"), when: static () => Symbols.At32HaveIpTimersV2.Value)
                        .Range(static () => RuleValue.From("0"), static () => RuleValue.From("7"), when: static () => !Symbols.At32HaveIpTimersV2.Value)
                        .Help("Specifies the channel mode. See enum at32_pwm_chanmode_e in at32_pwm.h.");

                    At32Tim8Ch2out = this.Config<bool>("AT32_TIM8_CH2OUT")
                        .Prompt("TIM8 Channel 2 Output")
                        .Default(false)
                        .Help("Enables channel 2 output.");

                    At32Tim8Ch2nout = this.Config<bool>("AT32_TIM8_CH2NOUT")
                        .Prompt("TIM8 Channel 2 Complementary Output")
                        .Default(false)
                        .Help("Enables channel 2 Complementary Output.");
                }

                At32Tim8Channel3 = this.Config<bool>("AT32_TIM8_CHANNEL3")
                    .Prompt("TIM8 Channel 3")
                    .Default(false)
                    .Help("Enables channel 3.");

                if (At32Tim8Channel3.Value)
                {
                    At32Tim8Ch3mode = this.Config<int>("AT32_TIM8_CH3MODE")
                        .Prompt("TIM8 Channel 3 Mode")
                        .Default(6)
                        .Range(static () => RuleValue.From("0"), static () => RuleValue.From("11"), when: static () => Symbols.At32HaveIpTimersV2.Value)
                        .Range(static () => RuleValue.From("0"), static () => RuleValue.From("7"), when: static () => !Symbols.At32HaveIpTimersV2.Value)
                        .Help("Specifies the channel mode. See enum at32_pwm_chanmode_e in at32_pwm.h.");

                    At32Tim8Ch3out = this.Config<bool>("AT32_TIM8_CH3OUT")
                        .Prompt("TIM8 Channel 3 Output")
                        .Default(false)
                        .Help("Enables channel 3 output.");

                    At32Tim8Ch3nout = this.Config<bool>("AT32_TIM8_CH3NOUT")
                        .Prompt("TIM8 Channel 3 Complementary Output")
                        .Default(false)
                        .Help("Enables channel 3 Complementary Output.");
                }

                At32Tim8Channel4 = this.Config<bool>("AT32_TIM8_CHANNEL4")
                    .Prompt("TIM8 Channel 4")
                    .Default(false)
                    .Help("Enables channel 4.");

                if (At32Tim8Channel4.Value)
                {
                    At32Tim8Ch4mode = this.Config<int>("AT32_TIM8_CH4MODE")
                        .Prompt("TIM8 Channel 4 Mode")
                        .Default(6)
                        .Range(static () => RuleValue.From("0"), static () => RuleValue.From("11"), when: static () => Symbols.At32HaveIpTimersV2.Value)
                        .Range(static () => RuleValue.From("0"), static () => RuleValue.From("7"), when: static () => !Symbols.At32HaveIpTimersV2.Value)
                        .Help("Specifies the channel mode. See enum at32_pwm_chanmode_e in at32_pwm.h.");

                    At32Tim8Ch4out = this.Config<bool>("AT32_TIM8_CH4OUT")
                        .Prompt("TIM8 Channel 4 Output")
                        .Default(false)
                        .Help("Enables channel 4 output.");
                }

                if (Symbols.At32HaveIpTimersV2.Value)
                {
                    At32Tim8Channel5 = this.Config<bool>("AT32_TIM8_CHANNEL5")
                        .Prompt("TIM8 Channel 5 (internal)")
                        .Default(false)
                        .Help("Enables channel 5 (not available externally)");
                }

                if (At32Tim8Channel5.Value)
                {
                    At32Tim8Ch5mode = this.Config<int>("AT32_TIM8_CH5MODE")
                        .Prompt("TIM8 Channel 5 Mode")
                        .Default(6)
                        .Range(static () => RuleValue.From("0"), static () => RuleValue.From("11"))
                        .Help("Specifies the channel mode. See enum at32_pwm_chanmode_e in at32_pwm.h.");

                    At32Tim8Ch5out = this.Config<bool>("AT32_TIM8_CH5OUT")
                        .Prompt("TIM8 Channel 5 Output")
                        .Default(false)
                        .Help("Enables channel 5 output.");
                }

                if (Symbols.At32HaveIpTimersV2.Value)
                {
                    At32Tim8Channel6 = this.Config<bool>("AT32_TIM8_CHANNEL6")
                        .Prompt("TIM8 Channel 6 (internal)")
                        .Default(false)
                        .Help("Enables channel 6 (not available externally)");
                }

                if (At32Tim8Channel6.Value)
                {
                    At32Tim8Ch6mode = this.Config<int>("AT32_TIM8_CH6MODE")
                        .Prompt("TIM8 Channel 6 Mode")
                        .Default(6)
                        .Range(static () => RuleValue.From("0"), static () => RuleValue.From("11"))
                        .Help("Specifies the channel mode. See enum at32_pwm_chanmode_e in at32_pwm.h.");

                    At32Tim8Ch6out = this.Config<bool>("AT32_TIM8_CH6OUT")
                        .Prompt("TIM8 Channel 6 Output")
                        .Default(false)
                        .Help("Enables channel 6 output.");
                }
            }

            if (!Symbols.At32PwmMultichan.Value)
            {
                At32Tim8Channel = this.Config<int>("AT32_TIM8_CHANNEL")
                    .Prompt("TIM8 PWM Output Channel")
                    .Default(1)
                    .Range(static () => RuleValue.From("1"), static () => RuleValue.From("4"))
                    .Help("If TIM8 is enabled for PWM usage, you also need specifies the timer output\nchannel {1,..,4}");

                if (Symbols.At32Tim8Channel.Raw == RuleValue.From("1"))
                {
                    At32Tim8Ch1out2 = this.Config<bool>("AT32_TIM8_CH1OUT")
                        .Prompt("TIM8 Channel 1 Output")
                        .Default(false)
                        .Help("Enables channel 1 output.");

                    At32Tim8Ch1nout2 = this.Config<bool>("AT32_TIM8_CH1NOUT")
                        .Prompt("TIM8 Channel 1 Complementary Output")
                        .Default(false)
                        .Help("Enables channel 1 Complementary Output.");
                }

                if (Symbols.At32Tim8Channel.Raw == RuleValue.From("2"))
                {
                    At32Tim8Ch2out2 = this.Config<bool>("AT32_TIM8_CH2OUT")
                        .Prompt("TIM8 Channel 2 Output")
                        .Default(false)
                        .Help("Enables channel 2 output.");

                    At32Tim8Ch2nout2 = this.Config<bool>("AT32_TIM8_CH2NOUT")
                        .Prompt("TIM8 Channel 2 Complementary Output")
                        .Default(false)
                        .Help("Enables channel 2 Complementary Output.");
                }

                if (Symbols.At32Tim8Channel.Raw == RuleValue.From("3"))
                {
                    At32Tim8Ch3out2 = this.Config<bool>("AT32_TIM8_CH3OUT")
                        .Prompt("TIM8 Channel 3 Output")
                        .Default(false)
                        .Help("Enables channel 3 output.");

                    At32Tim8Ch3nout2 = this.Config<bool>("AT32_TIM8_CH3NOUT")
                        .Prompt("TIM8 Channel 3 Complementary Output")
                        .Default(false)
                        .Help("Enables channel 3 Complementary Output.");
                }

                if (Symbols.At32Tim8Channel.Raw == RuleValue.From("4"))
                {
                    At32Tim8Ch4out2 = this.Config<bool>("AT32_TIM8_CH4OUT")
                        .Prompt("TIM8 Channel 4 Output")
                        .Default(false)
                        .Help("Enables channel 4 output.");
                }

                At32Tim8Chmode = this.Config<int>("AT32_TIM8_CHMODE")
                    .Prompt("TIM8 Channel Mode")
                    .Default(6)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("11"), when: static () => Symbols.At32HaveIpTimersV2.Value)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("7"), when: static () => !Symbols.At32HaveIpTimersV2.Value)
                    .Help("Specifies the channel mode. See enum at32_pwm_chanmode_e in at32_pwm.h.");
            }
        }

        if (Symbols.At32Tim9.Value)
        {
            At32Tim9Pwm = this.Config<bool>("AT32_TIM9_PWM")
                .Prompt("TIM9 PWM")
                .Default(false)
                .Help("Reserve timer 9 for use by PWM\n\nTimer devices may be used for different purposes.  One special purpose is\nto generate modulated outputs for such things as motor control.  If AT32_TIM9\nis defined then THIS following may also be defined to indicate that\nthe timer is intended to be used for pulsed output modulation.");
            if (Symbols.At32Tim9Pwm.Value)
            {
                Symbols.At32Pwm.Value = true;
            }
        }

        if (At32Tim9Pwm.Value)
        {
            if (Symbols.At32PwmMultichan.Value)
            {
                At32Tim9Channel1 = this.Config<bool>("AT32_TIM9_CHANNEL1")
                    .Prompt("TIM9 Channel 1")
                    .Default(false)
                    .Help("Enables channel 1.");

                if (At32Tim9Channel1.Value)
                {
                    At32Tim9Ch1mode = this.Config<int>("AT32_TIM9_CH1MODE")
                        .Prompt("TIM9 Channel 1 Mode")
                        .Default(6)
                        .Range(static () => RuleValue.From("0"), static () => RuleValue.From("11"), when: static () => Symbols.At32HaveIpTimersV2.Value)
                        .Range(static () => RuleValue.From("0"), static () => RuleValue.From("7"), when: static () => !Symbols.At32HaveIpTimersV2.Value)
                        .Help("Specifies the channel mode. See enum at32_pwm_chanmode_e in at32_pwm.h.");

                    At32Tim9Ch1out = this.Config<bool>("AT32_TIM9_CH1OUT")
                        .Prompt("TIM9 Channel 1 Output")
                        .Default(false)
                        .Help("Enables channel 1 output.");
                }

                At32Tim9Channel2 = this.Config<bool>("AT32_TIM9_CHANNEL2")
                    .Prompt("TIM9 Channel 2")
                    .Default(false)
                    .Help("Enables channel 2.");

                if (At32Tim9Channel2.Value)
                {
                    At32Tim9Ch2mode = this.Config<int>("AT32_TIM9_CH2MODE")
                        .Prompt("TIM9 Channel 2 Mode")
                        .Default(6)
                        .Range(static () => RuleValue.From("0"), static () => RuleValue.From("11"), when: static () => Symbols.At32HaveIpTimersV2.Value)
                        .Range(static () => RuleValue.From("0"), static () => RuleValue.From("7"), when: static () => !Symbols.At32HaveIpTimersV2.Value)
                        .Help("Specifies the channel mode. See enum at32_pwm_chanmode_e in at32_pwm.h.");

                    At32Tim9Ch2out = this.Config<bool>("AT32_TIM9_CH2OUT")
                        .Prompt("TIM9 Channel 2 Output")
                        .Default(false)
                        .Help("Enables channel 2 output.");
                }
            }

            if (!Symbols.At32PwmMultichan.Value)
            {
                At32Tim9Channel = this.Config<int>("AT32_TIM9_CHANNEL")
                    .Prompt("TIM9 PWM Output Channel")
                    .Default(1)
                    .Range(static () => RuleValue.From("1"), static () => RuleValue.From("2"))
                    .Help("If TIM9 is enabled for PWM usage, you also need specifies the timer output\nchannel {1,2}");

                if (Symbols.At32Tim9Channel.Raw == RuleValue.From("1"))
                {
                    At32Tim9Ch1out2 = this.Config<bool>("AT32_TIM9_CH1OUT")
                        .Prompt("TIM9 Channel 1 Output")
                        .Default(false)
                        .Help("Enables channel 1 output.");
                }

                if (Symbols.At32Tim9Channel.Raw == RuleValue.From("2"))
                {
                    At32Tim9Ch2out2 = this.Config<bool>("AT32_TIM9_CH2OUT")
                        .Prompt("TIM9 Channel 2 Output")
                        .Default(false)
                        .Help("Enables channel 2 output.");
                }

                At32Tim9Chmode = this.Config<int>("AT32_TIM9_CHMODE")
                    .Prompt("TIM9 Channel Mode")
                    .Default(6)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("11"), when: static () => Symbols.At32HaveIpTimersV2.Value)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("7"), when: static () => !Symbols.At32HaveIpTimersV2.Value)
                    .Help("Specifies the channel mode. See enum at32_pwm_chanmode_e in at32_pwm.h.");
            }
        }

        if (Symbols.At32Tim10.Value)
        {
            At32Tim10Pwm = this.Config<bool>("AT32_TIM10_PWM")
                .Prompt("TIM10 PWM")
                .Default(false)
                .Help("Reserve timer 10 for use by PWM\n\nTimer devices may be used for different purposes.  One special purpose is\nto generate modulated outputs for such things as motor control.  If AT32_TIM10\nis defined then THIS following may also be defined to indicate that\nthe timer is intended to be used for pulsed output modulation.");
            if (Symbols.At32Tim10Pwm.Value)
            {
                Symbols.At32Pwm.Value = true;
            }
        }

        if (At32Tim10Pwm.Value)
        {
            if (Symbols.At32PwmMultichan.Value)
            {
                At32Tim10Channel1 = this.Config<bool>("AT32_TIM10_CHANNEL1")
                    .Prompt("TIM10 Channel 1")
                    .Default(false)
                    .Help("Enables channel 1.");

                if (At32Tim10Channel1.Value)
                {
                    At32Tim10Ch1mode = this.Config<int>("AT32_TIM10_CH1MODE")
                        .Prompt("TIM10 Channel 1 Mode")
                        .Default(6)
                        .Range(static () => RuleValue.From("0"), static () => RuleValue.From("11"), when: static () => Symbols.At32HaveIpTimersV2.Value)
                        .Range(static () => RuleValue.From("0"), static () => RuleValue.From("7"), when: static () => !Symbols.At32HaveIpTimersV2.Value)
                        .Help("Specifies the channel mode. See enum at32_pwm_chanmode_e in at32_pwm.h.");

                    At32Tim10Ch1out = this.Config<bool>("AT32_TIM10_CH1OUT")
                        .Prompt("TIM10 Channel 1 Output")
                        .Default(false)
                        .Help("Enables channel 1 output.");
                }
            }

            if (!Symbols.At32PwmMultichan.Value)
            {
                At32Tim10Channel = this.Config<int>("AT32_TIM10_CHANNEL")
                    .Prompt("TIM10 PWM Output Channel")
                    .Default(1)
                    .Range(static () => RuleValue.From("1"), static () => RuleValue.From("1"))
                    .Help("If TIM10 is enabled for PWM usage, you also need specifies the timer output\nchannel {1}");

                if (Symbols.At32Tim10Channel.Raw == RuleValue.From("1"))
                {
                    At32Tim10Ch1out2 = this.Config<bool>("AT32_TIM10_CH1OUT")
                        .Prompt("TIM10 Channel 1 Output")
                        .Default(false)
                        .Help("Enables channel 1 output.");
                }

                At32Tim10Chmode = this.Config<int>("AT32_TIM10_CHMODE")
                    .Prompt("TIM10 Channel Mode")
                    .Default(6)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("11"), when: static () => Symbols.At32HaveIpTimersV2.Value)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("7"), when: static () => !Symbols.At32HaveIpTimersV2.Value)
                    .Help("Specifies the channel mode. See enum at32_pwm_chanmode_e in at32_pwm.h.");
            }
        }

        if (Symbols.At32Tim11.Value)
        {
            At32Tim11Pwm = this.Config<bool>("AT32_TIM11_PWM")
                .Prompt("TIM11 PWM")
                .Default(false)
                .Help("Reserve timer 11 for use by PWM\n\nTimer devices may be used for different purposes.  One special purpose is\nto generate modulated outputs for such things as motor control.  If AT32_TIM11\nis defined then THIS following may also be defined to indicate that\nthe timer is intended to be used for pulsed output modulation.");
            if (Symbols.At32Tim11Pwm.Value)
            {
                Symbols.At32Pwm.Value = true;
            }
        }

        if (At32Tim11Pwm.Value)
        {
            if (Symbols.At32PwmMultichan.Value)
            {
                At32Tim11Channel1 = this.Config<bool>("AT32_TIM11_CHANNEL1")
                    .Prompt("TIM11 Channel 1")
                    .Default(false)
                    .Help("Enables channel 1.");

                if (At32Tim11Channel1.Value)
                {
                    At32Tim11Ch1mode = this.Config<int>("AT32_TIM11_CH1MODE")
                        .Prompt("TIM11 Channel 1 Mode")
                        .Default(6)
                        .Range(static () => RuleValue.From("0"), static () => RuleValue.From("11"), when: static () => Symbols.At32HaveIpTimersV2.Value)
                        .Range(static () => RuleValue.From("0"), static () => RuleValue.From("7"), when: static () => !Symbols.At32HaveIpTimersV2.Value)
                        .Help("Specifies the channel mode. See enum at32_pwm_chanmode_e in at32_pwm.h.");

                    At32Tim11Ch1out = this.Config<bool>("AT32_TIM11_CH1OUT")
                        .Prompt("TIM11 Channel 1 Output")
                        .Default(false)
                        .Help("Enables channel 1 output.");
                }
            }

            if (!Symbols.At32PwmMultichan.Value)
            {
                At32Tim11Channel = this.Config<int>("AT32_TIM11_CHANNEL")
                    .Prompt("TIM11 PWM Output Channel")
                    .Default(1)
                    .Range(static () => RuleValue.From("1"), static () => RuleValue.From("1"))
                    .Help("If TIM11 is enabled for PWM usage, you also need specifies the timer output\nchannel {1}");

                if (Symbols.At32Tim11Channel.Raw == RuleValue.From("1"))
                {
                    At32Tim11Ch1out2 = this.Config<bool>("AT32_TIM11_CH1OUT")
                        .Prompt("TIM11 Channel 1 Output")
                        .Default(false)
                        .Help("Enables channel 1 output.");
                }

                At32Tim11Chmode = this.Config<int>("AT32_TIM11_CHMODE")
                    .Prompt("TIM11 Channel Mode")
                    .Default(6)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("11"), when: static () => Symbols.At32HaveIpTimersV2.Value)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("7"), when: static () => !Symbols.At32HaveIpTimersV2.Value)
                    .Help("Specifies the channel mode. See enum at32_pwm_chanmode_e in at32_pwm.h.");
            }
        }

        if (Symbols.At32Tim12.Value)
        {
            At32Tim12Pwm = this.Config<bool>("AT32_TIM12_PWM")
                .Prompt("TIM12 PWM")
                .Default(false)
                .Help("Reserve timer 12 for use by PWM\n\nTimer devices may be used for different purposes.  One special purpose is\nto generate modulated outputs for such things as motor control.  If AT32_TIM12\nis defined then THIS following may also be defined to indicate that\nthe timer is intended to be used for pulsed output modulation.");
            if (Symbols.At32Tim12Pwm.Value)
            {
                Symbols.At32Pwm.Value = true;
            }
        }

        if (At32Tim12Pwm.Value)
        {
            if (Symbols.At32PwmMultichan.Value)
            {
                At32Tim12Channel1 = this.Config<bool>("AT32_TIM12_CHANNEL1")
                    .Prompt("TIM12 Channel 1")
                    .Default(false)
                    .Help("Enables channel 1.");

                if (At32Tim12Channel1.Value)
                {
                    At32Tim12Ch1mode = this.Config<int>("AT32_TIM12_CH1MODE")
                        .Prompt("TIM12 Channel 1 Mode")
                        .Default(6)
                        .Range(static () => RuleValue.From("0"), static () => RuleValue.From("11"), when: static () => Symbols.At32HaveIpTimersV2.Value)
                        .Range(static () => RuleValue.From("0"), static () => RuleValue.From("7"), when: static () => !Symbols.At32HaveIpTimersV2.Value)
                        .Help("Specifies the channel mode. See enum at32_pwm_chanmode_e in at32_pwm.h.");

                    At32Tim12Ch1out = this.Config<bool>("AT32_TIM12_CH1OUT")
                        .Prompt("TIM12 Channel 1 Output")
                        .Default(false)
                        .Help("Enables channel 1 output.");
                }

                At32Tim12Channel2 = this.Config<bool>("AT32_TIM12_CHANNEL2")
                    .Prompt("TIM12 Channel 2")
                    .Default(false)
                    .Help("Enables channel 2.");

                if (At32Tim12Channel2.Value)
                {
                    At32Tim12Ch2mode = this.Config<int>("AT32_TIM12_CH2MODE")
                        .Prompt("TIM12 Channel 2 Mode")
                        .Default(6)
                        .Range(static () => RuleValue.From("0"), static () => RuleValue.From("11"), when: static () => Symbols.At32HaveIpTimersV2.Value)
                        .Range(static () => RuleValue.From("0"), static () => RuleValue.From("7"), when: static () => !Symbols.At32HaveIpTimersV2.Value)
                        .Help("Specifies the channel mode. See enum at32_pwm_chanmode_e in at32_pwm.h.");

                    At32Tim12Ch2out = this.Config<bool>("AT32_TIM12_CH2OUT")
                        .Prompt("TIM12 Channel 2 Output")
                        .Default(false)
                        .Help("Enables channel 2 output.");
                }
            }

            if (!Symbols.At32PwmMultichan.Value)
            {
                At32Tim12Channel = this.Config<int>("AT32_TIM12_CHANNEL")
                    .Prompt("TIM12 PWM Output Channel")
                    .Default(1)
                    .Range(static () => RuleValue.From("1"), static () => RuleValue.From("2"))
                    .Help("If TIM12 is enabled for PWM usage, you also need specifies the timer output\nchannel {1,2}");

                if (Symbols.At32Tim12Channel.Raw == RuleValue.From("1"))
                {
                    At32Tim12Ch1out2 = this.Config<bool>("AT32_TIM12_CH1OUT")
                        .Prompt("TIM12 Channel 1 Output")
                        .Default(false)
                        .Help("Enables channel 1 output.");
                }

                if (Symbols.At32Tim12Channel.Raw == RuleValue.From("2"))
                {
                    At32Tim12Ch2out2 = this.Config<bool>("AT32_TIM12_CH2OUT")
                        .Prompt("TIM12 Channel 2 Output")
                        .Default(false)
                        .Help("Enables channel 2 output.");
                }

                At32Tim12Chmode = this.Config<int>("AT32_TIM12_CHMODE")
                    .Prompt("TIM12 Channel Mode")
                    .Default(6)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("11"), when: static () => Symbols.At32HaveIpTimersV2.Value)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("7"), when: static () => !Symbols.At32HaveIpTimersV2.Value)
                    .Help("Specifies the channel mode. See enum at32_pwm_chanmode_e in at32_pwm.h.");
            }
        }

        if (Symbols.At32Tim13.Value)
        {
            At32Tim13Pwm = this.Config<bool>("AT32_TIM13_PWM")
                .Prompt("TIM13 PWM")
                .Default(false)
                .Help("Reserve timer 13 for use by PWM\n\nTimer devices may be used for different purposes.  One special purpose is\nto generate modulated outputs for such things as motor control.  If AT32_TIM13\nis defined then THIS following may also be defined to indicate that\nthe timer is intended to be used for pulsed output modulation.");
            if (Symbols.At32Tim13Pwm.Value)
            {
                Symbols.At32Pwm.Value = true;
            }
        }

        if (At32Tim13Pwm.Value)
        {
            if (Symbols.At32PwmMultichan.Value)
            {
                At32Tim13Channel1 = this.Config<bool>("AT32_TIM13_CHANNEL1")
                    .Prompt("TIM13 Channel 1")
                    .Default(false)
                    .Help("Enables channel 1.");

                if (At32Tim13Channel1.Value)
                {
                    At32Tim13Ch1mode = this.Config<int>("AT32_TIM13_CH1MODE")
                        .Prompt("TIM13 Channel 1 Mode")
                        .Default(6)
                        .Range(static () => RuleValue.From("0"), static () => RuleValue.From("11"), when: static () => Symbols.At32HaveIpTimersV2.Value)
                        .Range(static () => RuleValue.From("0"), static () => RuleValue.From("7"), when: static () => !Symbols.At32HaveIpTimersV2.Value)
                        .Help("Specifies the channel mode. See enum at32_pwm_chanmode_e in at32_pwm.h.");

                    At32Tim13Ch1out = this.Config<bool>("AT32_TIM13_CH1OUT")
                        .Prompt("TIM13 Channel 1 Output")
                        .Default(false)
                        .Help("Enables channel 1 output.");
                }
            }

            if (!Symbols.At32PwmMultichan.Value)
            {
                At32Tim13Channel = this.Config<int>("AT32_TIM13_CHANNEL")
                    .Prompt("TIM13 PWM Output Channel")
                    .Default(1)
                    .Range(static () => RuleValue.From("1"), static () => RuleValue.From("1"))
                    .Help("If TIM13 is enabled for PWM usage, you also need specifies the timer output\nchannel {1}");

                if (Symbols.At32Tim13Channel.Raw == RuleValue.From("1"))
                {
                    At32Tim13Ch1out2 = this.Config<bool>("AT32_TIM13_CH1OUT")
                        .Prompt("TIM13 Channel 1 Output")
                        .Default(false)
                        .Help("Enables channel 1 output.");
                }

                At32Tim13Chmode = this.Config<int>("AT32_TIM13_CHMODE")
                    .Prompt("TIM13 Channel Mode")
                    .Default(6)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("11"), when: static () => Symbols.At32HaveIpTimersV2.Value)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("7"), when: static () => !Symbols.At32HaveIpTimersV2.Value)
                    .Help("Specifies the channel mode. See enum at32_pwm_chanmode_e in at32_pwm.h.");
            }
        }

        if (Symbols.At32Tim14.Value)
        {
            At32Tim14Pwm = this.Config<bool>("AT32_TIM14_PWM")
                .Prompt("TIM14 PWM")
                .Default(false)
                .Help("Reserve timer 14 for use by PWM\n\nTimer devices may be used for different purposes.  One special purpose is\nto generate modulated outputs for such things as motor control.  If AT32_TIM14\nis defined then THIS following may also be defined to indicate that\nthe timer is intended to be used for pulsed output modulation.");
            if (Symbols.At32Tim14Pwm.Value)
            {
                Symbols.At32Pwm.Value = true;
            }
        }

        if (At32Tim14Pwm.Value)
        {
            if (Symbols.At32PwmMultichan.Value)
            {
                At32Tim14Channel1 = this.Config<bool>("AT32_TIM14_CHANNEL1")
                    .Prompt("TIM14 Channel 1")
                    .Default(false)
                    .Help("Enables channel 1.");

                if (At32Tim14Channel1.Value)
                {
                    At32Tim14Ch1mode = this.Config<int>("AT32_TIM14_CH1MODE")
                        .Prompt("TIM14 Channel 1 Mode")
                        .Default(6)
                        .Range(static () => RuleValue.From("0"), static () => RuleValue.From("11"), when: static () => Symbols.At32HaveIpTimersV2.Value)
                        .Range(static () => RuleValue.From("0"), static () => RuleValue.From("7"), when: static () => !Symbols.At32HaveIpTimersV2.Value)
                        .Help("Specifies the channel mode. See enum at32_pwm_chanmode_e in at32_pwm.h.");

                    At32Tim14Ch1out = this.Config<bool>("AT32_TIM14_CH1OUT")
                        .Prompt("TIM14 Channel 1 Output")
                        .Default(false)
                        .Help("Enables channel 1 output.");
                }
            }

            if (!Symbols.At32PwmMultichan.Value)
            {
                At32Tim14Channel = this.Config<int>("AT32_TIM14_CHANNEL")
                    .Prompt("TIM14 PWM Output Channel")
                    .Default(1)
                    .Range(static () => RuleValue.From("1"), static () => RuleValue.From("1"))
                    .Help("If TIM14 is enabled for PWM usage, you also need specifies the timer output\nchannel {1}");

                if (Symbols.At32Tim14Channel.Raw == RuleValue.From("1"))
                {
                    At32Tim14Ch1out2 = this.Config<bool>("AT32_TIM14_CH1OUT")
                        .Prompt("TIM14 Channel 1 Output")
                        .Default(false)
                        .Help("Enables channel 1 output.");
                }

                At32Tim14Chmode = this.Config<int>("AT32_TIM14_CHMODE")
                    .Prompt("TIM14 Channel Mode")
                    .Default(6)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("11"), when: static () => Symbols.At32HaveIpTimersV2.Value)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("7"), when: static () => !Symbols.At32HaveIpTimersV2.Value)
                    .Help("Specifies the channel mode. See enum at32_pwm_chanmode_e in at32_pwm.h.");
            }
        }

        if (Symbols.At32Tim15.Value)
        {
            At32Tim15Pwm = this.Config<bool>("AT32_TIM15_PWM")
                .Prompt("TIM15 PWM")
                .Default(false)
                .Help("Reserve timer 15 for use by PWM\n\nTimer devices may be used for different purposes.  One special purpose is\nto generate modulated outputs for such things as motor control.  If AT32_TIM15\nis defined then THIS following may also be defined to indicate that\nthe timer is intended to be used for pulsed output modulation.");
            if (Symbols.At32Tim15Pwm.Value)
            {
                Symbols.At32Pwm.Value = true;
            }
        }

        if (At32Tim15Pwm.Value)
        {
            At32Tim15Lock = this.Config<int>("AT32_TIM15_LOCK")
                .Prompt("TIM15 Lock Level Configuration")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("3"))
                .Help("Timer 15 lock level configuration");

            At32Tim15Tdts = this.Config<int>("AT32_TIM15_TDTS")
                .Prompt("TIM15 t_DTS Division")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("2"))
                .Help("Timer 15 dead-time and sampling clock (t_DTS) division");

            At32Tim15Deadtime = this.Config<int>("AT32_TIM15_DEADTIME")
                .Prompt("TIM15 Initial Dead-time")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("255"))
                .Help("Timer 15 initial dead-time");

            if (Symbols.At32PwmMultichan.Value)
            {
                At32Tim15Channel1 = this.Config<bool>("AT32_TIM15_CHANNEL1")
                    .Prompt("TIM15 Channel 1")
                    .Default(false)
                    .Help("Enables channel 1.");

                if (At32Tim15Channel1.Value)
                {
                    At32Tim15Ch1mode = this.Config<int>("AT32_TIM15_CH1MODE")
                        .Prompt("TIM15 Channel 1 Mode")
                        .Default(6)
                        .Range(static () => RuleValue.From("0"), static () => RuleValue.From("9"), when: static () => Symbols.At32HaveIpTimersV2.Value)
                        .Range(static () => RuleValue.From("0"), static () => RuleValue.From("7"), when: static () => !Symbols.At32HaveIpTimersV2.Value)
                        .Help("Specifies the channel mode. See enum at32_pwm_chanmode_e in at32_pwm.h.");

                    At32Tim15Ch1out = this.Config<bool>("AT32_TIM15_CH1OUT")
                        .Prompt("TIM15 Channel 1 Output")
                        .Default(false)
                        .Help("Enables channel 1 output.");

                    At32Tim15Ch1nout = this.Config<bool>("AT32_TIM15_CH1NOUT")
                        .Prompt("TIM15 Channel 1 Complementary Output")
                        .Default(false)
                        .Help("Enables channel 1 Complementary Output.");
                }

                At32Tim15Channel2 = this.Config<bool>("AT32_TIM15_CHANNEL2")
                    .Prompt("TIM15 Channel 2")
                    .Default(false)
                    .Help("Enables channel 2.");

                if (At32Tim15Channel2.Value)
                {
                    At32Tim15Ch2mode = this.Config<int>("AT32_TIM15_CH2MODE")
                        .Prompt("TIM15 Channel 2 Mode")
                        .Default(6)
                        .Range(static () => RuleValue.From("0"), static () => RuleValue.From("9"), when: static () => Symbols.At32HaveIpTimersV2.Value)
                        .Range(static () => RuleValue.From("0"), static () => RuleValue.From("7"), when: static () => !Symbols.At32HaveIpTimersV2.Value)
                        .Help("Specifies the channel mode. See enum at32_pwm_chanmode_e in at32_pwm.h.");

                    At32Tim15Ch2out = this.Config<bool>("AT32_TIM15_CH2OUT")
                        .Prompt("TIM15 Channel 2 Output")
                        .Default(false)
                        .Help("Enables channel 2 output.");
                }
            }

            if (!Symbols.At32PwmMultichan.Value)
            {
                At32Tim15Channel = this.Config<int>("AT32_TIM15_CHANNEL")
                    .Prompt("TIM15 PWM Output Channel")
                    .Default(1)
                    .Range(static () => RuleValue.From("1"), static () => RuleValue.From("2"))
                    .Help("If TIM15 is enabled for PWM usage, you also need specifies the timer output\nchannel {1,2}");

                if (Symbols.At32Tim15Channel.Raw == RuleValue.From("1"))
                {
                    At32Tim15Ch1out2 = this.Config<bool>("AT32_TIM15_CH1OUT")
                        .Prompt("TIM15 Channel 1 Output")
                        .Default(false)
                        .Help("Enables channel 1 output.");

                    At32Tim15Ch1nout2 = this.Config<bool>("AT32_TIM15_CH1NOUT")
                        .Prompt("TIM15 Channel 1 Complementary Output")
                        .Default(false)
                        .Help("Enables channel 1 Complementary Output.");
                }

                if (Symbols.At32Tim15Channel.Raw == RuleValue.From("2"))
                {
                    At32Tim15Ch2out2 = this.Config<bool>("AT32_TIM15_CH2OUT")
                        .Prompt("TIM15 Channel 2 Output")
                        .Default(false)
                        .Help("Enables channel 2 output.");

                    At32Tim15Ch2nout = this.Config<bool>("AT32_TIM15_CH2NOUT")
                        .Prompt("TIM15 Channel 2 Complementary Output")
                        .Default(false)
                        .Help("Enables channel 2 Complementary Output.");
                }

                At32Tim15Chmode = this.Config<int>("AT32_TIM15_CHMODE")
                    .Prompt("TIM15 Channel Mode")
                    .Default(6)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("9"), when: static () => Symbols.At32HaveIpTimersV2.Value)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("7"), when: static () => !Symbols.At32HaveIpTimersV2.Value)
                    .Help("Specifies the channel mode. See enum at32_pwm_chanmode_e in at32_pwm.h.");
            }
        }

        if (Symbols.At32Tim16.Value)
        {
            At32Tim16Pwm = this.Config<bool>("AT32_TIM16_PWM")
                .Prompt("TIM16 PWM")
                .Default(false)
                .Help("Reserve timer 16 for use by PWM\n\nTimer devices may be used for different purposes.  One special purpose is\nto generate modulated outputs for such things as motor control.  If AT32_TIM16\nis defined then THIS following may also be defined to indicate that\nthe timer is intended to be used for pulsed output modulation.");
            if (Symbols.At32Tim16Pwm.Value)
            {
                Symbols.At32Pwm.Value = true;
            }
        }

        if (At32Tim16Pwm.Value)
        {
            At32Tim16Lock = this.Config<int>("AT32_TIM16_LOCK")
                .Prompt("TIM16 Lock Level Configuration")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("3"))
                .Help("Timer 16 lock level configuration");

            At32Tim16Tdts = this.Config<int>("AT32_TIM16_TDTS")
                .Prompt("TIM16 t_DTS division")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("2"))
                .Help("Timer 16 dead-time and sampling clock (t_DTS) division");

            At32Tim16Deadtime = this.Config<int>("AT32_TIM16_DEADTIME")
                .Prompt("TIM16 Initial Dead-time")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("255"))
                .Help("Timer 16 initial dead-time");

            if (Symbols.At32PwmMultichan.Value)
            {
                At32Tim16Channel1 = this.Config<bool>("AT32_TIM16_CHANNEL1")
                    .Prompt("TIM16 Channel 1")
                    .Default(false)
                    .Help("Enables channel 1.");

                if (At32Tim16Channel1.Value)
                {
                    At32Tim16Ch1mode = this.Config<int>("AT32_TIM16_CH1MODE")
                        .Prompt("TIM16 Channel 1 Mode")
                        .Default(6)
                        .Range(static () => RuleValue.From("0"), static () => RuleValue.From("7"))
                        .Help("Specifies the channel mode. See enum at32_pwm_chanmode_e in at32_pwm.h.");

                    At32Tim16Ch1out = this.Config<bool>("AT32_TIM16_CH1OUT")
                        .Prompt("TIM16 Channel 1 Output")
                        .Default(false)
                        .Help("Enables channel 1 output.");
                }
            }

            if (!Symbols.At32PwmMultichan.Value)
            {
                At32Tim16Channel = this.Config<int>("AT32_TIM16_CHANNEL")
                    .Prompt("TIM16 PWM Output Channel")
                    .Default(1)
                    .Range(static () => RuleValue.From("1"), static () => RuleValue.From("1"))
                    .Help("If TIM16 is enabled for PWM usage, you also need specifies the timer output\nchannel {1}");

                if (Symbols.At32Tim16Channel.Raw == RuleValue.From("1"))
                {
                    At32Tim16Ch1out2 = this.Config<bool>("AT32_TIM16_CH1OUT")
                        .Prompt("TIM16 Channel 1 Output")
                        .Default(false)
                        .Help("Enables channel 1 output.");
                }

                At32Tim16Chmode = this.Config<int>("AT32_TIM16_CHMODE")
                    .Prompt("TIM16 Channel Mode")
                    .Default(6)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("7"))
                    .Help("Specifies the channel mode. See enum at32_pwm_chanmode_e in at32_pwm.h.");
            }
        }

        if (Symbols.At32Tim17.Value)
        {
            At32Tim17Pwm = this.Config<bool>("AT32_TIM17_PWM")
                .Prompt("TIM17 PWM")
                .Default(false)
                .Help("Reserve timer 17 for use by PWM\n\nTimer devices may be used for different purposes.  One special purpose is\nto generate modulated outputs for such things as motor control.  If AT32_TIM17\nis defined then THIS following may also be defined to indicate that\nthe timer is intended to be used for pulsed output modulation.");
            if (Symbols.At32Tim17Pwm.Value)
            {
                Symbols.At32Pwm.Value = true;
            }
        }

        if (At32Tim17Pwm.Value)
        {
            At32Tim17Lock = this.Config<int>("AT32_TIM17_LOCK")
                .Prompt("TIM17 Lock Level Configuration")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("3"))
                .Help("Timer 17 lock level configuration");

            At32Tim17Tdts = this.Config<int>("AT32_TIM17_TDTS")
                .Prompt("TIM17 t_DTS Division")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("2"))
                .Help("Timer 17 dead-time and sampling clock (t_DTS) division");

            At32Tim17Deadtime = this.Config<int>("AT32_TIM17_DEADTIME")
                .Prompt("TIM17 Initial Dead-time")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("255"))
                .Help("Timer 17 initial dead-time");

            if (Symbols.At32PwmMultichan.Value)
            {
                At32Tim17Channel1 = this.Config<bool>("AT32_TIM17_CHANNEL1")
                    .Prompt("TIM17 Channel 1")
                    .Default(false)
                    .Help("Enables channel 1.");

                if (At32Tim17Channel1.Value)
                {
                    At32Tim17Ch1mode = this.Config<int>("AT32_TIM17_CH1MODE")
                        .Prompt("TIM17 Channel 1 Mode")
                        .Default(6)
                        .Range(static () => RuleValue.From("0"), static () => RuleValue.From("7"))
                        .Help("Specifies the channel mode. See enum at32_pwm_chanmode_e in at32_pwm.h.");

                    At32Tim17Ch1out = this.Config<bool>("AT32_TIM17_CH1OUT")
                        .Prompt("TIM17 Channel 1 Output")
                        .Default(false)
                        .Help("Enables channel 1 output.");
                }
            }

            if (!Symbols.At32PwmMultichan.Value)
            {
                At32Tim17Channel = this.Config<int>("AT32_TIM17_CHANNEL")
                    .Prompt("TIM17 PWM Output Channel")
                    .Default(1)
                    .Range(static () => RuleValue.From("1"), static () => RuleValue.From("1"))
                    .Help("If TIM17 is enabled for PWM usage, you also need specifies the timer output\nchannel {1}");

                if (Symbols.At32Tim17Channel.Raw == RuleValue.From("1"))
                {
                    At32Tim17Ch1out2 = this.Config<bool>("AT32_TIM17_CH1OUT")
                        .Prompt("TIM17 Channel 1 Output")
                        .Default(false)
                        .Help("Enables channel 1 output.");
                }

                At32Tim17Chmode = this.Config<int>("AT32_TIM17_CHMODE")
                    .Prompt("TIM17 Channel Mode")
                    .Default(6)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("7"))
                    .Help("Specifies the channel mode. See enum at32_pwm_chanmode_e in at32_pwm.h.");
            }
        }

        if (Symbols.At32Tim20.Value)
        {
            At32Tim20Pwm = this.Config<bool>("AT32_TIM20_PWM")
                .Prompt("TIM20 PWM")
                .Default(false)
                .Help("Reserve timer 20 for use by PWM\n\nTimer devices may be used for different purposes.  One special purpose is\nto generate modulated outputs for such things as motor control.  If AT32_TIM20\nis defined then THIS following may also be defined to indicate that\nthe timer is intended to be used for pulsed output modulation.");
            if (Symbols.At32Tim20Pwm.Value)
            {
                Symbols.At32Pwm.Value = true;
            }
        }

        if (At32Tim20Pwm.Value)
        {
            At32Tim20Mode = this.Config<int>("AT32_TIM20_MODE")
                .Prompt("TIM20 Mode")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("4"))
                .Help("Specifies the timer mode.");

            At32Tim20Lock = this.Config<int>("AT32_TIM20_LOCK")
                .Prompt("TIM20 Lock Level Configuration")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("3"))
                .Help("Timer 1 lock level configuration");

            At32Tim20Tdts = this.Config<int>("AT32_TIM20_TDTS")
                .Prompt("TIM20 t_DTS Division")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("2"))
                .Help("Timer 1 dead-time and sampling clock (t_DTS) division");

            At32Tim20Deadtime = this.Config<int>("AT32_TIM20_DEADTIME")
                .Prompt("TIM20 Initial Dead-time")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("255"))
                .Help("Timer 1 initial dead-time");

            if (Symbols.At32PwmMultichan.Value)
            {
                At32Tim20Channel1 = this.Config<bool>("AT32_TIM20_CHANNEL1")
                    .Prompt("TIM20 Channel 1")
                    .Default(false)
                    .Help("Enables channel 1.");

                if (At32Tim20Channel1.Value)
                {
                    At32Tim20Ch1mode = this.Config<int>("AT32_TIM20_CH1MODE")
                        .Prompt("TIM20 Channel 1 Mode")
                        .Default(6)
                        .Range(static () => RuleValue.From("0"), static () => RuleValue.From("11"), when: static () => Symbols.At32HaveIpTimersV2.Value)
                        .Range(static () => RuleValue.From("0"), static () => RuleValue.From("7"), when: static () => !Symbols.At32HaveIpTimersV2.Value)
                        .Help("Specifies the channel mode. See enum at32_pwm_chanmode_e in at32_pwm.h.");

                    At32Tim20Ch1out = this.Config<bool>("AT32_TIM20_CH1OUT")
                        .Prompt("TIM20 Channel 1 Output")
                        .Default(false)
                        .Help("Enables channel 1 output.");

                    At32Tim20Ch1nout = this.Config<bool>("AT32_TIM20_CH1NOUT")
                        .Prompt("TIM20 Channel 1 Complementary Output")
                        .Default(false)
                        .Help("Enables channel 1 Complementary Output.");
                }

                At32Tim20Channel2 = this.Config<bool>("AT32_TIM20_CHANNEL2")
                    .Prompt("TIM20 Channel 2")
                    .Default(false)
                    .Help("Enables channel 2.");

                if (At32Tim20Channel2.Value)
                {
                    At32Tim20Ch2mode = this.Config<int>("AT32_TIM20_CH2MODE")
                        .Prompt("TIM20 Channel 2 Mode")
                        .Default(6)
                        .Range(static () => RuleValue.From("0"), static () => RuleValue.From("11"), when: static () => Symbols.At32HaveIpTimersV2.Value)
                        .Range(static () => RuleValue.From("0"), static () => RuleValue.From("7"), when: static () => !Symbols.At32HaveIpTimersV2.Value)
                        .Help("Specifies the channel mode. See enum at32_pwm_chanmode_e in at32_pwm.h.");

                    At32Tim20Ch2out = this.Config<bool>("AT32_TIM20_CH2OUT")
                        .Prompt("TIM20 Channel 2 Output")
                        .Default(false)
                        .Help("Enables channel 2 output.");

                    At32Tim20Ch2nout = this.Config<bool>("AT32_TIM20_CH2NOUT")
                        .Prompt("TIM20 Channel 2 Complementary Output")
                        .Default(false)
                        .Help("Enables channel 2 Complementary Output.");
                }

                At32Tim20Channel3 = this.Config<bool>("AT32_TIM20_CHANNEL3")
                    .Prompt("TIM20 Channel 3")
                    .Default(false)
                    .Help("Enables channel 3.");

                if (At32Tim20Channel3.Value)
                {
                    At32Tim20Ch3mode = this.Config<int>("AT32_TIM20_CH3MODE")
                        .Prompt("TIM20 Channel 3 Mode")
                        .Default(6)
                        .Range(static () => RuleValue.From("0"), static () => RuleValue.From("11"), when: static () => Symbols.At32HaveIpTimersV2.Value)
                        .Range(static () => RuleValue.From("0"), static () => RuleValue.From("7"), when: static () => !Symbols.At32HaveIpTimersV2.Value)
                        .Help("Specifies the channel mode. See enum at32_pwm_chanmode_e in at32_pwm.h.");

                    At32Tim20Ch3out = this.Config<bool>("AT32_TIM20_CH3OUT")
                        .Prompt("TIM20 Channel 3 Output")
                        .Default(false)
                        .Help("Enables channel 3 output.");

                    At32Tim20Ch3nout = this.Config<bool>("AT32_TIM20_CH3NOUT")
                        .Prompt("TIM20 Channel 3 Complementary Output")
                        .Default(false)
                        .Help("Enables channel 3 Complementary Output.");
                }

                At32Tim20Channel4 = this.Config<bool>("AT32_TIM20_CHANNEL4")
                    .Prompt("TIM20 Channel 4")
                    .Default(false)
                    .Help("Enables channel 4.");

                if (At32Tim20Channel4.Value)
                {
                    At32Tim20Ch4mode = this.Config<int>("AT32_TIM20_CH4MODE")
                        .Prompt("TIM20 Channel 4 Mode")
                        .Default(6)
                        .Range(static () => RuleValue.From("0"), static () => RuleValue.From("11"), when: static () => Symbols.At32HaveIpTimersV2.Value)
                        .Range(static () => RuleValue.From("0"), static () => RuleValue.From("7"), when: static () => !Symbols.At32HaveIpTimersV2.Value)
                        .Help("Specifies the channel mode. See enum at32_pwm_chanmode_e in at32_pwm.h.");

                    At32Tim20Ch4out = this.Config<bool>("AT32_TIM20_CH4OUT")
                        .Prompt("TIM20 Channel 4 Output")
                        .Default(false)
                        .Help("Enables channel 4 output.");
                }

                if (Symbols.At32HaveIpTimersV2.Value)
                {
                    At32Tim20Channel5 = this.Config<bool>("AT32_TIM20_CHANNEL5")
                        .Prompt("TIM20 Channel 5 (internal)")
                        .Default(false)
                        .Help("Enables channel 5 (not available externally)");
                }

                if (At32Tim20Channel5.Value)
                {
                    At32Tim20Ch5mode = this.Config<int>("AT32_TIM20_CH5MODE")
                        .Prompt("TIM20 Channel 5 Mode")
                        .Default(6)
                        .Range(static () => RuleValue.From("0"), static () => RuleValue.From("11"))
                        .Help("Specifies the channel mode. See enum at32_pwm_chanmode_e in at32_pwm.h.");

                    At32Tim20Ch5out = this.Config<bool>("AT32_TIM20_CH5OUT")
                        .Prompt("TIM20 Channel 5 Output")
                        .Default(false)
                        .Help("Enables channel 5 output.");
                }

                if (Symbols.At32HaveIpTimersV2.Value)
                {
                    At32Tim20Channel6 = this.Config<bool>("AT32_TIM20_CHANNEL6")
                        .Prompt("TIM20 Channel 6 (internal)")
                        .Default(false)
                        .Help("Enables channel 6 (not available externally)");
                }

                if (At32Tim20Channel6.Value)
                {
                    At32Tim20Ch6mode = this.Config<int>("AT32_TIM20_CH6MODE")
                        .Prompt("TIM20 Channel 6 Mode")
                        .Default(6)
                        .Range(static () => RuleValue.From("0"), static () => RuleValue.From("11"))
                        .Help("Specifies the channel mode. See enum at32_pwm_chanmode_e in at32_pwm.h.");

                    At32Tim20Ch6out = this.Config<bool>("AT32_TIM20_CH6OUT")
                        .Prompt("TIM20 Channel 6 Output")
                        .Default(false)
                        .Help("Enables channel 6 output.");
                }
            }

            if (!Symbols.At32PwmMultichan.Value)
            {
                At32Tim20Channel = this.Config<int>("AT32_TIM20_CHANNEL")
                    .Prompt("TIM20 PWM Output Channel")
                    .Default(1)
                    .Range(static () => RuleValue.From("1"), static () => RuleValue.From("4"))
                    .Help("If TIM20 is enabled for PWM usage, you also need specifies the timer output\nchannel {1,..,4}");

                if (Symbols.At32Tim20Channel.Raw == RuleValue.From("1"))
                {
                    At32Tim20Ch1out2 = this.Config<bool>("AT32_TIM20_CH1OUT")
                        .Prompt("TIM20 Channel 1 Output")
                        .Default(false)
                        .Help("Enables channel 1 output.");

                    At32Tim20Ch1nout2 = this.Config<bool>("AT32_TIM20_CH1NOUT")
                        .Prompt("TIM20 Channel 1 Complementary Output")
                        .Default(false)
                        .Help("Enables channel 1 Complementary Output.");
                }

                if (Symbols.At32Tim20Channel.Raw == RuleValue.From("2"))
                {
                    At32Tim20Ch2out2 = this.Config<bool>("AT32_TIM20_CH2OUT")
                        .Prompt("TIM20 Channel 2 Output")
                        .Default(false)
                        .Help("Enables channel 2 output.");

                    At32Tim20Ch2nout2 = this.Config<bool>("AT32_TIM20_CH2NOUT")
                        .Prompt("TIM20 Channel 2 Complementary Output")
                        .Default(false)
                        .Help("Enables channel 2 Complementary Output.");
                }

                if (Symbols.At32Tim20Channel.Raw == RuleValue.From("3"))
                {
                    At32Tim20Ch3out2 = this.Config<bool>("AT32_TIM20_CH3OUT")
                        .Prompt("TIM20 Channel 3 Output")
                        .Default(false)
                        .Help("Enables channel 3 output.");

                    At32Tim20Ch3nout2 = this.Config<bool>("AT32_TIM20_CH3NOUT")
                        .Prompt("TIM20 Channel 3 Complementary Output")
                        .Default(false)
                        .Help("Enables channel 3 Complementary Output.");
                }

                if (Symbols.At32Tim20Channel.Raw == RuleValue.From("4"))
                {
                    At32Tim20Ch4out2 = this.Config<bool>("AT32_TIM20_CH4OUT")
                        .Prompt("TIM20 Channel 4 Output")
                        .Default(false)
                        .Help("Enables channel 4 output.");
                }

                At32Tim20Chmode = this.Config<int>("AT32_TIM20_CHMODE")
                    .Prompt("TIM20 Channel Mode")
                    .Default(6)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("11"), when: static () => Symbols.At32HaveIpTimersV2.Value)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("7"), when: static () => !Symbols.At32HaveIpTimersV2.Value)
                    .Help("Specifies the channel mode. See enum at32_pwm_chanmode_e in at32_pwm.h.");
            }
        }

        if (Symbols.At32Pwm.Value)
        {
            At32PwmMultichan = this.Config<bool>("AT32_PWM_MULTICHAN")
                .Prompt("PWM Multiple Output Channels")
                .Default(false)
                .Help("Specifies that the PWM driver supports multiple output\nchannels per timer.");
        }

        if (Symbols.At32Pwm.Value)
        {
            At32PwmTrgo = this.Config<bool>("AT32_PWM_TRGO")
                .Prompt("TIM PWM TRGO support")
                .Default(false)
                .Help("Enable TRGO support for PWM driver");
        }

        At32Pulsecount = this.Config<bool>("AT32_PULSECOUNT")
            .Default(false);
        if (Symbols.At32Pulsecount.Value)
        {
            Symbols.ArchHavePulsecount.Value = true;
            Symbols.Pulsecount.Value = true;
        }

        if (Symbols.At32Tim1.Value)
        {
            At32Tim1Pulsecount = this.Config<bool>("AT32_TIM1_PULSECOUNT")
                .Prompt("TIM1 pulse count")
                .Default(false)
                .Help("Reserve timer 1 for pulse count output.");
            if (Symbols.At32Tim1Pulsecount.Value)
            {
                Symbols.At32Pulsecount.Value = true;
            }
        }

        if (At32Tim1Pulsecount.Value)
        {
            At32Tim1PulsecountTdts = this.Config<int>("AT32_TIM1_PULSECOUNT_TDTS")
                .Prompt("TIM1 pulse count clock division")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("2"));

            At32Tim1PulsecountChannel = this.Config<int>("AT32_TIM1_PULSECOUNT_CHANNEL")
                .Prompt("TIM1 pulse count channel")
                .Default(1)
                .Range(static () => RuleValue.From("1"), static () => RuleValue.From("4"))
                .Help("Specifies the timer channel {1,..,4}.");

            At32Tim1PulsecountPol = this.Config<int>("AT32_TIM1_PULSECOUNT_POL")
                .Prompt("TIM1 pulse count output polarity")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"));

            At32Tim1PulsecountIdle = this.Config<int>("AT32_TIM1_PULSECOUNT_IDLE")
                .Prompt("TIM1 pulse count idle state")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"));
        }

        if (Symbols.At32Tim8.Value)
        {
            At32Tim8Pulsecount = this.Config<bool>("AT32_TIM8_PULSECOUNT")
                .Prompt("TIM8 pulse count")
                .Default(false)
                .Help("Reserve timer 8 for pulse count output.");
            if (Symbols.At32Tim8Pulsecount.Value)
            {
                Symbols.At32Pulsecount.Value = true;
            }
        }

        if (At32Tim8Pulsecount.Value)
        {
            At32Tim8PulsecountTdts = this.Config<int>("AT32_TIM8_PULSECOUNT_TDTS")
                .Prompt("TIM8 pulse count clock division")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("2"));

            At32Tim8PulsecountChannel = this.Config<int>("AT32_TIM8_PULSECOUNT_CHANNEL")
                .Prompt("TIM8 pulse count channel")
                .Default(1)
                .Range(static () => RuleValue.From("1"), static () => RuleValue.From("4"))
                .Help("Specifies the timer channel {1,..,4}.");

            At32Tim8PulsecountPol = this.Config<int>("AT32_TIM8_PULSECOUNT_POL")
                .Prompt("TIM8 pulse count output polarity")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"));

            At32Tim8PulsecountIdle = this.Config<int>("AT32_TIM8_PULSECOUNT_IDLE")
                .Prompt("TIM8 pulse count idle state")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"));
        }

        if (Symbols.At32Tim20.Value)
        {
            At32Tim20Pulsecount = this.Config<bool>("AT32_TIM20_PULSECOUNT")
                .Prompt("TIM20 pulse count")
                .Default(false)
                .Help("Reserve timer 20 for pulse count output.");
            if (Symbols.At32Tim20Pulsecount.Value)
            {
                Symbols.At32Pulsecount.Value = true;
            }
        }

        if (At32Tim20Pulsecount.Value)
        {
            At32Tim20PulsecountTdts = this.Config<int>("AT32_TIM20_PULSECOUNT_TDTS")
                .Prompt("TIM20 pulse count clock division")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("2"));

            At32Tim20PulsecountChannel = this.Config<int>("AT32_TIM20_PULSECOUNT_CHANNEL")
                .Prompt("TIM20 pulse count channel")
                .Default(1)
                .Range(static () => RuleValue.From("1"), static () => RuleValue.From("4"))
                .Help("Specifies the timer channel {1,..,4}.");

            At32Tim20PulsecountPol = this.Config<int>("AT32_TIM20_PULSECOUNT_POL")
                .Prompt("TIM20 pulse count output polarity")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"));

            At32Tim20PulsecountIdle = this.Config<int>("AT32_TIM20_PULSECOUNT_IDLE")
                .Prompt("TIM20 pulse count idle state")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"));
        }

        if (Symbols.At32Tim1.Value && Symbols.At32Adc.Value)
        {
            At32Tim1Adc = this.Config<bool>("AT32_TIM1_ADC")
                .Prompt("TIM1 ADC")
                .Default(false)
                .Help("Reserve timer 1 for use by ADC\n\nTimer devices may be used for different purposes.  If AT32_TIM1 is\ndefined then the following may also be defined to indicate that the\ntimer is intended to be used for ADC conversion. Note that ADC usage\nrequires two definition:  Not only do you have to assign the timer\nfor used by the ADC, but then you also have to configure which ADC\nchannel it is assigned to.");
        }

        if (At32Tim1Adc.Value)
        {
            SelectedSelectTim1AdcChannel = this.Choice<SelectTim1AdcChannel>(choice =>
            {
                choice.Prompt("Select TIM1 ADC channel");
                choice.Default(SelectTim1AdcChannel.Adc1);

                if (Symbols.At32Adc1.Value)
                {
                    choice.Option(SelectTim1AdcChannel.Adc1, "AT32_TIM1_ADC1", "TIM1 ADC channel 1")
                        .Help("Reserve TIM1 to trigger ADC1");
                    if (choice.Is(SelectTim1AdcChannel.Adc1))
                    {
                        Symbols.At32HaveAdc1Timer.Value = true;
                    }
                }

                if (Symbols.At32Adc2.Value)
                {
                    choice.Option(SelectTim1AdcChannel.Adc2, "AT32_TIM1_ADC2", "TIM1 ADC channel 2")
                        .Help("Reserve TIM1 to trigger ADC2");
                    if (choice.Is(SelectTim1AdcChannel.Adc2))
                    {
                        Symbols.At32HaveAdc2Timer.Value = true;
                    }
                }

                if (Symbols.At32Adc3.Value)
                {
                    choice.Option(SelectTim1AdcChannel.Adc3, "AT32_TIM1_ADC3", "TIM1 ADC channel 3")
                        .Help("Reserve TIM1 to trigger ADC3");
                    if (choice.Is(SelectTim1AdcChannel.Adc3))
                    {
                        Symbols.At32HaveAdc3Timer.Value = true;
                    }
                }
            });
        }

        if (Symbols.At32Tim2.Value && Symbols.At32Adc.Value)
        {
            At32Tim2Adc = this.Config<bool>("AT32_TIM2_ADC")
                .Prompt("TIM2 ADC")
                .Default(false)
                .Help("Reserve timer 1 for use by ADC\n\nTimer devices may be used for different purposes.  If AT32_TIM2 is\ndefined then the following may also be defined to indicate that the\ntimer is intended to be used for ADC conversion. Note that ADC usage\nrequires two definition:  Not only do you have to assign the timer\nfor used by the ADC, but then you also have to configure which ADC\nchannel it is assigned to.");
        }

        if (At32Tim2Adc.Value)
        {
            SelectedSelectTim2AdcChannel = this.Choice<SelectTim2AdcChannel>(choice =>
            {
                choice.Prompt("Select TIM2 ADC channel");
                choice.Default(SelectTim2AdcChannel.Adc1);

                if (Symbols.At32Adc1.Value)
                {
                    choice.Option(SelectTim2AdcChannel.Adc1, "AT32_TIM2_ADC1", "TIM2 ADC channel 1")
                        .Help("Reserve TIM2 to trigger ADC1");
                    if (choice.Is(SelectTim2AdcChannel.Adc1))
                    {
                        Symbols.At32HaveAdc1Timer.Value = true;
                    }
                }

                if (Symbols.At32Adc2.Value)
                {
                    choice.Option(SelectTim2AdcChannel.Adc2, "AT32_TIM2_ADC2", "TIM2 ADC channel 2")
                        .Help("Reserve TIM2 to trigger ADC2");
                    if (choice.Is(SelectTim2AdcChannel.Adc2))
                    {
                        Symbols.At32HaveAdc2Timer.Value = true;
                    }
                }

                if (Symbols.At32Adc3.Value)
                {
                    choice.Option(SelectTim2AdcChannel.Adc3, "AT32_TIM2_ADC3", "TIM2 ADC channel 3")
                        .Help("Reserve TIM2 to trigger ADC3");
                    if (choice.Is(SelectTim2AdcChannel.Adc3))
                    {
                        Symbols.At32HaveAdc3Timer.Value = true;
                    }
                }
            });
        }

        if (Symbols.At32Tim3.Value && Symbols.At32Adc.Value)
        {
            At32Tim3Adc = this.Config<bool>("AT32_TIM3_ADC")
                .Prompt("TIM3 ADC")
                .Default(false)
                .Help("Reserve timer 1 for use by ADC\n\nTimer devices may be used for different purposes.  If AT32_TIM3 is\ndefined then the following may also be defined to indicate that the\ntimer is intended to be used for ADC conversion. Note that ADC usage\nrequires two definition:  Not only do you have to assign the timer\nfor used by the ADC, but then you also have to configure which ADC\nchannel it is assigned to.");
        }

        if (At32Tim3Adc.Value)
        {
            SelectedSelectTim3AdcChannel = this.Choice<SelectTim3AdcChannel>(choice =>
            {
                choice.Prompt("Select TIM3 ADC channel");
                choice.Default(SelectTim3AdcChannel.Adc1);

                if (Symbols.At32Adc1.Value)
                {
                    choice.Option(SelectTim3AdcChannel.Adc1, "AT32_TIM3_ADC1", "TIM3 ADC channel 1")
                        .Help("Reserve TIM3 to trigger ADC1");
                    if (choice.Is(SelectTim3AdcChannel.Adc1))
                    {
                        Symbols.At32HaveAdc1Timer.Value = true;
                    }
                }

                if (Symbols.At32Adc2.Value)
                {
                    choice.Option(SelectTim3AdcChannel.Adc2, "AT32_TIM3_ADC2", "TIM3 ADC channel 2")
                        .Help("Reserve TIM3 to trigger ADC2");
                    if (choice.Is(SelectTim3AdcChannel.Adc2))
                    {
                        Symbols.At32HaveAdc2Timer.Value = true;
                    }
                }

                if (Symbols.At32Adc3.Value)
                {
                    choice.Option(SelectTim3AdcChannel.Adc3, "AT32_TIM3_ADC3", "TIM3 ADC channel 3")
                        .Help("Reserve TIM3 to trigger ADC3");
                    if (choice.Is(SelectTim3AdcChannel.Adc3))
                    {
                        Symbols.At32HaveAdc3Timer.Value = true;
                    }
                }
            });
        }

        if (Symbols.At32Tim4.Value && Symbols.At32Adc.Value)
        {
            At32Tim4Adc = this.Config<bool>("AT32_TIM4_ADC")
                .Prompt("TIM4 ADC")
                .Default(false)
                .Help("Reserve timer 1 for use by ADC\n\nTimer devices may be used for different purposes.  If AT32_TIM4 is\ndefined then the following may also be defined to indicate that the\ntimer is intended to be used for ADC conversion. Note that ADC usage\nrequires two definition:  Not only do you have to assign the timer\nfor used by the ADC, but then you also have to configure which ADC\nchannel it is assigned to.");
        }

        if (At32Tim4Adc.Value)
        {
            SelectedSelectTim4AdcChannel = this.Choice<SelectTim4AdcChannel>(choice =>
            {
                choice.Prompt("Select TIM4 ADC channel");
                choice.Default(SelectTim4AdcChannel.Adc1);

                if (Symbols.At32Adc1.Value)
                {
                    choice.Option(SelectTim4AdcChannel.Adc1, "AT32_TIM4_ADC1", "TIM4 ADC channel 1")
                        .Help("Reserve TIM4 to trigger ADC1");
                    if (choice.Is(SelectTim4AdcChannel.Adc1))
                    {
                        Symbols.At32HaveAdc1Timer.Value = true;
                    }
                }

                if (Symbols.At32Adc2.Value)
                {
                    choice.Option(SelectTim4AdcChannel.Adc2, "AT32_TIM4_ADC2", "TIM4 ADC channel 2")
                        .Help("Reserve TIM4 to trigger ADC2");
                    if (choice.Is(SelectTim4AdcChannel.Adc2))
                    {
                        Symbols.At32HaveAdc2Timer.Value = true;
                    }
                }

                if (Symbols.At32Adc3.Value)
                {
                    choice.Option(SelectTim4AdcChannel.Adc3, "AT32_TIM4_ADC3", "TIM4 ADC channel 3")
                        .Help("Reserve TIM4 to trigger ADC3");
                    if (choice.Is(SelectTim4AdcChannel.Adc3))
                    {
                        Symbols.At32HaveAdc3Timer.Value = true;
                    }
                }
            });
        }

        if (Symbols.At32Tim5.Value && Symbols.At32Adc.Value)
        {
            At32Tim5Adc = this.Config<bool>("AT32_TIM5_ADC")
                .Prompt("TIM5 ADC")
                .Default(false)
                .Help("Reserve timer 1 for use by ADC\n\nTimer devices may be used for different purposes.  If AT32_TIM5 is\ndefined then the following may also be defined to indicate that the\ntimer is intended to be used for ADC conversion. Note that ADC usage\nrequires two definition:  Not only do you have to assign the timer\nfor used by the ADC, but then you also have to configure which ADC\nchannel it is assigned to.");
        }

        if (At32Tim5Adc.Value)
        {
            SelectedSelectTim5AdcChannel = this.Choice<SelectTim5AdcChannel>(choice =>
            {
                choice.Prompt("Select TIM5 ADC channel");
                choice.Default(SelectTim5AdcChannel.Adc1);

                if (Symbols.At32Adc1.Value)
                {
                    choice.Option(SelectTim5AdcChannel.Adc1, "AT32_TIM5_ADC1", "TIM5 ADC channel 1")
                        .Help("Reserve TIM5 to trigger ADC1");
                    if (choice.Is(SelectTim5AdcChannel.Adc1))
                    {
                        Symbols.At32HaveAdc1Timer.Value = true;
                    }
                }

                if (Symbols.At32Adc2.Value)
                {
                    choice.Option(SelectTim5AdcChannel.Adc2, "AT32_TIM5_ADC2", "TIM5 ADC channel 2")
                        .Help("Reserve TIM5 to trigger ADC2");
                    if (choice.Is(SelectTim5AdcChannel.Adc2))
                    {
                        Symbols.At32HaveAdc2Timer.Value = true;
                    }
                }

                if (Symbols.At32Adc3.Value)
                {
                    choice.Option(SelectTim5AdcChannel.Adc3, "AT32_TIM5_ADC3", "TIM5 ADC channel 3")
                        .Help("Reserve TIM5 to trigger ADC3");
                    if (choice.Is(SelectTim5AdcChannel.Adc3))
                    {
                        Symbols.At32HaveAdc3Timer.Value = true;
                    }
                }
            });
        }

        if (Symbols.At32Tim8.Value && Symbols.At32Adc.Value)
        {
            At32Tim8Adc = this.Config<bool>("AT32_TIM8_ADC")
                .Prompt("TIM8 ADC")
                .Default(false)
                .Help("Reserve timer 1 for use by ADC\n\nTimer devices may be used for different purposes.  If AT32_TIM8 is\ndefined then the following may also be defined to indicate that the\ntimer is intended to be used for ADC conversion. Note that ADC usage\nrequires two definition:  Not only do you have to assign the timer\nfor used by the ADC, but then you also have to configure which ADC\nchannel it is assigned to.");
        }

        if (At32Tim8Adc.Value)
        {
            SelectedSelectTim8AdcChannel = this.Choice<SelectTim8AdcChannel>(choice =>
            {
                choice.Prompt("Select TIM8 ADC channel");
                choice.Default(SelectTim8AdcChannel.Adc1);

                if (Symbols.At32Adc1.Value)
                {
                    choice.Option(SelectTim8AdcChannel.Adc1, "AT32_TIM8_ADC1", "TIM8 ADC channel 1")
                        .Help("Reserve TIM8 to trigger ADC1");
                    if (choice.Is(SelectTim8AdcChannel.Adc1))
                    {
                        Symbols.At32HaveAdc1Timer.Value = true;
                    }
                }

                if (Symbols.At32Adc2.Value)
                {
                    choice.Option(SelectTim8AdcChannel.Adc2, "AT32_TIM8_ADC2", "TIM8 ADC channel 2")
                        .Help("Reserve TIM8 to trigger ADC2");
                    if (choice.Is(SelectTim8AdcChannel.Adc2))
                    {
                        Symbols.At32HaveAdc2Timer.Value = true;
                    }
                }

                if (Symbols.At32Adc3.Value)
                {
                    choice.Option(SelectTim8AdcChannel.Adc3, "AT32_TIM8_ADC3", "TIM8 ADC channel 3")
                        .Help("Reserve TIM8 to trigger ADC3");
                    if (choice.Is(SelectTim8AdcChannel.Adc3))
                    {
                        Symbols.At32HaveAdc3Timer.Value = true;
                    }
                }
            });
        }

        At32HaveAdc1Timer = this.Config<bool>("AT32_HAVE_ADC1_TIMER");

        At32HaveAdc2Timer = this.Config<bool>("AT32_HAVE_ADC2_TIMER");

        At32HaveAdc3Timer = this.Config<bool>("AT32_HAVE_ADC3_TIMER");

        At32HaveAdc4Timer = this.Config<bool>("AT32_HAVE_ADC4_TIMER");

        At32HaveAdc5Timer = this.Config<bool>("AT32_HAVE_ADC5_TIMER");

        if (At32HaveAdc1Timer.Value)
        {
            At32Adc1SampleFrequency = this.Config<int>("AT32_ADC1_SAMPLE_FREQUENCY")
                .Prompt("ADC1 Sampling Frequency")
                .Default(100)
                .Help("ADC1 sampling frequency.  Default:  100Hz");
        }

        if (At32HaveAdc1Timer.Value)
        {
            At32Adc1Timtrig = this.Config<int>("AT32_ADC1_TIMTRIG")
                .Prompt("ADC1 Timer Trigger")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("4"))
                .Help("Values 0:CC1 1:CC2 2:CC3 3:CC4 4:TRGO");
        }

        if (At32HaveAdc2Timer.Value)
        {
            At32Adc2SampleFrequency = this.Config<int>("AT32_ADC2_SAMPLE_FREQUENCY")
                .Prompt("ADC2 Sampling Frequency")
                .Default(100)
                .Help("ADC2 sampling frequency.  Default:  100Hz");
        }

        if (At32HaveAdc2Timer.Value)
        {
            At32Adc2Timtrig = this.Config<int>("AT32_ADC2_TIMTRIG")
                .Prompt("ADC2 Timer Trigger")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("4"))
                .Help("Values 0:CC1 1:CC2 2:CC3 3:CC4 4:TRGO");
        }

        if (At32HaveAdc3Timer.Value)
        {
            At32Adc3SampleFrequency = this.Config<int>("AT32_ADC3_SAMPLE_FREQUENCY")
                .Prompt("ADC3 Sampling Frequency")
                .Default(100)
                .Help("ADC3 sampling frequency.  Default:  100Hz");
        }

        if (At32HaveAdc3Timer.Value)
        {
            At32Adc3Timtrig = this.Config<int>("AT32_ADC3_TIMTRIG")
                .Prompt("ADC3 Timer Trigger")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("4"))
                .Help("Values 0:CC1 1:CC2 2:CC3 3:CC4 4:TRGO");
        }

        if (Symbols.At32Tim1.Value && Symbols.At32Dac.Value)
        {
            At32Tim1Dac = this.Config<bool>("AT32_TIM1_DAC")
                .Prompt("TIM1 DAC")
                .Default(false)
                .Help("Reserve timer 1 for use by DAC\n\nTimer devices may be used for different purposes.  If AT32_TIM1 is\ndefined then the following may also be defined to indicate that the\ntimer is intended to be used for DAC conversion. Note that DAC usage\nrequires two definition:  Not only do you have to assign the timer\nfor used by the DAC, but then you also have to configure which DAC\nchannel it is assigned to.");
        }

        if (At32Tim1Dac.Value)
        {
            SelectedSelectTim1DacChannel = this.Choice<SelectTim1DacChannel>(choice =>
            {
                choice.Prompt("Select TIM1 DAC channel");
                choice.Default(SelectTim1DacChannel.Dac1);

                choice.Option(SelectTim1DacChannel.Dac1, "AT32_TIM1_DAC1", "TIM1 DAC channel 1")
                    .Help("Reserve TIM1 to trigger DAC1");

                choice.Option(SelectTim1DacChannel.Dac2, "AT32_TIM1_DAC2", "TIM1 DAC channel 2")
                    .Help("Reserve TIM1 to trigger DAC2");
            });
        }

        if (Symbols.At32Tim2.Value && Symbols.At32Dac.Value)
        {
            At32Tim2Dac = this.Config<bool>("AT32_TIM2_DAC")
                .Prompt("TIM2 DAC")
                .Default(false)
                .Help("Reserve timer 2 for use by DAC\n\nTimer devices may be used for different purposes.  If AT32_TIM2 is\ndefined then the following may also be defined to indicate that the\ntimer is intended to be used for DAC conversion. Note that DAC usage\nrequires two definition:  Not only do you have to assign the timer\nfor used by the DAC, but then you also have to configure which DAC\nchannel it is assigned to.");
        }

        if (At32Tim2Dac.Value)
        {
            SelectedSelectTim2DacChannel = this.Choice<SelectTim2DacChannel>(choice =>
            {
                choice.Prompt("Select TIM2 DAC channel");
                choice.Default(SelectTim2DacChannel.Dac1);

                choice.Option(SelectTim2DacChannel.Dac1, "AT32_TIM2_DAC1", "TIM2 DAC channel 1")
                    .Help("Reserve TIM2 to trigger DAC1");

                choice.Option(SelectTim2DacChannel.Dac2, "AT32_TIM2_DAC2", "TIM2 DAC channel 2")
                    .Help("Reserve TIM2 to trigger DAC2");
            });
        }

        if (Symbols.At32Tim3.Value && Symbols.At32Dac.Value)
        {
            At32Tim3Dac = this.Config<bool>("AT32_TIM3_DAC")
                .Prompt("TIM3 DAC")
                .Default(false)
                .Help("Reserve timer 3 for use by DAC\n\nTimer devices may be used for different purposes.  If AT32_TIM3 is\ndefined then the following may also be defined to indicate that the\ntimer is intended to be used for DAC conversion. Note that DAC usage\nrequires two definition:  Not only do you have to assign the timer\nfor used by the DAC, but then you also have to configure which DAC\nchannel it is assigned to.");
        }

        if (At32Tim3Dac.Value)
        {
            SelectedSelectTim3DacChannel = this.Choice<SelectTim3DacChannel>(choice =>
            {
                choice.Prompt("Select TIM3 DAC channel");
                choice.Default(SelectTim3DacChannel.Dac1);

                choice.Option(SelectTim3DacChannel.Dac1, "AT32_TIM3_DAC1", "TIM3 DAC channel 1")
                    .Help("Reserve TIM3 to trigger DAC1");

                choice.Option(SelectTim3DacChannel.Dac2, "AT32_TIM3_DAC2", "TIM3 DAC channel 2")
                    .Help("Reserve TIM3 to trigger DAC2");
            });
        }

        if (Symbols.At32Tim4.Value && Symbols.At32Dac.Value)
        {
            At32Tim4Dac = this.Config<bool>("AT32_TIM4_DAC")
                .Prompt("TIM4 DAC")
                .Default(false)
                .Help("Reserve timer 4 for use by DAC\n\nTimer devices may be used for different purposes.  If AT32_TIM4 is\ndefined then the following may also be defined to indicate that the\ntimer is intended to be used for DAC conversion. Note that DAC usage\nrequires two definition:  Not only do you have to assign the timer\nfor used by the DAC, but then you also have to configure which DAC\nchannel it is assigned to.");
        }

        if (At32Tim4Dac.Value)
        {
            SelectedSelectTim4DacChannel = this.Choice<SelectTim4DacChannel>(choice =>
            {
                choice.Prompt("Select TIM4 DAC channel");
                choice.Default(SelectTim4DacChannel.Dac1);

                choice.Option(SelectTim4DacChannel.Dac1, "AT32_TIM4_DAC1", "TIM4 DAC channel 1")
                    .Help("Reserve TIM4 to trigger DAC1");

                choice.Option(SelectTim4DacChannel.Dac2, "AT32_TIM4_DAC2", "TIM4 DAC channel 2")
                    .Help("Reserve TIM4 to trigger DAC2");
            });
        }

        if (Symbols.At32Tim5.Value && Symbols.At32Dac.Value)
        {
            At32Tim5Dac = this.Config<bool>("AT32_TIM5_DAC")
                .Prompt("TIM5 DAC")
                .Default(false)
                .Help("Reserve timer 5 for use by DAC\n\nTimer devices may be used for different purposes.  If AT32_TIM5 is\ndefined then the following may also be defined to indicate that the\ntimer is intended to be used for DAC conversion. Note that DAC usage\nrequires two definition:  Not only do you have to assign the timer\nfor used by the DAC, but then you also have to configure which DAC\nchannel it is assigned to.");
        }

        if (At32Tim5Dac.Value)
        {
            SelectedSelectTim5DacChannel = this.Choice<SelectTim5DacChannel>(choice =>
            {
                choice.Prompt("Select TIM5 DAC channel");
                choice.Default(SelectTim5DacChannel.Dac1);

                choice.Option(SelectTim5DacChannel.Dac1, "AT32_TIM5_DAC1", "TIM5 DAC channel 1")
                    .Help("Reserve TIM5 to trigger DAC1");

                choice.Option(SelectTim5DacChannel.Dac2, "AT32_TIM5_DAC2", "TIM5 DAC channel 2")
                    .Help("Reserve TIM5 to trigger DAC2");
            });
        }

        if (Symbols.At32Tim6.Value && Symbols.At32Dac.Value)
        {
            At32Tim6Dac = this.Config<bool>("AT32_TIM6_DAC")
                .Prompt("TIM6 DAC")
                .Default(false)
                .Help("Reserve timer 6 for use by DAC\n\nTimer devices may be used for different purposes.  If AT32_TIM6 is\ndefined then the following may also be defined to indicate that the\ntimer is intended to be used for DAC conversion. Note that DAC usage\nrequires two definition:  Not only do you have to assign the timer\nfor used by the DAC, but then you also have to configure which DAC\nchannel it is assigned to.");
        }

        if (At32Tim6Dac.Value)
        {
            SelectedSelectTim6DacChannel = this.Choice<SelectTim6DacChannel>(choice =>
            {
                choice.Prompt("Select TIM6 DAC channel");
                choice.Default(SelectTim6DacChannel.Dac1);

                choice.Option(SelectTim6DacChannel.Dac1, "AT32_TIM6_DAC1", "TIM6 DAC channel 1")
                    .Help("Reserve TIM6 to trigger DAC1");

                choice.Option(SelectTim6DacChannel.Dac2, "AT32_TIM6_DAC2", "TIM6 DAC channel 2")
                    .Help("Reserve TIM6 to trigger DAC2");
            });
        }

        if (Symbols.At32Tim7.Value && Symbols.At32Dac.Value)
        {
            At32Tim7Dac = this.Config<bool>("AT32_TIM7_DAC")
                .Prompt("TIM7 DAC")
                .Default(false)
                .Help("Reserve timer 7 for use by DAC\n\nTimer devices may be used for different purposes.  If AT32_TIM7 is\ndefined then the following may also be defined to indicate that the\ntimer is intended to be used for DAC conversion. Note that DAC usage\nrequires two definition:  Not only do you have to assign the timer\nfor used by the DAC, but then you also have to configure which DAC\nchannel it is assigned to.");
        }

        if (At32Tim7Dac.Value)
        {
            SelectedSelectTim7DacChannel = this.Choice<SelectTim7DacChannel>(choice =>
            {
                choice.Prompt("Select TIM7 DAC channel");
                choice.Default(SelectTim7DacChannel.Dac1);

                choice.Option(SelectTim7DacChannel.Dac1, "AT32_TIM7_DAC1", "TIM7 DAC channel 1")
                    .Help("Reserve TIM7 to trigger DAC1");

                choice.Option(SelectTim7DacChannel.Dac2, "AT32_TIM7_DAC2", "TIM7 DAC channel 2")
                    .Help("Reserve TIM7 to trigger DAC2");
            });
        }

        if (Symbols.At32Tim8.Value && Symbols.At32Dac.Value)
        {
            At32Tim8Dac = this.Config<bool>("AT32_TIM8_DAC")
                .Prompt("TIM8 DAC")
                .Default(false)
                .Help("Reserve timer 8 for use by DAC\n\nTimer devices may be used for different purposes.  If AT32_TIM8 is\ndefined then the following may also be defined to indicate that the\ntimer is intended to be used for DAC conversion. Note that DAC usage\nrequires two definition:  Not only do you have to assign the timer\nfor used by the DAC, but then you also have to configure which DAC\nchannel it is assigned to.");
        }

        if (At32Tim8Dac.Value)
        {
            SelectedSelectTim8DacChannel = this.Choice<SelectTim8DacChannel>(choice =>
            {
                choice.Prompt("Select TIM8 DAC channel");
                choice.Default(SelectTim8DacChannel.Dac1);

                choice.Option(SelectTim8DacChannel.Dac1, "AT32_TIM8_DAC1", "TIM8 DAC channel 1")
                    .Help("Reserve TIM8 to trigger DAC1");

                choice.Option(SelectTim8DacChannel.Dac2, "AT32_TIM8_DAC2", "TIM8 DAC channel 2")
                    .Help("Reserve TIM8 to trigger DAC2");
            });
        }

        if (Symbols.At32Tim9.Value && Symbols.At32Dac.Value)
        {
            At32Tim9Dac = this.Config<bool>("AT32_TIM9_DAC")
                .Prompt("TIM9 DAC")
                .Default(false)
                .Help("Reserve timer 9 for use by DAC\n\nTimer devices may be used for different purposes.  If AT32_TIM9 is\ndefined then the following may also be defined to indicate that the\ntimer is intended to be used for DAC conversion. Note that DAC usage\nrequires two definition:  Not only do you have to assign the timer\nfor used by the DAC, but then you also have to configure which DAC\nchannel it is assigned to.");
        }

        if (At32Tim9Dac.Value)
        {
            SelectedSelectTim9DacChannel = this.Choice<SelectTim9DacChannel>(choice =>
            {
                choice.Prompt("Select TIM9 DAC channel");
                choice.Default(SelectTim9DacChannel.Dac1);

                choice.Option(SelectTim9DacChannel.Dac1, "AT32_TIM9_DAC1", "TIM9 DAC channel 1")
                    .Help("Reserve TIM9 to trigger DAC1");

                choice.Option(SelectTim9DacChannel.Dac2, "AT32_TIM9_DAC2", "TIM9 DAC channel 2")
                    .Help("Reserve TIM9 to trigger DAC2");
            });
        }

        if (Symbols.At32Tim10.Value && Symbols.At32Dac.Value)
        {
            At32Tim10Dac = this.Config<bool>("AT32_TIM10_DAC")
                .Prompt("TIM10 DAC")
                .Default(false)
                .Help("Reserve timer 10 for use by DAC\n\nTimer devices may be used for different purposes.  If AT32_TIM10 is\ndefined then the following may also be defined to indicate that the\ntimer is intended to be used for DAC conversion. Note that DAC usage\nrequires two definition:  Not only do you have to assign the timer\nfor used by the DAC, but then you also have to configure which DAC\nchannel it is assigned to.");
        }

        if (At32Tim10Dac.Value)
        {
            SelectedSelectTim10DacChannel = this.Choice<SelectTim10DacChannel>(choice =>
            {
                choice.Prompt("Select TIM10 DAC channel");
                choice.Default(SelectTim10DacChannel.Dac1);

                choice.Option(SelectTim10DacChannel.Dac1, "AT32_TIM10_DAC1", "TIM10 DAC channel 1")
                    .Help("Reserve TIM10 to trigger DAC1");

                choice.Option(SelectTim10DacChannel.Dac2, "AT32_TIM10_DAC2", "TIM10 DAC channel 2")
                    .Help("Reserve TIM10 to trigger DAC2");
            });
        }

        if (Symbols.At32Tim11.Value && Symbols.At32Dac.Value)
        {
            At32Tim11Dac = this.Config<bool>("AT32_TIM11_DAC")
                .Prompt("TIM11 DAC")
                .Default(false)
                .Help("Reserve timer 11 for use by DAC\n\nTimer devices may be used for different purposes.  If AT32_TIM11 is\ndefined then the following may also be defined to indicate that the\ntimer is intended to be used for DAC conversion. Note that DAC usage\nrequires two definition:  Not only do you have to assign the timer\nfor used by the DAC, but then you also have to configure which DAC\nchannel it is assigned to.");
        }

        if (At32Tim11Dac.Value)
        {
            SelectedSelectTim11DacChannel = this.Choice<SelectTim11DacChannel>(choice =>
            {
                choice.Prompt("Select TIM11 DAC channel");
                choice.Default(SelectTim11DacChannel.Dac1);

                choice.Option(SelectTim11DacChannel.Dac1, "AT32_TIM11_DAC1", "TIM11 DAC channel 1")
                    .Help("Reserve TIM11 to trigger DAC1");

                choice.Option(SelectTim11DacChannel.Dac2, "AT32_TIM11_DAC2", "TIM11 DAC channel 2")
                    .Help("Reserve TIM11 to trigger DAC2");
            });
        }

        if (Symbols.At32Tim12.Value && Symbols.At32Dac.Value)
        {
            At32Tim12Dac = this.Config<bool>("AT32_TIM12_DAC")
                .Prompt("TIM12 DAC")
                .Default(false)
                .Help("Reserve timer 12 for use by DAC\n\nTimer devices may be used for different purposes.  If AT32_TIM12 is\ndefined then the following may also be defined to indicate that the\ntimer is intended to be used for DAC conversion. Note that DAC usage\nrequires two definition:  Not only do you have to assign the timer\nfor used by the DAC, but then you also have to configure which DAC\nchannel it is assigned to.");
        }

        if (At32Tim12Dac.Value)
        {
            SelectedSelectTim12DacChannel = this.Choice<SelectTim12DacChannel>(choice =>
            {
                choice.Prompt("Select TIM12 DAC channel");
                choice.Default(SelectTim12DacChannel.Dac1);

                choice.Option(SelectTim12DacChannel.Dac1, "AT32_TIM12_DAC1", "TIM12 DAC channel 1")
                    .Help("Reserve TIM12 to trigger DAC1");

                choice.Option(SelectTim12DacChannel.Dac2, "AT32_TIM12_DAC2", "TIM12 DAC channel 2")
                    .Help("Reserve TIM12 to trigger DAC2");
            });
        }

        if (Symbols.At32Tim13.Value && Symbols.At32Dac.Value)
        {
            At32Tim13Dac = this.Config<bool>("AT32_TIM13_DAC")
                .Prompt("TIM13 DAC")
                .Default(false)
                .Help("Reserve timer 13 for use by DAC\n\nTimer devices may be used for different purposes.  If AT32_TIM13 is\ndefined then the following may also be defined to indicate that the\ntimer is intended to be used for DAC conversion. Note that DAC usage\nrequires two definition:  Not only do you have to assign the timer\nfor used by the DAC, but then you also have to configure which DAC\nchannel it is assigned to.");
        }

        if (At32Tim13Dac.Value)
        {
            SelectedSelectTim13DacChannel = this.Choice<SelectTim13DacChannel>(choice =>
            {
                choice.Prompt("Select TIM13 DAC channel");
                choice.Default(SelectTim13DacChannel.Dac1);

                choice.Option(SelectTim13DacChannel.Dac1, "AT32_TIM13_DAC1", "TIM13 DAC channel 1")
                    .Help("Reserve TIM13 to trigger DAC1");

                choice.Option(SelectTim13DacChannel.Dac2, "AT32_TIM13_DAC2", "TIM13 DAC channel 2")
                    .Help("Reserve TIM13 to trigger DAC2");
            });
        }

        if (Symbols.At32Tim14.Value && Symbols.At32Dac.Value)
        {
            At32Tim14Dac = this.Config<bool>("AT32_TIM14_DAC")
                .Prompt("TIM14 DAC")
                .Default(false)
                .Help("Reserve timer 14 for use by DAC\n\nTimer devices may be used for different purposes.  If AT32_TIM14 is\ndefined then the following may also be defined to indicate that the\ntimer is intended to be used for DAC conversion. Note that DAC usage\nrequires two definition:  Not only do you have to assign the timer\nfor used by the DAC, but then you also have to configure which DAC\nchannel it is assigned to.");
        }

        if (At32Tim14Dac.Value)
        {
            SelectedSelectTim14DacChannel = this.Choice<SelectTim14DacChannel>(choice =>
            {
                choice.Prompt("Select TIM14 DAC channel");
                choice.Default(SelectTim14DacChannel.Dac1);

                choice.Option(SelectTim14DacChannel.Dac1, "AT32_TIM14_DAC1", "TIM14 DAC channel 1")
                    .Help("Reserve TIM14 to trigger DAC1");

                choice.Option(SelectTim14DacChannel.Dac2, "AT32_TIM14_DAC2", "TIM14 DAC channel 2")
                    .Help("Reserve TIM14 to trigger DAC2");
            });
        }

        if (Symbols.At32Tim1.Value)
        {
            At32Tim1Cap = this.Config<bool>("AT32_TIM1_CAP")
                .Prompt("TIM1 Capture")
                .Default(false)
                .Help("Reserve timer 1 for use by Capture\n\nTimer devices may be used for different purposes.  One special purpose is\nto capture input.");
            if (Symbols.At32Tim1Cap.Value)
            {
                Symbols.At32Cap.Value = true;
            }
        }

        if (At32Tim1Cap.Value)
        {
            At32Tim1Channel7 = this.Config<int>("AT32_TIM1_CHANNEL")
                .Prompt("TIM1 Capture Input Channel")
                .Default(1)
                .Range(static () => RuleValue.From("1"), static () => RuleValue.From("4"))
                .Help("If TIM1 is enabled for capture usage, you also need specifies the timer input\nchannel {1,..,4}");

            At32Tim1Clock = this.Config<int>("AT32_TIM1_CLOCK")
                .Prompt("TIM1 work frequency for capture")
                .Default(1000000)
                .Help("This clock frequency limiting the count rate at the expense of resolution.");
        }

        if (Symbols.At32Tim2.Value)
        {
            At32Tim2Cap = this.Config<bool>("AT32_TIM2_CAP")
                .Prompt("TIM2 Capture")
                .Default(false)
                .Help("Reserve timer 2 for use by Capture\n\nTimer devices may be used for different purposes.  One special purpose is\nto capture input.");
            if (Symbols.At32Tim2Cap.Value)
            {
                Symbols.At32Cap.Value = true;
            }
        }

        if (At32Tim2Cap.Value)
        {
            At32Tim2Channel5 = this.Config<int>("AT32_TIM2_CHANNEL")
                .Prompt("TIM2 Capture Input Channel")
                .Default(1)
                .Range(static () => RuleValue.From("1"), static () => RuleValue.From("4"))
                .Help("If TIM2 is enabled for capture usage, you also need specifies the timer input\nchannel {1,..,4}");

            At32Tim2Clock = this.Config<int>("AT32_TIM2_CLOCK")
                .Prompt("TIM2 work frequency for capture")
                .Default(1000000)
                .Help("This clock frequency limiting the count rate at the expense of resolution.");
        }

        if (Symbols.At32Tim3.Value)
        {
            At32Tim3Cap = this.Config<bool>("AT32_TIM3_CAP")
                .Prompt("TIM3 Capture")
                .Default(false)
                .Help("Reserve timer 3 for use by Capture\n\nTimer devices may be used for different purposes.  One special purpose is\nto capture input.");
            if (Symbols.At32Tim3Cap.Value)
            {
                Symbols.At32Cap.Value = true;
            }
        }

        if (At32Tim3Cap.Value)
        {
            At32Tim3Channel5 = this.Config<int>("AT32_TIM3_CHANNEL")
                .Prompt("TIM3 Capture Input Channel")
                .Default(1)
                .Range(static () => RuleValue.From("1"), static () => RuleValue.From("4"))
                .Help("If TIM3 is enabled for capture usage, you also need specifies the timer input\nchannel {1,..,4}");

            At32Tim3Clock = this.Config<int>("AT32_TIM3_CLOCK")
                .Prompt("TIM3 work frequency for capture")
                .Default(1000000)
                .Help("This clock frequency limiting the count rate at the expense of resolution.");
        }

        if (Symbols.At32Tim4.Value)
        {
            At32Tim4Cap = this.Config<bool>("AT32_TIM4_CAP")
                .Prompt("TIM4 Capture")
                .Default(false)
                .Help("Reserve timer 4 for use by Capture\n\nTimer devices may be used for different purposes.  One special purpose is\nto capture input.");
            if (Symbols.At32Tim4Cap.Value)
            {
                Symbols.At32Cap.Value = true;
            }
        }

        if (At32Tim4Cap.Value)
        {
            At32Tim4Channel5 = this.Config<int>("AT32_TIM4_CHANNEL")
                .Prompt("TIM4 Capture Input Channel")
                .Default(1)
                .Range(static () => RuleValue.From("1"), static () => RuleValue.From("4"))
                .Help("If TIM4 is enabled for capture usage, you also need specifies the timer input\nchannel {1,..,4}");

            At32Tim4Clock = this.Config<int>("AT32_TIM4_CLOCK")
                .Prompt("TIM4 work frequency for capture")
                .Default(1000000)
                .Help("This clock frequency limiting the count rate at the expense of resolution.");
        }

        if (Symbols.At32Tim5.Value)
        {
            At32Tim5Cap = this.Config<bool>("AT32_TIM5_CAP")
                .Prompt("TIM5 Capture")
                .Default(false)
                .Help("Reserve timer 5 for use by Capture\n\nTimer devices may be used for different purposes.  One special purpose is\nto capture input.");
            if (Symbols.At32Tim5Cap.Value)
            {
                Symbols.At32Cap.Value = true;
            }
        }

        if (At32Tim5Cap.Value)
        {
            At32Tim5Channel5 = this.Config<int>("AT32_TIM5_CHANNEL")
                .Prompt("TIM5 Capture Input Channel")
                .Default(1)
                .Range(static () => RuleValue.From("1"), static () => RuleValue.From("4"))
                .Help("If TIM5 is enabled for capture usage, you also need specifies the timer input\nchannel {1,..,4}");

            At32Tim5Clock = this.Config<int>("AT32_TIM5_CLOCK")
                .Prompt("TIM5 work frequency for capture")
                .Default(1000000)
                .Help("This clock frequency limiting the count rate at the expense of resolution.");
        }

        if (Symbols.At32Tim8.Value)
        {
            At32Tim8Cap = this.Config<bool>("AT32_TIM8_CAP")
                .Prompt("TIM8 Capture")
                .Default(false)
                .Help("Reserve timer 8 for use by Capture\n\nTimer devices may be used for different purposes.  One special purpose is\nto capture input.");
            if (Symbols.At32Tim8Cap.Value)
            {
                Symbols.At32Cap.Value = true;
            }
        }

        if (At32Tim8Cap.Value)
        {
            At32Tim8Channel7 = this.Config<int>("AT32_TIM8_CHANNEL")
                .Prompt("TIM8 Capture Input Channel")
                .Default(1)
                .Range(static () => RuleValue.From("1"), static () => RuleValue.From("4"))
                .Help("If TIM8 is enabled for capture usage, you also need specifies the timer input\nchannel {1,..,4}");

            At32Tim8Clock = this.Config<int>("AT32_TIM8_CLOCK")
                .Prompt("TIM8 work frequency for capture")
                .Default(1000000)
                .Help("This clock frequency limiting the count rate at the expense of resolution.");
        }

        if (Symbols.At32Tim9.Value)
        {
            At32Tim9Cap = this.Config<bool>("AT32_TIM9_CAP")
                .Prompt("TIM9 Capture")
                .Default(false)
                .Help("Reserve timer 9 for use by Capture\n\nTimer devices may be used for different purposes.  One special purpose is\nto capture input.");
            if (Symbols.At32Tim9Cap.Value)
            {
                Symbols.At32Cap.Value = true;
            }
        }

        if (At32Tim9Cap.Value)
        {
            At32Tim9Channel3 = this.Config<int>("AT32_TIM9_CHANNEL")
                .Prompt("TIM9 Capture Input Channel")
                .Default(1)
                .Range(static () => RuleValue.From("1"), static () => RuleValue.From("4"))
                .Help("If TIM9 is enabled for capture usage, you also need specifies the timer input\nchannel {1,..,4}");

            At32Tim9Clock = this.Config<int>("AT32_TIM9_CLOCK")
                .Prompt("TIM9 work frequency for capture")
                .Default(1000000)
                .Help("This clock frequency limiting the count rate at the expense of resolution.");
        }

        if (Symbols.At32Tim10.Value)
        {
            At32Tim10Cap = this.Config<bool>("AT32_TIM10_CAP")
                .Prompt("TIM10 Capture")
                .Default(false)
                .Help("Reserve timer 10 for use by Capture\n\nTimer devices may be used for different purposes.  One special purpose is\nto capture input.");
            if (Symbols.At32Tim10Cap.Value)
            {
                Symbols.At32Cap.Value = true;
            }
        }

        if (At32Tim10Cap.Value)
        {
            At32Tim10Channel2 = this.Config<int>("AT32_TIM10_CHANNEL")
                .Prompt("TIM10 Capture Input Channel")
                .Default(1)
                .Range(static () => RuleValue.From("1"), static () => RuleValue.From("4"))
                .Help("If TIM10 is enabled for capture usage, you also need specifies the timer input\nchannel {1,..,4}");

            At32Tim10Clock = this.Config<int>("AT32_TIM10_CLOCK")
                .Prompt("TIM10 work frequency for capture")
                .Default(1000000)
                .Help("This clock frequency limiting the count rate at the expense of resolution.");
        }

        if (Symbols.At32Tim11.Value)
        {
            At32Tim11Cap = this.Config<bool>("AT32_TIM11_CAP")
                .Prompt("TIM11 Capture")
                .Default(false)
                .Help("Reserve timer 11 for use by Capture\n\nTimer devices may be used for different purposes.  One special purpose is\nto capture input.");
            if (Symbols.At32Tim11Cap.Value)
            {
                Symbols.At32Cap.Value = true;
            }
        }

        if (At32Tim11Cap.Value)
        {
            At32Tim11Channel2 = this.Config<int>("AT32_TIM11_CHANNEL")
                .Prompt("TIM11 Capture Input Channel")
                .Default(1)
                .Range(static () => RuleValue.From("1"), static () => RuleValue.From("4"))
                .Help("If TIM11 is enabled for capture usage, you also need specifies the timer input\nchannel {1,..,4}");

            At32Tim11Clock = this.Config<int>("AT32_TIM11_CLOCK")
                .Prompt("TIM11 work frequency for capture")
                .Default(1000000)
                .Help("This clock frequency limiting the count rate at the expense of resolution.");
        }

        if (Symbols.At32Tim12.Value)
        {
            At32Tim12Cap = this.Config<bool>("AT32_TIM12_CAP")
                .Prompt("TIM12 Capture")
                .Default(false)
                .Help("Reserve timer 12 for use by Capture\n\nTimer devices may be used for different purposes.  One special purpose is\nto capture input.");
            if (Symbols.At32Tim12Cap.Value)
            {
                Symbols.At32Cap.Value = true;
            }
        }

        if (At32Tim12Cap.Value)
        {
            At32Tim12Channel3 = this.Config<int>("AT32_TIM12_CHANNEL")
                .Prompt("TIM12 Capture Input Channel")
                .Default(1)
                .Range(static () => RuleValue.From("1"), static () => RuleValue.From("4"))
                .Help("If TIM12 is enabled for capture usage, you also need specifies the timer input\nchannel {1,..,4}");

            At32Tim12Clock = this.Config<int>("AT32_TIM12_CLOCK")
                .Prompt("TIM12 work frequency for capture")
                .Default(1000000)
                .Help("This clock frequency limiting the count rate at the expense of resolution.");
        }

        if (Symbols.At32Tim13.Value)
        {
            At32Tim13Cap = this.Config<bool>("AT32_TIM13_CAP")
                .Prompt("TIM13 Capture")
                .Default(false)
                .Help("Reserve timer 13 for use by Capture\n\nTimer devices may be used for different purposes.  One special purpose is\nto capture input.");
            if (Symbols.At32Tim13Cap.Value)
            {
                Symbols.At32Cap.Value = true;
            }
        }

        if (At32Tim13Cap.Value)
        {
            At32Tim13Channel2 = this.Config<int>("AT32_TIM13_CHANNEL")
                .Prompt("TIM13 Capture Input Channel")
                .Default(1)
                .Range(static () => RuleValue.From("1"), static () => RuleValue.From("4"))
                .Help("If TIM13 is enabled for capture usage, you also need specifies the timer input\nchannel {1,..,4}");

            At32Tim13Clock = this.Config<int>("AT32_TIM13_CLOCK")
                .Prompt("TIM13 work frequency for capture")
                .Default(1000000)
                .Help("This clock frequency limiting the count rate at the expense of resolution.");
        }

        if (Symbols.At32Tim14.Value)
        {
            At32Tim14Cap = this.Config<bool>("AT32_TIM14_CAP")
                .Prompt("TIM14 Capture")
                .Default(false)
                .Help("Reserve timer 14 for use by Capture\n\nTimer devices may be used for different purposes.  One special purpose is\nto capture input.");
            if (Symbols.At32Tim14Cap.Value)
            {
                Symbols.At32Cap.Value = true;
            }
        }

        if (At32Tim14Cap.Value)
        {
            At32Tim14Channel2 = this.Config<int>("AT32_TIM14_CHANNEL")
                .Prompt("TIM14 Capture Input Channel")
                .Default(1)
                .Range(static () => RuleValue.From("1"), static () => RuleValue.From("4"))
                .Help("If TIM14 is enabled for capture usage, you also need specifies the timer input\nchannel {1,..,4}");

            At32Tim14Clock = this.Config<int>("AT32_TIM14_CLOCK")
                .Prompt("TIM14 work frequency for capture")
                .Default(1000000)
                .Help("This clock frequency limiting the count rate at the expense of resolution.");
        }

        TIMxOutputsConfiguration = this.Add(new At32TIMxOutputsConfigurationMenu());
    }
}

internal sealed class At32AdcConfigurationMenu : Menu
{
    public Config<int> At32Adc1Resolution { get; private set; } = null!;
    public Config<int> At32Adc2Resolution { get; private set; } = null!;
    public Config<int> At32Adc3Resolution { get; private set; } = null!;
    public Config<int> At32Adc4Resolution { get; private set; } = null!;
    public Config<int> At32Adc5Resolution { get; private set; } = null!;
    public Config<int> At32AdcMaxSamples { get; private set; } = null!;
    public Config<bool> At32AdcNoStartupConv { get; private set; } = null!;
    public Config<bool> At32AdcNoirq { get; private set; } = null!;
    public Config<bool> At32AdcLlOps { get; private set; } = null!;
    public Config<bool> At32AdcChangeSampletime { get; private set; } = null!;
    public Config<bool> At32Adc1Dma { get; private set; } = null!;
    public Config<bool> At32Adc1Scan { get; private set; } = null!;
    public Config<int> At32Adc1DmaCfg { get; private set; } = null!;
    public Config<int> At32Adc1AniocTrigger { get; private set; } = null!;
    public Config<bool> At32Adc2Dma { get; private set; } = null!;
    public Config<bool> At32Adc2Scan { get; private set; } = null!;
    public Config<int> At32Adc2DmaCfg { get; private set; } = null!;
    public Config<int> At32Adc2AniocTrigger { get; private set; } = null!;
    public Config<bool> At32Adc3Dma { get; private set; } = null!;
    public Config<bool> At32Adc3Scan { get; private set; } = null!;
    public Config<int> At32Adc3DmaCfg { get; private set; } = null!;
    public Config<int> At32Adc3AniocTrigger { get; private set; } = null!;
    public Config<bool> At32Adc4Dma { get; private set; } = null!;
    public Config<int> At32Adc4DmaCfg { get; private set; } = null!;
    public Config<int> At32Adc4AniocTrigger { get; private set; } = null!;
    public Config<bool> At32Adc5Dma { get; private set; } = null!;
    public Config<int> At32Adc5DmaCfg { get; private set; } = null!;
    public Config<int> At32Adc1InjectedChan { get; private set; } = null!;
    public Config<int> At32Adc2InjectedChan { get; private set; } = null!;
    public Config<int> At32Adc3InjectedChan { get; private set; } = null!;
    public Config<int> At32Adc4InjectedChan { get; private set; } = null!;
    public Config<int> At32Adc5InjectedChan { get; private set; } = null!;
    public Config<bool> At32Adc1Extsel { get; private set; } = null!;
    public Config<bool> At32Adc2Extsel { get; private set; } = null!;
    public Config<bool> At32Adc3Extsel { get; private set; } = null!;
    public Config<bool> At32Adc4Extsel { get; private set; } = null!;
    public Config<bool> At32Adc5Extsel { get; private set; } = null!;
    public Config<bool> At32Adc1Jextsel { get; private set; } = null!;
    public Config<bool> At32Adc2Jextsel { get; private set; } = null!;
    public Config<bool> At32Adc3Jextsel { get; private set; } = null!;
    public Config<bool> At32Adc4Jextsel { get; private set; } = null!;
    public Config<bool> At32Adc5Jextsel { get; private set; } = null!;

    internal At32AdcConfigurationMenu() : base("ADC Configuration")
    {
        if (Symbols.At32Adc1.Value && !Symbols.At32HaveIpAdcV1Basic.Value)
        {
            At32Adc1Resolution = this.Config<int>("AT32_ADC1_RESOLUTION")
                .Prompt("ADC1 resolution")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("3"))
                .Help("ADC1 resolution. 0 - 12 bit, 1 - 10 bit, 2 - 8 bit, 3 - 6 bit");
        }

        if (Symbols.At32Adc2.Value && !Symbols.At32HaveIpAdcV1Basic.Value)
        {
            At32Adc2Resolution = this.Config<int>("AT32_ADC2_RESOLUTION")
                .Prompt("ADC2 resolution")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("3"))
                .Help("ADC2 resolution. 0 - 12 bit, 1 - 10 bit, 2 - 8 bit, 3 - 6 bit");
        }

        if (Symbols.At32Adc3.Value && !Symbols.At32HaveIpAdcV1Basic.Value)
        {
            At32Adc3Resolution = this.Config<int>("AT32_ADC3_RESOLUTION")
                .Prompt("ADC3 resolution")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("3"))
                .Help("ADC3 resolution. 0 - 12 bit, 1 - 10 bit, 2 - 8 bit, 3 - 6 bit");
        }

        if (Symbols.At32Adc4.Value && !Symbols.At32HaveIpAdcV1Basic.Value)
        {
            At32Adc4Resolution = this.Config<int>("AT32_ADC4_RESOLUTION")
                .Prompt("ADC4 resolution")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("3"))
                .Help("ADC4 resolution. 0 - 12 bit, 1 - 10 bit, 2 - 8 bit, 3 - 6 bit");
        }

        if (Symbols.At32Adc5.Value && !Symbols.At32HaveIpAdcV1Basic.Value)
        {
            At32Adc5Resolution = this.Config<int>("AT32_ADC5_RESOLUTION")
                .Prompt("ADC5 resolution")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("3"))
                .Help("ADC5 resolution. 0 - 12 bit, 1 - 10 bit, 2 - 8 bit, 3 - 6 bit");
        }

        At32AdcMaxSamples = this.Config<int>("AT32_ADC_MAX_SAMPLES")
            .Prompt("The maximum number of channels that can be sampled")
            .Default(16)
            .Help("The maximum number of samples which can be handled without\noverrun depends on various factors. This is the user's\nresponsibility to correctly select this value.\nSince the interface to update the sampling time is available\nfor all supported devices, the user can change the default\nvalues in the board initialization logic and avoid ADC overrun.");

        At32AdcNoStartupConv = this.Config<bool>("AT32_ADC_NO_STARTUP_CONV")
            .Prompt("Do not start conversion when opening ADC device")
            .Default(false)
            .Help("Do not start conversion when opening ADC device.");

        At32AdcNoirq = this.Config<bool>("AT32_ADC_NOIRQ")
            .Prompt("Do not use default ADC interrupts")
            .Default(false)
            .Help("Do not use default ADC interrupts handlers.");

        At32AdcLlOps = this.Config<bool>("AT32_ADC_LL_OPS")
            .Prompt("ADC low-level operations")
            .Default(false)
            .Help("Enable low-level ADC ops.");

        if (At32AdcLlOps.Value)
        {
            At32AdcChangeSampletime = this.Config<bool>("AT32_ADC_CHANGE_SAMPLETIME")
                .Prompt("ADC sample time configuration")
                .Default(false)
                .Help("Enable ADC sample time configuration (SMPRx registers).");
        }

        if (Symbols.At32Adc1.Value && Symbols.At32HaveAdc1Dma.Value)
        {
            At32Adc1Dma = this.Config<bool>("AT32_ADC1_DMA")
                .Prompt("ADC1 DMA")
                .Default(false)
                .Help("If DMA is selected, then the ADC may be configured to support\nDMA transfer, which is necessary if multiple channels are read\nor if very high trigger frequencies are used.");
        }

        if (Symbols.At32Adc1.Value && Symbols.At32HaveIpAdcV1.Value)
        {
            At32Adc1Scan = this.Config<bool>("AT32_ADC1_SCAN")
                .Prompt("ADC1 scan mode")
                .Default(true, when: () => At32Adc1Dma.Value)
                .Default(false);
        }

        if (At32Adc1Dma.Value && !Symbols.At32HaveIpAdcV1Basic.Value)
        {
            At32Adc1DmaCfg = this.Config<int>("AT32_ADC1_DMA_CFG")
                .Prompt("ADC1 DMA configuration")
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Default(0)
                .Help("0 - ADC1 DMA in One Shot Mode, 1 - ADC1 DMA in Circular Mode");
        }

        if (Symbols.At32Adc1.Value)
        {
            At32Adc1AniocTrigger = this.Config<int>("AT32_ADC1_ANIOC_TRIGGER")
                .Prompt("ADC1 software trigger (ANIOC_TRIGGER) configuration")
                .Range(static () => RuleValue.From("1"), static () => RuleValue.From("3"))
                .Default(3)
                .Help("1 - ANIOC_TRIGGER only starts regular conversion\n2 - ANIOC_TRIGGER only starts injected conversion\n3 - ANIOC_TRIGGER starts both regular and injected conversions");
        }

        if (Symbols.At32Adc2.Value && Symbols.At32HaveAdc2Dma.Value)
        {
            At32Adc2Dma = this.Config<bool>("AT32_ADC2_DMA")
                .Prompt("ADC2 DMA")
                .Default(false)
                .Help("If DMA is selected, then the ADC may be configured to support\nDMA transfer, which is necessary if multiple channels are read\nor if very high trigger frequencies are used.");
        }

        if (Symbols.At32Adc2.Value && Symbols.At32HaveIpAdcV1.Value)
        {
            At32Adc2Scan = this.Config<bool>("AT32_ADC2_SCAN")
                .Prompt("ADC2 scan mode")
                .Default(true, when: () => At32Adc2Dma.Value)
                .Default(false);
        }

        if (At32Adc2Dma.Value && !Symbols.At32HaveIpAdcV1Basic.Value)
        {
            At32Adc2DmaCfg = this.Config<int>("AT32_ADC2_DMA_CFG")
                .Prompt("ADC2 DMA configuration")
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Default(0)
                .Help("0 - ADC2 DMA in One Shot Mode, 1 - ADC2 DMA in Circular Mode");
        }

        if (Symbols.At32Adc2.Value)
        {
            At32Adc2AniocTrigger = this.Config<int>("AT32_ADC2_ANIOC_TRIGGER")
                .Prompt("ADC2 software trigger (ANIOC_TRIGGER) configuration")
                .Range(static () => RuleValue.From("1"), static () => RuleValue.From("3"))
                .Default(3)
                .Help("1 - ANIOC_TRIGGER only starts regular conversion\n2 - ANIOC_TRIGGER only starts injected conversion\n3 - ANIOC_TRIGGER starts both regular and injected conversions");
        }

        if (Symbols.At32Adc3.Value && Symbols.At32HaveAdc3Dma.Value)
        {
            At32Adc3Dma = this.Config<bool>("AT32_ADC3_DMA")
                .Prompt("ADC3 DMA")
                .Default(false)
                .Help("If DMA is selected, then the ADC may be configured to support\nDMA transfer, which is necessary if multiple channels are read\nor if very high trigger frequencies are used.");
        }

        if (Symbols.At32Adc3.Value && Symbols.At32HaveIpAdcV1.Value)
        {
            At32Adc3Scan = this.Config<bool>("AT32_ADC3_SCAN")
                .Prompt("ADC3 scan mode")
                .Default(true, when: () => At32Adc3Dma.Value)
                .Default(false);
        }

        if (At32Adc3Dma.Value && !Symbols.At32HaveIpAdcV1Basic.Value)
        {
            At32Adc3DmaCfg = this.Config<int>("AT32_ADC3_DMA_CFG")
                .Prompt("ADC3 DMA configuration")
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Default(0)
                .Help("0 - ADC3 DMA in One Shot Mode, 1 - ADC3 DMA in Circular Mode");
        }

        if (Symbols.At32Adc3.Value)
        {
            At32Adc3AniocTrigger = this.Config<int>("AT32_ADC3_ANIOC_TRIGGER")
                .Prompt("ADC3 software trigger (ANIOC_TRIGGER) configuration")
                .Range(static () => RuleValue.From("1"), static () => RuleValue.From("3"))
                .Default(3)
                .Help("1 - ANIOC_TRIGGER only starts regular conversion\n2 - ANIOC_TRIGGER only starts injected conversion\n3 - ANIOC_TRIGGER starts both regular and injected conversions");
        }

        if (Symbols.At32Adc4.Value && Symbols.At32HaveAdc4Dma.Value)
        {
            At32Adc4Dma = this.Config<bool>("AT32_ADC4_DMA")
                .Prompt("ADC4 DMA")
                .Default(false)
                .Help("If DMA is selected, then the ADC may be configured to support\nDMA transfer, which is necessary if multiple channels are read\nor if very high trigger frequencies are used.");
        }

        if (At32Adc4Dma.Value && !Symbols.At32HaveIpAdcV1Basic.Value)
        {
            At32Adc4DmaCfg = this.Config<int>("AT32_ADC4_DMA_CFG")
                .Prompt("ADC4 DMA configuration")
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Default(0)
                .Help("0 - ADC4 DMA in One Shot Mode, 1 - ADC4 DMA in Circular Mode");
        }

        if (Symbols.At32Adc4.Value)
        {
            At32Adc4AniocTrigger = this.Config<int>("AT32_ADC4_ANIOC_TRIGGER")
                .Prompt("ADC4 software trigger (ANIOC_TRIGGER) configuration")
                .Range(static () => RuleValue.From("1"), static () => RuleValue.From("3"))
                .Default(3)
                .Help("1 - ANIOC_TRIGGER only starts regular conversion\n2 - ANIOC_TRIGGER only starts injected conversion\n3 - ANIOC_TRIGGER starts both regular and injected conversions");
        }

        if (Symbols.At32Adc5.Value && Symbols.At32HaveAdc5Dma.Value)
        {
            At32Adc5Dma = this.Config<bool>("AT32_ADC5_DMA")
                .Prompt("ADC5 DMA")
                .Default(false)
                .Help("If DMA is selected, then the ADC may be configured to support\nDMA transfer, which is necessary if multiple channels are read\nor if very high trigger frequencies are used.");
        }

        if (At32Adc5Dma.Value && !Symbols.At32HaveIpAdcV1Basic.Value)
        {
            At32Adc5DmaCfg = this.Config<int>("AT32_ADC5_DMA_CFG")
                .Prompt("ADC5 DMA configuration")
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Default(0)
                .Help("0 - ADC5 DMA in One Shot Mode, 1 - ADC5 DMA in Circular Mode");
        }

        if (Symbols.At32Adc1.Value)
        {
            At32Adc1InjectedChan = this.Config<int>("AT32_ADC1_INJECTED_CHAN")
                .Prompt("ADC1 injected channels")
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("4"))
                .Default(0)
                .Help("Support for ADC1 injected channels.");
        }

        if (Symbols.At32Adc2.Value)
        {
            At32Adc2InjectedChan = this.Config<int>("AT32_ADC2_INJECTED_CHAN")
                .Prompt("ADC2 injected channels")
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("4"))
                .Default(0)
                .Help("Support for ADC2 injected channels.");
        }

        if (Symbols.At32Adc3.Value)
        {
            At32Adc3InjectedChan = this.Config<int>("AT32_ADC3_INJECTED_CHAN")
                .Prompt("ADC3 injected channels")
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("4"))
                .Default(0)
                .Help("Support for ADC3 injected channels.");
        }

        if (Symbols.At32Adc4.Value)
        {
            At32Adc4InjectedChan = this.Config<int>("AT32_ADC4_INJECTED_CHAN")
                .Prompt("ADC4 injected channels")
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("4"))
                .Default(0)
                .Help("Support for ADC4 injected channels.");
        }

        if (Symbols.At32Adc5.Value)
        {
            At32Adc5InjectedChan = this.Config<int>("AT32_ADC5_INJECTED_CHAN")
                .Prompt("ADC5 injected channels")
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("4"))
                .Default(0)
                .Help("Support for ADC5 injected channels.");
        }

        if (Symbols.At32Adc1.Value && !Symbols.At32HaveAdc1Timer.Value)
        {
            At32Adc1Extsel = this.Config<bool>("AT32_ADC1_EXTSEL")
                .Prompt("ADC1 external trigger for regular group")
                .Default(false)
                .Help("Enable EXTSEL for ADC1.");
        }

        if (Symbols.At32Adc2.Value && !Symbols.At32HaveAdc2Timer.Value)
        {
            At32Adc2Extsel = this.Config<bool>("AT32_ADC2_EXTSEL")
                .Prompt("ADC2 external trigger for regular group")
                .Default(false)
                .Help("Enable EXTSEL for ADC2.");
        }

        if (Symbols.At32Adc3.Value && !Symbols.At32HaveAdc3Timer.Value)
        {
            At32Adc3Extsel = this.Config<bool>("AT32_ADC3_EXTSEL")
                .Prompt("ADC3 external trigger for regular group")
                .Default(false)
                .Help("Enable EXTSEL for ADC3.");
        }

        if (Symbols.At32Adc4.Value && !Symbols.At32HaveAdc4Timer.Value)
        {
            At32Adc4Extsel = this.Config<bool>("AT32_ADC4_EXTSEL")
                .Prompt("ADC4 external trigger for regular group")
                .Default(false)
                .Help("Enable EXTSEL for ADC4.");
        }

        if (Symbols.At32Adc5.Value && !Symbols.At32HaveAdc5Timer.Value)
        {
            At32Adc5Extsel = this.Config<bool>("AT32_ADC5_EXTSEL")
                .Prompt("ADC5 external trigger for regular group")
                .Default(false)
                .Help("Enable EXTSEL for ADC5.");
        }

        if (Symbols.At32Adc1.Value)
        {
            At32Adc1Jextsel = this.Config<bool>("AT32_ADC1_JEXTSEL")
                .Prompt("ADC1 external trigger for injected group")
                .Default(false)
                .Help("Enable JEXTSEL for ADC1.");
        }

        if (Symbols.At32Adc2.Value)
        {
            At32Adc2Jextsel = this.Config<bool>("AT32_ADC2_JEXTSEL")
                .Prompt("ADC2 external trigger for injected group")
                .Default(false)
                .Help("Enable JEXTSEL for ADC2.");
        }

        if (Symbols.At32Adc3.Value)
        {
            At32Adc3Jextsel = this.Config<bool>("AT32_ADC3_JEXTSEL")
                .Prompt("ADC3 external trigger for injected group")
                .Default(false)
                .Help("Enable JEXTSEL for ADC3.");
        }

        if (Symbols.At32Adc4.Value)
        {
            At32Adc4Jextsel = this.Config<bool>("AT32_ADC4_JEXTSEL")
                .Prompt("ADC4 external trigger for injected group")
                .Default(false)
                .Help("Enable JEXTSEL for ADC4.");
        }

        if (Symbols.At32Adc5.Value)
        {
            At32Adc5Jextsel = this.Config<bool>("AT32_ADC5_JEXTSEL")
                .Prompt("ADC5 external trigger for injected group")
                .Default(false)
                .Help("Enable JEXTSEL for ADC5.");
        }
    }
}

internal sealed class At32USArtConfigurationMenu : Menu
{
    public enum Usart1DriverConfiguration { Serialdriver, Value1wiredriver, Hciuart }
    public enum Usart2DriverConfiguration { Serialdriver, Value1wiredriver, Hciuart }
    public enum Usart3DriverConfiguration { Serialdriver, Value1wiredriver, Hciuart }
    public enum Uart4DriverConfiguration { Serialdriver, Value1wiredriver }
    public enum Uart5DriverConfiguration { Serialdriver, Value1wiredriver }
    public enum Usart6DriverConfiguration { Serialdriver, Value1wiredriver, Hciuart }
    public enum Uart7DriverConfiguration { Serialdriver, Value1wiredriver, Hciuart }
    public enum Uart8DriverConfiguration { Serialdriver, Value1wiredriver, Hciuart }
    public Choice<Usart1DriverConfiguration> SelectedUsart1DriverConfiguration { get; private set; } = null!;
    public Config<bool> Usart1Rs485 { get; private set; } = null!;
    public Config<int> Usart1Rs485DirPolarity { get; private set; } = null!;
    public Config<bool> Usart1Rxdma { get; private set; } = null!;
    public Config<bool> Usart1Txdma { get; private set; } = null!;
    public Config<int> At32Hciuart1Rxbufsize { get; private set; } = null!;
    public Config<int> At32Hciuart1Txbufsize { get; private set; } = null!;
    public Config<int> At32Hciuart1Baud { get; private set; } = null!;
    public Config<bool> At32Hciuart1Rxdma { get; private set; } = null!;
    public Choice<Usart2DriverConfiguration> SelectedUsart2DriverConfiguration { get; private set; } = null!;
    public Config<bool> Usart2Rs485 { get; private set; } = null!;
    public Config<int> Usart2Rs485DirPolarity { get; private set; } = null!;
    public Config<bool> Usart2Rxdma { get; private set; } = null!;
    public Config<bool> Usart2Txdma { get; private set; } = null!;
    public Config<int> At32Hciuart2Rxbufsize { get; private set; } = null!;
    public Config<int> At32Hciuart2Txbufsize { get; private set; } = null!;
    public Config<int> At32Hciuart2Baud { get; private set; } = null!;
    public Config<bool> At32Hciuart2Rxdma { get; private set; } = null!;
    public Choice<Usart3DriverConfiguration> SelectedUsart3DriverConfiguration { get; private set; } = null!;
    public Config<bool> Usart3Rs485 { get; private set; } = null!;
    public Config<int> Usart3Rs485DirPolarity { get; private set; } = null!;
    public Config<bool> Usart3Rxdma { get; private set; } = null!;
    public Config<bool> Usart3Txdma { get; private set; } = null!;
    public Config<int> At32Hciuart3Rxbufsize { get; private set; } = null!;
    public Config<int> At32Hciuart3Txbufsize { get; private set; } = null!;
    public Config<int> At32Hciuart3Baud { get; private set; } = null!;
    public Config<bool> At32Hciuart3Rxdma { get; private set; } = null!;
    public Choice<Uart4DriverConfiguration> SelectedUart4DriverConfiguration { get; private set; } = null!;
    public Config<bool> Uart4Rs485 { get; private set; } = null!;
    public Config<int> Uart4Rs485DirPolarity { get; private set; } = null!;
    public Config<bool> Uart4Rxdma { get; private set; } = null!;
    public Config<bool> Uart4Txdma { get; private set; } = null!;
    public Choice<Uart5DriverConfiguration> SelectedUart5DriverConfiguration { get; private set; } = null!;
    public Config<bool> Uart5Rs485 { get; private set; } = null!;
    public Config<int> Uart5Rs485DirPolarity { get; private set; } = null!;
    public Config<bool> Uart5Rxdma { get; private set; } = null!;
    public Config<bool> Uart5Txdma { get; private set; } = null!;
    public Choice<Usart6DriverConfiguration> SelectedUsart6DriverConfiguration { get; private set; } = null!;
    public Config<bool> Usart6Rs485 { get; private set; } = null!;
    public Config<int> Usart6Rs485DirPolarity { get; private set; } = null!;
    public Config<bool> Usart6Rxdma { get; private set; } = null!;
    public Config<bool> Usart6Txdma { get; private set; } = null!;
    public Config<int> At32Hciuart6Rxbufsize { get; private set; } = null!;
    public Config<int> At32Hciuart6Txbufsize { get; private set; } = null!;
    public Config<int> At32Hciuart6Baud { get; private set; } = null!;
    public Config<bool> At32Hciuart6Rxdma { get; private set; } = null!;
    public Choice<Uart7DriverConfiguration> SelectedUart7DriverConfiguration { get; private set; } = null!;
    public Config<bool> Uart7Rs485 { get; private set; } = null!;
    public Config<int> Uart7Rs485DirPolarity { get; private set; } = null!;
    public Config<bool> Uart7Rxdma { get; private set; } = null!;
    public Config<bool> Uart7Txdma { get; private set; } = null!;
    public Config<int> At32Hciuart7Rxbufsize { get; private set; } = null!;
    public Config<int> At32Hciuart7Txbufsize { get; private set; } = null!;
    public Config<int> At32Hciuart7Baud { get; private set; } = null!;
    public Config<bool> At32Hciuart7Rxdma { get; private set; } = null!;
    public Choice<Uart8DriverConfiguration> SelectedUart8DriverConfiguration { get; private set; } = null!;
    public Config<bool> Uart8Rs485 { get; private set; } = null!;
    public Config<int> Uart8Rs485DirPolarity { get; private set; } = null!;
    public Config<bool> Uart8Rxdma { get; private set; } = null!;
    public Config<bool> Uart8Txdma { get; private set; } = null!;
    public Config<int> At32Hciuart8Rxbufsize { get; private set; } = null!;
    public Config<int> At32Hciuart8Txbufsize { get; private set; } = null!;
    public Config<int> At32Hciuart8Baud { get; private set; } = null!;
    public Config<bool> At32Hciuart8Rxdma { get; private set; } = null!;
    public At32SerialDriverConfigurationMenu SerialDriverConfiguration { get; private set; } = null!;
    public At32HciUartDriverConfigurationMenu HciUartDriverConfiguration { get; private set; } = null!;
    public Config<int> At32PmSerialActivity { get; private set; } = null!;

    internal At32USArtConfigurationMenu() : base("U[S]ART Configuration")
    {
        this.Comment("U[S]ART Device Configuration");

        if (Symbols.At32Usart1.Value)
        {
            SelectedUsart1DriverConfiguration = this.Choice<Usart1DriverConfiguration>(choice =>
            {
                choice.Prompt("USART1 Driver Configuration");
                choice.Default(Usart1DriverConfiguration.Serialdriver);

                choice.Option(Usart1DriverConfiguration.Serialdriver, "AT32_USART1_SERIALDRIVER", "Standard serial driver");
                if (choice.Is(Usart1DriverConfiguration.Serialdriver))
                {
                    Symbols.Usart1Serialdriver.Value = true;
                    Symbols.ArchHaveSerialTermios.Value = true;
                    Symbols.At32Serialdriver.Value = true;
                }

                choice.Option(Usart1DriverConfiguration.Value1wiredriver, "AT32_USART1_1WIREDRIVER", "1-Wire driver");
                if (choice.Is(Usart1DriverConfiguration.Value1wiredriver))
                {
                    Symbols.At321Wiredriver.Value = true;
                }

                if (Symbols.WirelessBluetooth.Value)
                {
                    choice.Option(Usart1DriverConfiguration.Hciuart, "AT32_USART1_HCIUART", "Bluetooth HCI-UART");
                    if (choice.Is(Usart1DriverConfiguration.Hciuart))
                    {
                        Symbols.At32Hciuart.Value = true;
                    }
                }
            });
        }

        if (SelectedUsart1DriverConfiguration.Is(Usart1DriverConfiguration.Serialdriver))
        {
            Usart1Rs485 = this.Config<bool>("USART1_RS485")
                .Prompt("RS-485 on USART1")
                .Default(false)
                .Help("Enable RS-485 interface on USART1. Your board config will have to\nprovide GPIO_USART1_RS485_DIR pin definition. Currently it cannot be\nused with USART1_RXDMA.");

            if (Usart1Rs485.Value)
            {
                Usart1Rs485DirPolarity = this.Config<int>("USART1_RS485_DIR_POLARITY")
                    .Prompt("USART1 RS-485 DIR pin polarity")
                    .Default(1)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                    .Help("Polarity of DIR pin for RS-485 on USART1. Set to state on DIR pin which\nenables TX (0 - low / nTXEN, 1 - high / TXEN).");
            }

            if (Symbols.At32Dma1.Value || Symbols.At32Dma2.Value)
            {
                Usart1Rxdma = this.Config<bool>("USART1_RXDMA")
                    .Prompt("USART1 Rx DMA")
                    .Default(false)
                    .Help("In high data rate usage, Rx DMA may eliminate Rx overrun errors");
                if (Symbols.Usart1Rxdma.Value)
                {
                    Symbols.At32UsartRxdma.Value = true;
                }
            }

            if (Symbols.At32Dma1.Value || Symbols.At32Dma2.Value)
            {
                Usart1Txdma = this.Config<bool>("USART1_TXDMA")
                    .Prompt("USART1 Tx DMA")
                    .Default(false)
                    .Help("In high data rate usage, Tx DMA may reduce CPU load");
                if (Symbols.Usart1Txdma.Value)
                {
                    Symbols.At32UsartTxdma.Raw = "y";
                }
            }
        }

        if (SelectedUsart1DriverConfiguration.Is(Usart1DriverConfiguration.Hciuart))
        {
            At32Hciuart1Rxbufsize = this.Config<int>("AT32_HCIUART1_RXBUFSIZE")
                .Prompt("HCI UART1 Rx buffer size")
                .Default(80)
                .Help("Characters are buffered as they are received. This specifies\nthe size of the receive buffer.  Ideally this should be at least\nthe size of the largest frame that can be received");

            At32Hciuart1Txbufsize = this.Config<int>("AT32_HCIUART1_TXBUFSIZE")
                .Prompt("HCI UART1 Transmit buffer size")
                .Default(80)
                .Help("Characters are buffered before being sent.  This specifies\nthe size of the transmit buffer.  Ideally this should be at least\nthe size of the largest frame that can be sent");

            At32Hciuart1Baud = this.Config<int>("AT32_HCIUART1_BAUD")
                .Prompt("HCI UART1 initial BAUD rate")
                .Default(115200)
                .Help("The configured initial BAUD of the HCIR USART used during bringup.\nIn most cases this initial rate can be increased by the upper half\nHCI UART driver using vendor-specifi HCI UART commands.");

            if (Symbols.At32Dma1.Value || Symbols.At32Dma2.Value)
            {
                At32Hciuart1Rxdma = this.Config<bool>("AT32_HCIUART1_RXDMA")
                    .Prompt("HCI UART1 Rx DMA")
                    .Default(false)
                    .Help("In high data rate usage, Rx DMA may eliminate Rx overrun errors");
                if (Symbols.At32Hciuart1Rxdma.Value)
                {
                    Symbols.At32HciuartRxdma.Value = true;
                }
            }
        }

        if (Symbols.At32Usart2.Value)
        {
            SelectedUsart2DriverConfiguration = this.Choice<Usart2DriverConfiguration>(choice =>
            {
                choice.Prompt("USART2 Driver Configuration");
                choice.Default(Usart2DriverConfiguration.Serialdriver);

                choice.Option(Usart2DriverConfiguration.Serialdriver, "AT32_USART2_SERIALDRIVER", "Standard serial driver");
                if (choice.Is(Usart2DriverConfiguration.Serialdriver))
                {
                    Symbols.Usart2Serialdriver.Value = true;
                    Symbols.ArchHaveSerialTermios.Value = true;
                    Symbols.At32Serialdriver.Value = true;
                }

                choice.Option(Usart2DriverConfiguration.Value1wiredriver, "AT32_USART2_1WIREDRIVER", "1-Wire driver");
                if (choice.Is(Usart2DriverConfiguration.Value1wiredriver))
                {
                    Symbols.At321Wiredriver.Value = true;
                }

                if (Symbols.WirelessBluetooth.Value)
                {
                    choice.Option(Usart2DriverConfiguration.Hciuart, "AT32_USART2_HCIUART", "Bluetooth HCI-UART");
                    if (choice.Is(Usart2DriverConfiguration.Hciuart))
                    {
                        Symbols.At32Hciuart.Value = true;
                    }
                }
            });
        }

        if (SelectedUsart2DriverConfiguration.Is(Usart2DriverConfiguration.Serialdriver))
        {
            Usart2Rs485 = this.Config<bool>("USART2_RS485")
                .Prompt("RS-485 on USART2")
                .Default(false)
                .Help("Enable RS-485 interface on USART2. Your board config will have to\nprovide GPIO_USART2_RS485_DIR pin definition. Currently it cannot be\nused with USART2_RXDMA.");

            if (Usart2Rs485.Value)
            {
                Usart2Rs485DirPolarity = this.Config<int>("USART2_RS485_DIR_POLARITY")
                    .Prompt("USART2 RS-485 DIR pin polarity")
                    .Default(1)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                    .Help("Polarity of DIR pin for RS-485 on USART2. Set to state on DIR pin which\nenables TX (0 - low / nTXEN, 1 - high / TXEN).");
            }

            if (Symbols.At32Dma1.Value)
            {
                Usart2Rxdma = this.Config<bool>("USART2_RXDMA")
                    .Prompt("USART2 Rx DMA")
                    .Default(false)
                    .Help("In high data rate usage, Rx DMA may eliminate Rx overrun errors");
                if (Symbols.Usart2Rxdma.Value)
                {
                    Symbols.At32UsartRxdma.Value = true;
                }
            }

            if (Symbols.At32Dma1.Value)
            {
                Usart2Txdma = this.Config<bool>("USART2_TXDMA")
                    .Prompt("USART2 Tx DMA")
                    .Default(false)
                    .Help("In high data rate usage, Tx DMA may reduce CPU load");
                if (Symbols.Usart2Txdma.Value)
                {
                    Symbols.At32UsartTxdma.Raw = "y";
                }
            }
        }

        if (SelectedUsart2DriverConfiguration.Is(Usart2DriverConfiguration.Hciuart))
        {
            At32Hciuart2Rxbufsize = this.Config<int>("AT32_HCIUART2_RXBUFSIZE")
                .Prompt("HCI UART2 Rx buffer size")
                .Default(80)
                .Help("Characters are buffered as they are received. This specifies\nthe size of the receive buffer.  Ideally this should be at least\nthe size of the largest frame that can be received");

            At32Hciuart2Txbufsize = this.Config<int>("AT32_HCIUART2_TXBUFSIZE")
                .Prompt("HCI UART2 Transmit buffer size")
                .Default(80)
                .Help("Characters are buffered before being sent.  This specifies\nthe size of the transmit buffer.  Ideally this should be at least\nthe size of the largest frame that can be sent");

            At32Hciuart2Baud = this.Config<int>("AT32_HCIUART2_BAUD")
                .Prompt("HCI UART2 initial BAUD rate")
                .Default(115200)
                .Help("The configured initial BAUD of the HCIR USART used during bringup.\nIn most cases this initial rate can be increased by the upper half\nHCI UART driver using vendor-specifi HCI UART commands.");

            if (Symbols.At32Dma1.Value)
            {
                At32Hciuart2Rxdma = this.Config<bool>("AT32_HCIUART2_RXDMA")
                    .Prompt("HCI UART2 Rx DMA")
                    .Default(false)
                    .Help("In high data rate usage, Rx DMA may eliminate Rx overrun errors");
                if (Symbols.At32Hciuart2Rxdma.Value)
                {
                    Symbols.At32HciuartRxdma.Value = true;
                }
            }
        }

        if (Symbols.At32Usart3.Value)
        {
            SelectedUsart3DriverConfiguration = this.Choice<Usart3DriverConfiguration>(choice =>
            {
                choice.Prompt("USART3 Driver Configuration");
                choice.Default(Usart3DriverConfiguration.Serialdriver);

                choice.Option(Usart3DriverConfiguration.Serialdriver, "AT32_USART3_SERIALDRIVER", "Standard serial driver");
                if (choice.Is(Usart3DriverConfiguration.Serialdriver))
                {
                    Symbols.Usart3Serialdriver.Value = true;
                    Symbols.ArchHaveSerialTermios.Value = true;
                    Symbols.At32Serialdriver.Value = true;
                }

                choice.Option(Usart3DriverConfiguration.Value1wiredriver, "AT32_USART3_1WIREDRIVER", "1-Wire driver");
                if (choice.Is(Usart3DriverConfiguration.Value1wiredriver))
                {
                    Symbols.At321Wiredriver.Value = true;
                }

                if (Symbols.WirelessBluetooth.Value)
                {
                    choice.Option(Usart3DriverConfiguration.Hciuart, "AT32_USART3_HCIUART", "Bluetooth HCI-UART");
                    if (choice.Is(Usart3DriverConfiguration.Hciuart))
                    {
                        Symbols.At32Hciuart.Value = true;
                    }
                }
            });
        }

        if (SelectedUsart3DriverConfiguration.Is(Usart3DriverConfiguration.Serialdriver))
        {
            Usart3Rs485 = this.Config<bool>("USART3_RS485")
                .Prompt("RS-485 on USART3")
                .Default(false)
                .Help("Enable RS-485 interface on USART3. Your board config will have to\nprovide GPIO_USART3_RS485_DIR pin definition. Currently it cannot be\nused with USART3_RXDMA.");

            if (Usart3Rs485.Value)
            {
                Usart3Rs485DirPolarity = this.Config<int>("USART3_RS485_DIR_POLARITY")
                    .Prompt("USART3 RS-485 DIR pin polarity")
                    .Default(1)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                    .Help("Polarity of DIR pin for RS-485 on USART3. Set to state on DIR pin which\nenables TX (0 - low / nTXEN, 1 - high / TXEN).");
            }

            if (Symbols.At32Dma1.Value)
            {
                Usart3Rxdma = this.Config<bool>("USART3_RXDMA")
                    .Prompt("USART3 Rx DMA")
                    .Default(false)
                    .Help("In high data rate usage, Rx DMA may eliminate Rx overrun errors");
                if (Symbols.Usart3Rxdma.Value)
                {
                    Symbols.At32UsartRxdma.Value = true;
                }
            }

            if (Symbols.At32Dma1.Value)
            {
                Usart3Txdma = this.Config<bool>("USART3_TXDMA")
                    .Prompt("USART3 Tx DMA")
                    .Default(false)
                    .Help("In high data rate usage, Tx DMA may reduce CPU load");
                if (Symbols.Usart3Txdma.Value)
                {
                    Symbols.At32UsartTxdma.Raw = "y";
                }
            }
        }

        if (SelectedUsart3DriverConfiguration.Is(Usart3DriverConfiguration.Hciuart))
        {
            At32Hciuart3Rxbufsize = this.Config<int>("AT32_HCIUART3_RXBUFSIZE")
                .Prompt("HCI UART3 Rx buffer size")
                .Default(80)
                .Help("Characters are buffered as they are received. This specifies\nthe size of the receive buffer.  Ideally this should be at least\nthe size of the largest frame that can be received");

            At32Hciuart3Txbufsize = this.Config<int>("AT32_HCIUART3_TXBUFSIZE")
                .Prompt("HCI UART3 Transmit buffer size")
                .Default(80)
                .Help("Characters are buffered before being sent.  This specifies\nthe size of the transmit buffer.  Ideally this should be at least\nthe size of the largest frame that can be sent");

            At32Hciuart3Baud = this.Config<int>("AT32_HCIUART3_BAUD")
                .Prompt("HCI UART3 initial BAUD rate")
                .Default(115200)
                .Help("The configured initial BAUD of the HCIR USART used during bringup.\nIn most cases this initial rate can be increased by the upper half\nHCI UART driver using vendor-specifi HCI UART commands.");

            if (Symbols.At32Dma1.Value)
            {
                At32Hciuart3Rxdma = this.Config<bool>("AT32_HCIUART3_RXDMA")
                    .Prompt("HCI UART3 Rx DMA")
                    .Default(false)
                    .Help("In high data rate usage, Rx DMA may eliminate Rx overrun errors");
                if (Symbols.At32Hciuart3Rxdma.Value)
                {
                    Symbols.At32HciuartRxdma.Value = true;
                }
            }
        }

        if (Symbols.At32Uart4.Value)
        {
            SelectedUart4DriverConfiguration = this.Choice<Uart4DriverConfiguration>(choice =>
            {
                choice.Prompt("UART4 Driver Configuration");
                choice.Default(Uart4DriverConfiguration.Serialdriver);

                choice.Option(Uart4DriverConfiguration.Serialdriver, "AT32_UART4_SERIALDRIVER", "Standard serial driver");
                if (choice.Is(Uart4DriverConfiguration.Serialdriver))
                {
                    Symbols.Uart4Serialdriver.Value = true;
                    Symbols.ArchHaveSerialTermios.Value = true;
                    Symbols.At32Serialdriver.Value = true;
                }

                choice.Option(Uart4DriverConfiguration.Value1wiredriver, "AT32_UART4_1WIREDRIVER", "1-Wire driver");
                if (choice.Is(Uart4DriverConfiguration.Value1wiredriver))
                {
                    Symbols.At321Wiredriver.Value = true;
                }
            });
        }

        if (SelectedUart4DriverConfiguration.Is(Uart4DriverConfiguration.Serialdriver))
        {
            Uart4Rs485 = this.Config<bool>("UART4_RS485")
                .Prompt("RS-485 on UART4")
                .Default(false)
                .Help("Enable RS-485 interface on UART4. Your board config will have to\nprovide GPIO_UART4_RS485_DIR pin definition. Currently it cannot be\nused with UART4_RXDMA.");

            if (Uart4Rs485.Value)
            {
                Uart4Rs485DirPolarity = this.Config<int>("UART4_RS485_DIR_POLARITY")
                    .Prompt("UART4 RS-485 DIR pin polarity")
                    .Default(1)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                    .Help("Polarity of DIR pin for RS-485 on UART4. Set to state on DIR pin which\nenables TX (0 - low / nTXEN, 1 - high / TXEN).");
            }

            if (Symbols.At32Dma1.Value)
            {
                Uart4Rxdma = this.Config<bool>("UART4_RXDMA")
                    .Prompt("UART4 Rx DMA")
                    .Default(false)
                    .Help("In high data rate usage, Rx DMA may eliminate Rx overrun errors");
                if (Symbols.Uart4Rxdma.Value)
                {
                    Symbols.At32UsartRxdma.Value = true;
                }
            }

            if (Symbols.At32Dma1.Value)
            {
                Uart4Txdma = this.Config<bool>("UART4_TXDMA")
                    .Prompt("UART4 Tx DMA")
                    .Default(false)
                    .Help("In high data rate usage, Tx DMA may reduce CPU load");
                if (Symbols.Uart4Txdma.Value)
                {
                    Symbols.At32UsartTxdma.Raw = "y";
                }
            }
        }

        if (Symbols.At32Uart5.Value)
        {
            SelectedUart5DriverConfiguration = this.Choice<Uart5DriverConfiguration>(choice =>
            {
                choice.Prompt("UART5 Driver Configuration");
                choice.Default(Uart5DriverConfiguration.Serialdriver);

                choice.Option(Uart5DriverConfiguration.Serialdriver, "AT32_UART5_SERIALDRIVER", "Standard serial driver");
                if (choice.Is(Uart5DriverConfiguration.Serialdriver))
                {
                    Symbols.Uart5Serialdriver.Value = true;
                    Symbols.ArchHaveSerialTermios.Value = true;
                    Symbols.At32Serialdriver.Value = true;
                }

                choice.Option(Uart5DriverConfiguration.Value1wiredriver, "AT32_UART5_1WIREDRIVER", "1-Wire driver");
                if (choice.Is(Uart5DriverConfiguration.Value1wiredriver))
                {
                    Symbols.At321Wiredriver.Value = true;
                }
            });
        }

        if (SelectedUart5DriverConfiguration.Is(Uart5DriverConfiguration.Serialdriver))
        {
            Uart5Rs485 = this.Config<bool>("UART5_RS485")
                .Prompt("RS-485 on UART5")
                .Default(false)
                .Help("Enable RS-485 interface on UART5. Your board config will have to\nprovide GPIO_UART5_RS485_DIR pin definition. Currently it cannot be\nused with UART5_RXDMA.");

            if (Uart5Rs485.Value)
            {
                Uart5Rs485DirPolarity = this.Config<int>("UART5_RS485_DIR_POLARITY")
                    .Prompt("UART5 RS-485 DIR pin polarity")
                    .Default(1)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                    .Help("Polarity of DIR pin for RS-485 on UART5. Set to state on DIR pin which\nenables TX (0 - low / nTXEN, 1 - high / TXEN).");
            }

            if (Symbols.At32Dma1.Value)
            {
                Uart5Rxdma = this.Config<bool>("UART5_RXDMA")
                    .Prompt("UART5 Rx DMA")
                    .Default(false)
                    .Help("In high data rate usage, Rx DMA may eliminate Rx overrun errors");
                if (Symbols.Uart5Rxdma.Value)
                {
                    Symbols.At32UsartRxdma.Value = true;
                }
            }

            if (Symbols.At32Dma1.Value)
            {
                Uart5Txdma = this.Config<bool>("UART5_TXDMA")
                    .Prompt("UART5 Tx DMA")
                    .Default(false)
                    .Help("In high data rate usage, Tx DMA may reduce CPU load");
                if (Symbols.Uart5Txdma.Value)
                {
                    Symbols.At32UsartTxdma.Raw = "y";
                }
            }
        }

        if (Symbols.At32Usart6.Value)
        {
            SelectedUsart6DriverConfiguration = this.Choice<Usart6DriverConfiguration>(choice =>
            {
                choice.Prompt("USART6 Driver Configuration");
                choice.Default(Usart6DriverConfiguration.Serialdriver);

                choice.Option(Usart6DriverConfiguration.Serialdriver, "AT32_USART6_SERIALDRIVER", "Standard serial driver");
                if (choice.Is(Usart6DriverConfiguration.Serialdriver))
                {
                    Symbols.Usart6Serialdriver.Value = true;
                    Symbols.ArchHaveSerialTermios.Value = true;
                    Symbols.At32Serialdriver.Value = true;
                }

                choice.Option(Usart6DriverConfiguration.Value1wiredriver, "AT32_USART6_1WIREDRIVER", "1-Wire driver");
                if (choice.Is(Usart6DriverConfiguration.Value1wiredriver))
                {
                    Symbols.At321Wiredriver.Value = true;
                }

                if (Symbols.WirelessBluetooth.Value)
                {
                    choice.Option(Usart6DriverConfiguration.Hciuart, "AT32_USART6_HCIUART", "Bluetooth HCI-UART");
                    if (choice.Is(Usart6DriverConfiguration.Hciuart))
                    {
                        Symbols.At32Hciuart.Value = true;
                    }
                }
            });
        }

        if (SelectedUsart6DriverConfiguration.Is(Usart6DriverConfiguration.Serialdriver))
        {
            Usart6Rs485 = this.Config<bool>("USART6_RS485")
                .Prompt("RS-485 on USART6")
                .Default(false)
                .Help("Enable RS-485 interface on USART6. Your board config will have to\nprovide GPIO_USART6_RS485_DIR pin definition. Currently it cannot be\nused with USART6_RXDMA.");

            if (Usart6Rs485.Value)
            {
                Usart6Rs485DirPolarity = this.Config<int>("USART6_RS485_DIR_POLARITY")
                    .Prompt("USART6 RS-485 DIR pin polarity")
                    .Default(1)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                    .Help("Polarity of DIR pin for RS-485 on USART6. Set to state on DIR pin which\nenables TX (0 - low / nTXEN, 1 - high / TXEN).");
            }

            if (Symbols.At32Dma2.Value)
            {
                Usart6Rxdma = this.Config<bool>("USART6_RXDMA")
                    .Prompt("USART6 Rx DMA")
                    .Default(false)
                    .Help("In high data rate usage, Rx DMA may eliminate Rx overrun errors");
                if (Symbols.Usart6Rxdma.Value)
                {
                    Symbols.At32UsartRxdma.Value = true;
                }
            }

            if (Symbols.At32Dma2.Value)
            {
                Usart6Txdma = this.Config<bool>("USART6_TXDMA")
                    .Prompt("USART6 Tx DMA")
                    .Default(false)
                    .Help("In high data rate usage, Tx DMA may reduce CPU load");
                if (Symbols.Usart6Txdma.Value)
                {
                    Symbols.At32UsartTxdma.Raw = "y";
                }
            }
        }

        if (SelectedUsart6DriverConfiguration.Is(Usart6DriverConfiguration.Hciuart))
        {
            At32Hciuart6Rxbufsize = this.Config<int>("AT32_HCIUART6_RXBUFSIZE")
                .Prompt("HCI UART6 Rx buffer size")
                .Default(80)
                .Help("Characters are buffered as they are received. This specifies\nthe size of the receive buffer.  Ideally this should be at least\nthe size of the largest frame that can be received");

            At32Hciuart6Txbufsize = this.Config<int>("AT32_HCIUART6_TXBUFSIZE")
                .Prompt("HCI UART6 Transmit buffer size")
                .Default(80)
                .Help("Characters are buffered before being sent.  This specifies\nthe size of the transmit buffer.  Ideally this should be at least\nthe size of the largest frame that can be sent");

            At32Hciuart6Baud = this.Config<int>("AT32_HCIUART6_BAUD")
                .Prompt("HCI UART6 initial BAUD rate")
                .Default(115200)
                .Help("The configured initial BAUD of the HCIR USART used during bringup.\nIn most cases this initial rate can be increased by the upper half\nHCI UART driver using vendor-specifi HCI UART commands.");

            if (Symbols.At32Dma1.Value)
            {
                At32Hciuart6Rxdma = this.Config<bool>("AT32_HCIUART6_RXDMA")
                    .Prompt("HCI UART6 Rx DMA")
                    .Default(false)
                    .Help("In high data rate usage, Rx DMA may eliminate Rx overrun errors");
                if (Symbols.At32Hciuart6Rxdma.Value)
                {
                    Symbols.At32HciuartRxdma.Value = true;
                }
            }
        }

        if (Symbols.At32Uart7.Value)
        {
            SelectedUart7DriverConfiguration = this.Choice<Uart7DriverConfiguration>(choice =>
            {
                choice.Prompt("UART7 Driver Configuration");
                choice.Default(Uart7DriverConfiguration.Serialdriver);

                choice.Option(Uart7DriverConfiguration.Serialdriver, "AT32_UART7_SERIALDRIVER", "Standard serial driver");
                if (choice.Is(Uart7DriverConfiguration.Serialdriver))
                {
                    Symbols.Uart7Serialdriver.Value = true;
                    Symbols.ArchHaveSerialTermios.Value = true;
                    Symbols.At32Serialdriver.Value = true;
                }

                choice.Option(Uart7DriverConfiguration.Value1wiredriver, "AT32_UART7_1WIREDRIVER", "1-Wire driver");
                if (choice.Is(Uart7DriverConfiguration.Value1wiredriver))
                {
                    Symbols.At321Wiredriver.Value = true;
                }

                if (Symbols.WirelessBluetooth.Value)
                {
                    choice.Option(Uart7DriverConfiguration.Hciuart, "AT32_UART7_HCIUART", "Bluetooth HCI-UART");
                    if (choice.Is(Uart7DriverConfiguration.Hciuart))
                    {
                        Symbols.At32Hciuart.Value = true;
                    }
                }
            });
        }

        if (SelectedUart7DriverConfiguration.Is(Uart7DriverConfiguration.Serialdriver))
        {
            Uart7Rs485 = this.Config<bool>("UART7_RS485")
                .Prompt("RS-485 on UART7")
                .Default(false)
                .Help("Enable RS-485 interface on UART7. Your board config will have to\nprovide GPIO_UART7_RS485_DIR pin definition. Currently it cannot be\nused with UART7_RXDMA.");

            if (Uart7Rs485.Value)
            {
                Uart7Rs485DirPolarity = this.Config<int>("UART7_RS485_DIR_POLARITY")
                    .Prompt("UART7 RS-485 DIR pin polarity")
                    .Default(1)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                    .Help("Polarity of DIR pin for RS-485 on UART7. Set to state on DIR pin which\nenables TX (0 - low / nTXEN, 1 - high / TXEN).");
            }

            if (Symbols.At32Dma1.Value)
            {
                Uart7Rxdma = this.Config<bool>("UART7_RXDMA")
                    .Prompt("UART7 Rx DMA")
                    .Default(false)
                    .Help("In high data rate usage, Rx DMA may eliminate Rx overrun errors");
                if (Symbols.Uart7Rxdma.Value)
                {
                    Symbols.At32UsartRxdma.Value = true;
                }
            }

            if (Symbols.At32Dma1.Value)
            {
                Uart7Txdma = this.Config<bool>("UART7_TXDMA")
                    .Prompt("UART7 Tx DMA")
                    .Default(false)
                    .Help("In high data rate usage, Tx DMA may reduce CPU load");
                if (Symbols.Uart7Txdma.Value)
                {
                    Symbols.At32UsartTxdma.Raw = "y";
                }
            }
        }

        if (SelectedUart7DriverConfiguration.Is(Uart7DriverConfiguration.Hciuart))
        {
            At32Hciuart7Rxbufsize = this.Config<int>("AT32_HCIUART7_RXBUFSIZE")
                .Prompt("HCI UART7 Rx buffer size")
                .Default(80)
                .Help("Characters are buffered as they are received. This specifies\nthe size of the receive buffer.  Ideally this should be at least\nthe size of the largest frame that can be received");

            At32Hciuart7Txbufsize = this.Config<int>("AT32_HCIUART7_TXBUFSIZE")
                .Prompt("HCI UART7 Transmit buffer size")
                .Default(80)
                .Help("Characters are buffered before being sent.  This specifies\nthe size of the transmit buffer.  Ideally this should be at least\nthe size of the largest frame that can be sent");

            At32Hciuart7Baud = this.Config<int>("AT32_HCIUART7_BAUD")
                .Prompt("HCI UART7 initial BAUD rate")
                .Default(115200)
                .Help("The configured initial BAUD of the HCIR USART used during bringup.\nIn most cases this initial rate can be increased by the upper half\nHCI UART driver using vendor-specifi HCI UART commands.");

            if (Symbols.At32Dma2.Value)
            {
                At32Hciuart7Rxdma = this.Config<bool>("AT32_HCIUART7_RXDMA")
                    .Prompt("HCI UART7 Rx DMA")
                    .Default(false)
                    .Help("In high data rate usage, Rx DMA may eliminate Rx overrun errors");
                if (Symbols.At32Hciuart7Rxdma.Value)
                {
                    Symbols.At32HciuartRxdma.Value = true;
                }
            }
        }

        if (Symbols.At32Uart8.Value)
        {
            SelectedUart8DriverConfiguration = this.Choice<Uart8DriverConfiguration>(choice =>
            {
                choice.Prompt("UART8 Driver Configuration");
                choice.Default(Uart8DriverConfiguration.Serialdriver);

                choice.Option(Uart8DriverConfiguration.Serialdriver, "AT32_UART8_SERIALDRIVER", "Standard serial driver");
                if (choice.Is(Uart8DriverConfiguration.Serialdriver))
                {
                    Symbols.Uart8Serialdriver.Value = true;
                    Symbols.ArchHaveSerialTermios.Value = true;
                    Symbols.At32Serialdriver.Value = true;
                }

                choice.Option(Uart8DriverConfiguration.Value1wiredriver, "AT32_UART8_1WIREDRIVER", "1-Wire driver");
                if (choice.Is(Uart8DriverConfiguration.Value1wiredriver))
                {
                    Symbols.At321Wiredriver.Value = true;
                }

                if (Symbols.WirelessBluetooth.Value)
                {
                    choice.Option(Uart8DriverConfiguration.Hciuart, "AT32_UART8_HCIUART", "Bluetooth HCI-UART");
                    if (choice.Is(Uart8DriverConfiguration.Hciuart))
                    {
                        Symbols.At32Hciuart.Value = true;
                    }
                }
            });
        }

        if (SelectedUart8DriverConfiguration.Is(Uart8DriverConfiguration.Serialdriver))
        {
            Uart8Rs485 = this.Config<bool>("UART8_RS485")
                .Prompt("RS-485 on UART8")
                .Default(false)
                .Help("Enable RS-485 interface on UART8. Your board config will have to\nprovide GPIO_UART8_RS485_DIR pin definition. Currently it cannot be\nused with UART8_RXDMA.");

            if (Uart8Rs485.Value)
            {
                Uart8Rs485DirPolarity = this.Config<int>("UART8_RS485_DIR_POLARITY")
                    .Prompt("UART8 RS-485 DIR pin polarity")
                    .Default(1)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                    .Help("Polarity of DIR pin for RS-485 on UART8. Set to state on DIR pin which\nenables TX (0 - low / nTXEN, 1 - high / TXEN).");
            }

            if (Symbols.At32Dma1.Value)
            {
                Uart8Rxdma = this.Config<bool>("UART8_RXDMA")
                    .Prompt("UART8 Rx DMA")
                    .Default(false)
                    .Help("In high data rate usage, Rx DMA may eliminate Rx overrun errors");
                if (Symbols.Uart8Rxdma.Value)
                {
                    Symbols.At32UsartRxdma.Value = true;
                }
            }

            if (Symbols.At32Dma1.Value)
            {
                Uart8Txdma = this.Config<bool>("UART8_TXDMA")
                    .Prompt("UART8 Tx DMA")
                    .Default(false)
                    .Help("In high data rate usage, Tx DMA may reduce CPU load");
                if (Symbols.Uart8Txdma.Value)
                {
                    Symbols.At32UsartTxdma.Raw = "y";
                }
            }
        }

        if (SelectedUart8DriverConfiguration.Is(Uart8DriverConfiguration.Hciuart))
        {
            At32Hciuart8Rxbufsize = this.Config<int>("AT32_HCIUART8_RXBUFSIZE")
                .Prompt("HCI UART8 Rx buffer size")
                .Default(80)
                .Help("Characters are buffered as they are received. This specifies\nthe size of the receive buffer.  Ideally this should be at least\nthe size of the largest frame that can be received");

            At32Hciuart8Txbufsize = this.Config<int>("AT32_HCIUART8_TXBUFSIZE")
                .Prompt("HCI UART8 Transmit buffer size")
                .Default(80)
                .Help("Characters are buffered before being sent.  This specifies\nthe size of the transmit buffer.  Ideally this should be at least\nthe size of the largest frame that can be sent");

            At32Hciuart8Baud = this.Config<int>("AT32_HCIUART8_BAUD")
                .Prompt("HCI UART8 initial BAUD rate")
                .Default(115200)
                .Help("The configured initial BAUD of the HCIR USART used during bringup.\nIn most cases this initial rate can be increased by the upper half\nHCI UART driver using vendor-specifi HCI UART commands.");

            if (Symbols.At32Dma2.Value)
            {
                At32Hciuart8Rxdma = this.Config<bool>("AT32_HCIUART8_RXDMA")
                    .Prompt("HCI UART8 Rx DMA")
                    .Default(false)
                    .Help("In high data rate usage, Rx DMA may eliminate Rx overrun errors");
                if (Symbols.At32Hciuart8Rxdma.Value)
                {
                    Symbols.At32HciuartRxdma.Value = true;
                }
            }
        }

        if (Symbols.At32Serialdriver.Value)
        {
            SerialDriverConfiguration = this.Add(new At32SerialDriverConfigurationMenu());
        }

        if (Symbols.At32Serialdriver.Value)
        {
            HciUartDriverConfiguration = this.Add(new At32HciUartDriverConfigurationMenu());
        }

        if (Symbols.Pm.Value)
        {
            At32PmSerialActivity = this.Config<int>("AT32_PM_SERIAL_ACTIVITY")
                .Prompt("PM serial activity")
                .Default(10)
                .Help("PM activity reported to power management logic on every serial\ninterrupt.");
        }
    }
}

internal sealed class At32SpiConfigurationMenu : Menu
{
    public Config<bool> At32SpiInterrupts { get; private set; } = null!;
    public Config<bool> At32Spi1Dma { get; private set; } = null!;
    public Config<int> At32Spi1DmaBuffer { get; private set; } = null!;
    public Config<int> At32SpiDmathreshold { get; private set; } = null!;
    public Config<bool> At32Spi2Dma { get; private set; } = null!;
    public Config<int> At32Spi2DmaBuffer { get; private set; } = null!;
    public Config<bool> At32Spi3Dma { get; private set; } = null!;
    public Config<int> At32Spi3DmaBuffer { get; private set; } = null!;
    public Config<bool> At32Spi4Dma { get; private set; } = null!;
    public Config<int> At32Spi4DmaBuffer { get; private set; } = null!;

    internal At32SpiConfigurationMenu() : base("SPI Configuration")
    {
        At32SpiInterrupts = this.Config<bool>("AT32_SPI_INTERRUPTS")
            .Prompt("Interrupt driver SPI")
            .Default(false)
            .Help("Select to enable interrupt driven SPI support. Non-interrupt-driven,\npoll-waiting is recommended if the interrupt rate would be to high in\nthe interrupt driven case.");

        if (Symbols.At32Spi1.Raw & !Symbols.At32SpiInterrupt.Raw)
        {
            At32Spi1Dma = this.Config<bool>("AT32_SPI1_DMA")
                .Prompt("SPI1 DMA")
                .Default(false)
                .Help("Use DMA to improve SPI1 transfer performance.  Cannot be used with AT32_SPI_INTERRUPT.");
            if (Symbols.At32Spi1Dma.Value)
            {
                Symbols.At32SpiDma.Value = true;
            }
        }

        if (At32Spi1Dma.Value)
        {
            At32Spi1DmaBuffer = this.Config<int>("AT32_SPI1_DMA_BUFFER")
                .Prompt("SPI1 DMA buffer size")
                .Default(0)
                .Help("Add a properly aligned DMA buffer for RX and TX DMA for SPI1.");
        }

        if (Symbols.At32SpiDma.Value)
        {
            At32SpiDmathreshold = this.Config<int>("AT32_SPI_DMATHRESHOLD")
                .Prompt("SPI DMA threshold")
                .Default(4)
                .Help("When SPI DMA is enabled, small DMA transfers will still be performed\nby polling logic.  But we need a threshold value to determine what\nis small.");
        }

        if (Symbols.At32Spi2.Raw & !Symbols.At32SpiInterrupt.Raw)
        {
            At32Spi2Dma = this.Config<bool>("AT32_SPI2_DMA")
                .Prompt("SPI2 DMA")
                .Default(false)
                .Help("Use DMA to improve SPI2 transfer performance.  Cannot be used with AT32_SPI_INTERRUPT.");
            if (Symbols.At32Spi2Dma.Value)
            {
                Symbols.At32SpiDma.Value = true;
            }
        }

        if (At32Spi2Dma.Value)
        {
            At32Spi2DmaBuffer = this.Config<int>("AT32_SPI2_DMA_BUFFER")
                .Prompt("SPI2 DMA buffer size")
                .Default(0)
                .Help("Add a properly aligned DMA buffer for RX and TX DMA for SPI2.");
        }

        if (Symbols.At32Spi3.Raw & !Symbols.At32SpiInterrupt.Raw)
        {
            At32Spi3Dma = this.Config<bool>("AT32_SPI3_DMA")
                .Prompt("SPI3 DMA")
                .Default(false)
                .Help("Use DMA to improve SPI3 transfer performance.  Cannot be used with AT32_SPI_INTERRUPT.");
            if (Symbols.At32Spi3Dma.Value)
            {
                Symbols.At32SpiDma.Value = true;
            }
        }

        if (At32Spi3Dma.Value)
        {
            At32Spi3DmaBuffer = this.Config<int>("AT32_SPI3_DMA_BUFFER")
                .Prompt("SPI3 DMA buffer size")
                .Default(0)
                .Help("Add a properly aligned DMA buffer for RX and TX DMA for SPI3.");
        }

        if (Symbols.At32Spi4.Raw & !Symbols.At32SpiInterrupt.Raw)
        {
            At32Spi4Dma = this.Config<bool>("AT32_SPI4_DMA")
                .Prompt("SPI4 DMA")
                .Default(false)
                .Help("Use DMA to improve SPI4 transfer performance.  Cannot be used with AT32_SPI_INTERRUPT.");
            if (Symbols.At32Spi4Dma.Value)
            {
                Symbols.At32SpiDma.Value = true;
            }
        }

        if (At32Spi4Dma.Value)
        {
            At32Spi4DmaBuffer = this.Config<int>("AT32_SPI4_DMA_BUFFER")
                .Prompt("SPI4 DMA buffer size")
                .Default(0)
                .Help("Add a properly aligned DMA buffer for RX and TX DMA for SPI4.");
        }
    }
}

internal sealed class At32I2cConfigurationMenu : Menu
{
    public Config<bool> At32I2cDyntimeo { get; private set; } = null!;
    public Config<int> At32I2cDyntimeoUsecperbyte { get; private set; } = null!;
    public Config<int> At32I2cDyntimeoStartstop { get; private set; } = null!;
    public Config<int> At32I2ctimeosec { get; private set; } = null!;
    public Config<int> At32I2ctimeoms { get; private set; } = null!;
    public Config<int> At32I2ctimeoticks { get; private set; } = null!;
    public Config<bool> At32I2cDuty169 { get; private set; } = null!;
    public Config<bool> At32I2cDma { get; private set; } = null!;

    internal At32I2cConfigurationMenu() : base("I2C Configuration")
    {
        if (Symbols.At32I2c.Value)
        {
            At32I2cDyntimeo = this.Config<bool>("AT32_I2C_DYNTIMEO")
                .Prompt("Use dynamic timeouts")
                .Default(false);
        }

        if (At32I2cDyntimeo.Value)
        {
            At32I2cDyntimeoUsecperbyte = this.Config<int>("AT32_I2C_DYNTIMEO_USECPERBYTE")
                .Prompt("Timeout Microseconds per Byte")
                .Default(500);
        }

        if (At32I2cDyntimeo.Value)
        {
            At32I2cDyntimeoStartstop = this.Config<int>("AT32_I2C_DYNTIMEO_STARTSTOP")
                .Prompt("Timeout for Start/Stop (Milliseconds)")
                .Default(1000);
        }

        if (Symbols.At32I2c.Value)
        {
            At32I2ctimeosec = this.Config<int>("AT32_I2CTIMEOSEC")
                .Prompt("Timeout seconds")
                .Default(0);
        }

        if (Symbols.At32I2c.Value && !At32I2cDyntimeo.Value)
        {
            At32I2ctimeoms = this.Config<int>("AT32_I2CTIMEOMS")
                .Prompt("Timeout Milliseconds")
                .Default(500);
        }

        if (Symbols.At32I2c.Value && !At32I2cDyntimeo.Value)
        {
            At32I2ctimeoticks = this.Config<int>("AT32_I2CTIMEOTICKS")
                .Prompt("Timeout for Done and Stop (ticks)")
                .Default(500);
        }

        if (Symbols.At32I2c.Value)
        {
            At32I2cDuty169 = this.Config<bool>("AT32_I2C_DUTY16_9")
                .Prompt("Frequency with Tlow/Thigh = 16/9")
                .Default(false);
        }

        if (Symbols.At32I2c.Value && Symbols.At32At32f43xx.Value && (Symbols.At32Dma1.Value || Symbols.At32Dma2.Value) && !Symbols.I2cPolled.Value)
        {
            At32I2cDma = this.Config<bool>("AT32_I2C_DMA")
                .Prompt("I2C DMA Support")
                .Default(false)
                .Help("This option enables the DMA for I2C transfers.\nNote: The user can define CONFIG_I2C_DMAPRIO: a custom priority value for the\nI2C dma streams, else the default priority level is set to medium.");
        }
    }
}

internal sealed class At32SdioConfigurationMenu : Menu
{
    public Config<bool> At32SdioCard { get; private set; } = null!;
    public Config<bool> At32SdioPullup { get; private set; } = null!;
    public Config<bool> At32SdioDma { get; private set; } = null!;
    public Config<Hex> At32SdioDmaprio { get; private set; } = null!;
    public Config<bool> At32SdioWidthD1Only { get; private set; } = null!;

    internal At32SdioConfigurationMenu() : base("SDIO Configuration")
    {
        At32SdioCard = this.Config<bool>("AT32_SDIO_CARD")
            .Prompt("SDIO Card support")
            .Default(false)
            .Help("Build in additional support needed only for SDIO cards (vs. SD\nmemory cards)");

        At32SdioPullup = this.Config<bool>("AT32_SDIO_PULLUP")
            .Prompt("Enable internal Pull-Ups")
            .Default(false)
            .Help("If you are using an external SDCard module that does not have the\npull-up resistors for the SDIO interface (like the Gadgeteer SD Card\nModule) then enable this option to activate the internal pull-up\nresistors.");

        if (Symbols.At32Dma2.Value)
        {
            At32SdioDma = this.Config<bool>("AT32_SDIO_DMA")
                .Prompt("Support DMA data transfers")
                .Default(true, when: static () => Symbols.At32Dma2.Value)
                .Default(false, when: static () => !Symbols.At32Dma2.Value)
                .Help("Support DMA data transfers.  Requires AT32_SDIO and config AT32_DMA2.");
            if (Symbols.At32SdioDma.Value)
            {
                Symbols.SdioDma.Value = true;
            }
        }

        At32SdioDmaprio = this.Config<Hex>("AT32_SDIO_DMAPRIO")
            .Prompt("SDIO DMA priority")
            .Default(static () => RuleValue.From("0x00001000"))
            .Help("Select SDIO DMA priority.\n\nFor AT32 , options are: 0x00000000 low, 0x00001000 medium,\n0x00002000 high, 0x00003000 very high.  Default: medium.");

        At32SdioWidthD1Only = this.Config<bool>("AT32_SDIO_WIDTH_D1_ONLY")
            .Prompt("Use D1 only")
            .Default(false)
            .Help("Select 1-bit transfer mode.  Default: 4-bit transfer mode.");
    }
}

internal sealed class At32RtcConfigurationMenu : Menu
{
    public enum RtcClockSource { Lseclock, Lsiclock, Hseclock }
    public Config<int> At32RtcMagicReg { get; private set; } = null!;
    public Config<Hex> At32RtcMagic { get; private set; } = null!;
    public Config<Hex> At32RtcMagicTimeSet { get; private set; } = null!;
    public Choice<RtcClockSource> SelectedRtcClockSource { get; private set; } = null!;

    internal At32RtcConfigurationMenu() : base("RTC Configuration")
    {
        if (!Symbols.At32HaveRtcCounter.Value)
        {
            At32RtcMagicReg = this.Config<int>("AT32_RTC_MAGIC_REG")
                .Prompt("BKP register")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("19"))
                .Help("The BKP register used to store/check the Magic value to determine if\nRTC is already setup");
        }

        if (!Symbols.At32HaveRtcCounter.Value)
        {
            At32RtcMagic = this.Config<Hex>("AT32_RTC_MAGIC")
                .Prompt("RTC Magic 1")
                .Default(static () => RuleValue.From("0xfacefeed"))
                .Help("Value used as Magic to determine if the RTC is already setup");
        }

        if (!Symbols.At32HaveRtcCounter.Value)
        {
            At32RtcMagicTimeSet = this.Config<Hex>("AT32_RTC_MAGIC_TIME_SET")
                .Prompt("RTC Magic 2")
                .Default(static () => RuleValue.From("0xf00dface"))
                .Help("Value used as Magic to determine if the RTC has been setup and has\ntime set");
        }

        SelectedRtcClockSource = this.Choice<RtcClockSource>(choice =>
        {
            choice.Prompt("RTC clock source");
            choice.Default(RtcClockSource.Lseclock);

            choice.Option(RtcClockSource.Lseclock, "AT32_RTC_LSECLOCK", "LSE clock")
                .Help("Drive the RTC with the LSE clock");

            choice.Option(RtcClockSource.Lsiclock, "AT32_RTC_LSICLOCK", "LSI clock")
                .Help("Drive the RTC with the LSI clock");

            choice.Option(RtcClockSource.Hseclock, "AT32_RTC_HSECLOCK", "HSE clock")
                .Help("Drive the RTC with the HSE clock, divided down to 1MHz.");
        });
    }
}

internal sealed class At32EthernetMacConfigurationMenu : Menu
{
    public enum MiiClockConfiguration { Mco1, Mco2, Extclk }
    public enum RmiiClockConfiguration { Mco1, Mco2, Extclk }
    public Config<int> At32Phyaddr { get; private set; } = null!;
    public Config<bool> At32Phyinit { get; private set; } = null!;
    public Config<bool> At32Mii { get; private set; } = null!;
    public Choice<MiiClockConfiguration> SelectedMiiClockConfiguration { get; private set; } = null!;
    public Config<bool> At32Autoneg { get; private set; } = null!;
    public Config<bool> At32Ethfd { get; private set; } = null!;
    public Config<bool> At32Eth100mbps { get; private set; } = null!;
    public Config<int> At32Physr { get; private set; } = null!;
    public Config<bool> At32PhysrAltconfig { get; private set; } = null!;
    public Config<Hex> At32PhysrSpeed { get; private set; } = null!;
    public Config<Hex> At32Physr100mbps { get; private set; } = null!;
    public Config<Hex> At32PhysrMode { get; private set; } = null!;
    public Config<Hex> At32PhysrFullduplex { get; private set; } = null!;
    public Config<Hex> At32PhysrAltmode { get; private set; } = null!;
    public Config<Hex> At32Physr10hd { get; private set; } = null!;
    public Config<Hex> At32Physr100hd { get; private set; } = null!;
    public Config<Hex> At32Physr10fd { get; private set; } = null!;
    public Config<Hex> At32Physr100fd { get; private set; } = null!;
    public Config<bool> At32EthPtp { get; private set; } = null!;
    public Config<bool> At32Rmii { get; private set; } = null!;
    public Choice<RmiiClockConfiguration> SelectedRmiiClockConfiguration { get; private set; } = null!;
    public Config<bool> At32EthmacRegdebug { get; private set; } = null!;

    internal At32EthernetMacConfigurationMenu() : base("Ethernet MAC configuration")
    {
        At32Phyaddr = this.Config<int>("AT32_PHYADDR")
            .Prompt("PHY address")
            .Default(1)
            .Help("The 5-bit address of the PHY on the board.  Default: 1");

        At32Phyinit = this.Config<bool>("AT32_PHYINIT")
            .Prompt("Board-specific PHY Initialization")
            .Default(false)
            .Help("Some boards require specialized initialization of the PHY before it can be used.\nThis may include such things as configuring GPIOs, resetting the PHY, etc.  If\nAT32_PHYINIT is defined in the configuration then the board specific logic must\nprovide at32_phyinitialize();  The AT32 Ethernet driver will call this function\none time before it first uses the PHY.");

        At32Mii = this.Config<bool>("AT32_MII")
            .Prompt("Use MII interface")
            .Default(false)
            .Help("Support Ethernet MII interface.");

        if (At32Mii.Value)
        {
            SelectedMiiClockConfiguration = this.Choice<MiiClockConfiguration>(choice =>
            {
                choice.Prompt("MII clock configuration");
                choice.Default(MiiClockConfiguration.Mco1, when: static () => Symbols.At32At32f43xx.Value);

                if (Symbols.At32At32f43xx.Value)
                {
                    choice.Option(MiiClockConfiguration.Mco1, "AT32_MII_MCO1", "Use MC01 as MII clock")
                        .Help("Use MCO1 to clock the MII interface.  Default:  Use MC01");
                }

                if (Symbols.At32At32f43xx.Value)
                {
                    choice.Option(MiiClockConfiguration.Mco2, "AT32_MII_MCO2", "Use MC02 as MII clock")
                        .Help("Use MCO2 to clock the MII interface.  Default:  Use MC01");
                }

                choice.Option(MiiClockConfiguration.Extclk, "AT32_MII_EXTCLK", "External MII clock")
                    .Help("Clocking is provided by external logic.  Don't use MCO for MII\nclock.  Default:  Use MC0[1]");
            });
        }

        At32Autoneg = this.Config<bool>("AT32_AUTONEG")
            .Prompt("Use autonegotiation")
            .Default(true)
            .Help("Use PHY autonegotiation to determine speed and mode");

        if (!At32Autoneg.Value)
        {
            At32Ethfd = this.Config<bool>("AT32_ETHFD")
                .Prompt("Full duplex")
                .Default(false)
                .Help("If AT32_AUTONEG is not defined, then this may be defined to select full duplex\nmode. Default: half-duplex");
        }

        if (!At32Autoneg.Value)
        {
            At32Eth100mbps = this.Config<bool>("AT32_ETH100MBPS")
                .Prompt("100 Mbps")
                .Default(false)
                .Help("If AT32_AUTONEG is not defined, then this may be defined to select 100 MBps\nspeed.  Default: 10 Mbps");
        }

        if (At32Autoneg.Value)
        {
            At32Physr = this.Config<int>("AT32_PHYSR")
                .Prompt("PHY Status Register Address (decimal)")
                .Help("This must be provided if AT32_AUTONEG is defined.  The PHY status register\naddress may diff from PHY to PHY.  This configuration sets the address of\nthe PHY status register.");
        }

        if (At32Autoneg.Value)
        {
            At32PhysrAltconfig = this.Config<bool>("AT32_PHYSR_ALTCONFIG")
                .Prompt("PHY Status Alternate Bit Layout")
                .Default(false)
                .Help("Different PHYs present speed and mode information in different ways.  Some\nwill present separate information for speed and mode (this is the default).\nThose PHYs, for example, may provide a 10/100 Mbps indication and a separate\nfull/half duplex indication. This options selects an alternative representation\nwhere speed and mode information are combined.  This might mean, for example,\nseparate bits for 10HD, 100HD, 10FD and 100FD.");
        }

        if (At32Autoneg.Value && !At32PhysrAltconfig.Value)
        {
            At32PhysrSpeed = this.Config<Hex>("AT32_PHYSR_SPEED")
                .Prompt("PHY Speed Mask")
                .Help("This must be provided if AT32_AUTONEG is defined.  This provides bit mask\nfor isolating the 10 or 100MBps speed indication.");
        }

        if (At32Autoneg.Value && !At32PhysrAltconfig.Value)
        {
            At32Physr100mbps = this.Config<Hex>("AT32_PHYSR_100MBPS")
                .Prompt("PHY 100Mbps Speed Value")
                .Help("This must be provided if AT32_AUTONEG is defined.  This provides the value\nof the speed bit(s) indicating 100MBps speed.");
        }

        if (At32Autoneg.Value && !At32PhysrAltconfig.Value)
        {
            At32PhysrMode = this.Config<Hex>("AT32_PHYSR_MODE")
                .Prompt("PHY Mode Mask")
                .Help("This must be provided if AT32_AUTONEG is defined.  This provide bit mask\nfor isolating the full or half duplex mode bits.");
        }

        if (At32Autoneg.Value && !At32PhysrAltconfig.Value)
        {
            At32PhysrFullduplex = this.Config<Hex>("AT32_PHYSR_FULLDUPLEX")
                .Prompt("PHY Full Duplex Mode Value")
                .Help("This must be provided if AT32_AUTONEG is defined.  This provides the\nvalue of the mode bits indicating full duplex mode.");
        }

        if (At32Autoneg.Value && At32PhysrAltconfig.Value)
        {
            At32PhysrAltmode = this.Config<Hex>("AT32_PHYSR_ALTMODE")
                .Prompt("PHY Mode Mask")
                .Help("This must be provided if AT32_AUTONEG is defined.  This provide bit mask\nfor isolating the speed and full/half duplex mode bits.");
        }

        if (At32Autoneg.Value && At32PhysrAltconfig.Value)
        {
            At32Physr10hd = this.Config<Hex>("AT32_PHYSR_10HD")
                .Prompt("10MBase-T Half Duplex Value")
                .Help("This must be provided if AT32_AUTONEG is defined.  This is the value\nunder the bit mask that represents the 10Mbps, half duplex setting.");
        }

        if (At32Autoneg.Value && At32PhysrAltconfig.Value)
        {
            At32Physr100hd = this.Config<Hex>("AT32_PHYSR_100HD")
                .Prompt("100Base-T Half Duplex Value")
                .Help("This must be provided if AT32_AUTONEG is defined.  This is the value\nunder the bit mask that represents the 100Mbps, half duplex setting.");
        }

        if (At32Autoneg.Value && At32PhysrAltconfig.Value)
        {
            At32Physr10fd = this.Config<Hex>("AT32_PHYSR_10FD")
                .Prompt("10Base-T Full Duplex Value")
                .Help("This must be provided if AT32_AUTONEG is defined.  This is the value\nunder the bit mask that represents the 10Mbps, full duplex setting.");
        }

        if (At32Autoneg.Value && At32PhysrAltconfig.Value)
        {
            At32Physr100fd = this.Config<Hex>("AT32_PHYSR_100FD")
                .Prompt("100Base-T Full Duplex Value")
                .Help("This must be provided if AT32_AUTONEG is defined.  This is the value\nunder the bit mask that represents the 100Mbps, full duplex setting.");
        }

        At32EthPtp = this.Config<bool>("AT32_ETH_PTP")
            .Prompt("Precision Time Protocol (PTP)")
            .Default(false)
            .Help("Precision Time Protocol (PTP).  Not supported but some hooks are indicated\nwith this condition.");

        At32Rmii = this.Config<bool>("AT32_RMII")
            .Default(true, when: () => !At32Mii.Value);

        if (At32Rmii.Value)
        {
            SelectedRmiiClockConfiguration = this.Choice<RmiiClockConfiguration>(choice =>
            {
                choice.Prompt("RMII clock configuration");
                choice.Default(RmiiClockConfiguration.Mco1, when: static () => Symbols.At32At32f43xx.Value);

                if (Symbols.At32At32f43xx.Value)
                {
                    choice.Option(RmiiClockConfiguration.Mco1, "AT32_RMII_MCO1", "Use MC01 as RMII clock")
                        .Help("Use MCO1 to clock the RMII interface.  Default:  Use MC01");
                }

                if (Symbols.At32At32f43xx.Value)
                {
                    choice.Option(RmiiClockConfiguration.Mco2, "AT32_RMII_MCO2", "Use MC02 as RMII clock")
                        .Help("Use MCO2 to clock the RMII interface.  Default:  Use MC01");
                }

                choice.Option(RmiiClockConfiguration.Extclk, "AT32_RMII_EXTCLK", "External RMII clock")
                    .Help("Clocking is provided by external logic.  Don't use MCO for RMII\nclock.  Default:  Use MC0[1]");
            });
        }

        if (Symbols.DebugNetInfo.Value)
        {
            At32EthmacRegdebug = this.Config<bool>("AT32_ETHMAC_REGDEBUG")
                .Prompt("Register-Level Debug")
                .Default(false)
                .Help("Enable very low-level register access debug.  Depends on CONFIG_DEBUG_FEATURES.");
        }
    }
}

internal sealed class At32UsbFsHostConfigurationMenu : Menu
{
    public Config<int> At32OtgfsRxfifoSize { get; private set; } = null!;
    public Config<int> At32OtgfsNptxfifoSize { get; private set; } = null!;
    public Config<int> At32OtgfsPtxfifoSize { get; private set; } = null!;
    public Config<int> At32OtgfsDescsize { get; private set; } = null!;
    public Config<bool> At32OtgfsSofintr { get; private set; } = null!;
    public Config<bool> At32OtgfsVbusControl { get; private set; } = null!;

    internal At32UsbFsHostConfigurationMenu() : base("USB FS Host Configuration")
    {
        At32OtgfsRxfifoSize = this.Config<int>("AT32_OTGFS_RXFIFO_SIZE")
            .Prompt("Rx Packet Size")
            .Default(128)
            .Help("Size of the RX FIFO in 32-bit words. Default 128 (512 bytes)");

        At32OtgfsNptxfifoSize = this.Config<int>("AT32_OTGFS_NPTXFIFO_SIZE")
            .Prompt("Non-periodic Tx FIFO Size")
            .Default(96)
            .Help("Size of the non-periodic Tx FIFO in 32-bit words.  Default 96 (384 bytes)");

        At32OtgfsPtxfifoSize = this.Config<int>("AT32_OTGFS_PTXFIFO_SIZE")
            .Prompt("Periodic Tx FIFO size")
            .Default(128)
            .Help("Size of the periodic Tx FIFO in 32-bit words.  Default 96 (384 bytes)");

        At32OtgfsDescsize = this.Config<int>("AT32_OTGFS_DESCSIZE")
            .Prompt("Descriptor Size")
            .Default(128)
            .Help("Maximum size to allocate for descriptor memory descriptor.  Default: 128");

        At32OtgfsSofintr = this.Config<bool>("AT32_OTGFS_SOFINTR")
            .Prompt("Enable SOF interrupts")
            .Default(false)
            .Help("Enable SOF interrupts.  Why would you ever want to do that?");

        At32OtgfsVbusControl = this.Config<bool>("AT32_OTGFS_VBUS_CONTROL")
            .Prompt("Enable VBus Control")
            .Default(true)
            .Help("Enable VBus control.  Used when the board has VBus sensing and\na power switch for the OTG FS USB port.  Disable this config\nif the board lacks this USB VBus control circuitry.");
    }
}

internal sealed class At32UsbFs2HostConfigurationMenu : Menu
{
    public Config<int> At32Otgfs2RxfifoSize { get; private set; } = null!;
    public Config<int> At32Otgfs2NptxfifoSize { get; private set; } = null!;
    public Config<int> At32Otgfs2PtxfifoSize { get; private set; } = null!;
    public Config<int> At32Otgfs2Descsize { get; private set; } = null!;
    public Config<bool> At32Otgfs2Sofintr { get; private set; } = null!;
    public Config<bool> At32Otgfs2VbusControl { get; private set; } = null!;

    internal At32UsbFs2HostConfigurationMenu() : base("USB FS2 Host Configuration")
    {
        At32Otgfs2RxfifoSize = this.Config<int>("AT32_OTGFS2_RXFIFO_SIZE")
            .Prompt("Rx Packet Size")
            .Default(128)
            .Help("Size of the RX FIFO in 32-bit words. Default 128 (512 bytes)");

        At32Otgfs2NptxfifoSize = this.Config<int>("AT32_OTGFS2_NPTXFIFO_SIZE")
            .Prompt("Non-periodic Tx FIFO Size")
            .Default(96)
            .Help("Size of the non-periodic Tx FIFO in 32-bit words.  Default 96 (384 bytes)");

        At32Otgfs2PtxfifoSize = this.Config<int>("AT32_OTGFS2_PTXFIFO_SIZE")
            .Prompt("Periodic Tx FIFO size")
            .Default(128)
            .Help("Size of the periodic Tx FIFO in 32-bit words.  Default 96 (384 bytes)");

        At32Otgfs2Descsize = this.Config<int>("AT32_OTGFS2_DESCSIZE")
            .Prompt("Descriptor Size")
            .Default(128)
            .Help("Maximum size to allocate for descriptor memory descriptor.  Default: 128");

        At32Otgfs2Sofintr = this.Config<bool>("AT32_OTGFS2_SOFINTR")
            .Prompt("Enable SOF interrupts")
            .Default(false)
            .Help("Enable SOF interrupts.  Why would you ever want to do that?");

        At32Otgfs2VbusControl = this.Config<bool>("AT32_OTGFS2_VBUS_CONTROL")
            .Prompt("Enable VBus Control")
            .Default(true)
            .Help("Enable VBus control.  Used when the board has VBus sensing and\na power switch for the OTG FS2 USB port.  Disable this config\nif the board lacks this USB VBus control circuitry.");
    }
}

internal sealed class At32UsbHostDebugConfigurationMenu : Menu
{
    public Config<bool> At32UsbhostRegdebug { get; private set; } = null!;
    public Config<bool> At32UsbhostPktdump { get; private set; } = null!;

    internal At32UsbHostDebugConfigurationMenu() : base("USB Host Debug Configuration")
    {
        if (Symbols.At32Usbhost.Value && Symbols.DebugUsbInfo.Value)
        {
            At32UsbhostRegdebug = this.Config<bool>("AT32_USBHOST_REGDEBUG")
                .Prompt("Register-Level Debug")
                .Default(false)
                .Help("Enable very low-level register access debug.");
        }

        if (Symbols.At32Usbhost.Value && Symbols.DebugUsbInfo.Value)
        {
            At32UsbhostPktdump = this.Config<bool>("AT32_USBHOST_PKTDUMP")
                .Prompt("Packet Dump Debug")
                .Default(false)
                .Help("Dump all incoming and outgoing USB packets.");
        }
    }
}

internal sealed class At32UsbFullSpeedDebugConfigurationMenu : Menu
{
    public Config<bool> At32UsbfsRegdebug { get; private set; } = null!;

    internal At32UsbFullSpeedDebugConfigurationMenu() : base("USB Full Speed Debug Configuration")
    {
        if (Symbols.At32Usbfs.Value && Symbols.DebugUsbInfo.Value)
        {
            At32UsbfsRegdebug = this.Config<bool>("AT32_USBFS_REGDEBUG")
                .Prompt("Register-Level Debug")
                .Default(false)
                .Help("Enable very low-level register access debug.");
        }
    }
}

internal sealed class At32OtgConfigurationMenu : Menu
{
    public Config<bool> OtgIdGpioDisable { get; private set; } = null!;

    internal At32OtgConfigurationMenu() : base("OTG Configuration")
    {
        OtgIdGpioDisable = this.Config<bool>("OTG_ID_GPIO_DISABLE")
            .Prompt("Disable the use of GPIO_OTG_ID pin.")
            .Default(false)
            .Help("Disables/Enables the use of GPIO_OTG_ID pin. This allows non OTG use\ncases to reuse this GPIO pin and ensure it is not set incorrectlty\nduring OS boot.");
    }
}

internal sealed class At32CanDriverConfigurationMenu : Menu
{
    public enum CanCharacterDriverOrSocketCANSupport { Chardriver, Socket }
    public Choice<CanCharacterDriverOrSocketCANSupport> SelectedCanCharacterDriverOrSocketCANSupport { get; private set; } = null!;
    public Config<int> At32Can1Baud { get; private set; } = null!;
    public Config<int> At32Can2Baud { get; private set; } = null!;
    public Config<int> At32CanTseg1 { get; private set; } = null!;
    public Config<int> At32CanTseg2 { get; private set; } = null!;
    public Config<bool> At32CanRegdebug { get; private set; } = null!;

    internal At32CanDriverConfigurationMenu() : base("CAN driver configuration")
    {
        SelectedCanCharacterDriverOrSocketCANSupport = this.Choice<CanCharacterDriverOrSocketCANSupport>(choice =>
        {
            choice.Prompt("CAN character driver or SocketCAN support");
            choice.Default(CanCharacterDriverOrSocketCANSupport.Chardriver);

            choice.Option(CanCharacterDriverOrSocketCANSupport.Chardriver, "AT32_CAN_CHARDRIVER", "AT32 CAN character driver support");
            if (choice.Is(CanCharacterDriverOrSocketCANSupport.Chardriver))
            {
                Symbols.ArchHaveCanErrors.Value = true;
                Symbols.Can.Value = true;
            }

            choice.Option(CanCharacterDriverOrSocketCANSupport.Socket, "AT32_CAN_SOCKET", "AT32 CAN SocketCAN support");
            if (choice.Is(CanCharacterDriverOrSocketCANSupport.Socket))
            {
                Symbols.NetCanHaveErrors.Value = true;
            }
        });

        if (Symbols.At32Can1.Value)
        {
            At32Can1Baud = this.Config<int>("AT32_CAN1_BAUD")
                .Prompt("CAN1 BAUD")
                .Default(250000)
                .Help("CAN1 BAUD rate.  Required if CONFIG_AT32_CAN1 is defined.");
        }

        if (Symbols.At32Can2.Value)
        {
            At32Can2Baud = this.Config<int>("AT32_CAN2_BAUD")
                .Prompt("CAN2 BAUD")
                .Default(250000)
                .Help("CAN2 BAUD rate.  Required if CONFIG_AT32_CAN2 is defined.");
        }

        At32CanTseg1 = this.Config<int>("AT32_CAN_TSEG1")
            .Prompt("TSEG1 quanta")
            .Default(13)
            .Help("The number of CAN time quanta in segment 1. Default: 13");

        At32CanTseg2 = this.Config<int>("AT32_CAN_TSEG2")
            .Prompt("TSEG2 quanta")
            .Default(2)
            .Help("The number of CAN time quanta in segment 2. Default: 2");

        if (Symbols.DebugCanInfo.Value)
        {
            At32CanRegdebug = this.Config<bool>("AT32_CAN_REGDEBUG")
                .Prompt("CAN Register level debug")
                .Default(false)
                .Help("Output detailed register-level CAN device debug information.\nRequires also CONFIG_DEBUG_CAN_INFO.");
        }
    }
}

internal sealed class At32QEncoderDriverMenu : Menu
{
    public enum InputChannelSamplingFrequency { Fdts, Ckint, Fdts2, Fdts4, Fdts8, Fdts16, Fdts32 }
    public enum InputChannelEventCount { Value1, Value2, Value4, Value5, Value6, Value8 }
    public Config<bool> At32QencoderDisableExtend16btimers { get; private set; } = null!;
    public Config<bool> At32QencoderIndexPin { get; private set; } = null!;
    public Config<bool> At32Tim1Qe { get; private set; } = null!;
    public Config<int> At32Tim1Qepsc { get; private set; } = null!;
    public Config<bool> At32Tim2Qe { get; private set; } = null!;
    public Config<int> At32Tim2Qepsc { get; private set; } = null!;
    public Config<bool> At32Tim3Qe { get; private set; } = null!;
    public Config<int> At32Tim3Qepsc { get; private set; } = null!;
    public Config<bool> At32Tim4Qe { get; private set; } = null!;
    public Config<int> At32Tim4Qepsc { get; private set; } = null!;
    public Config<bool> At32Tim5Qe { get; private set; } = null!;
    public Config<int> At32Tim5Qepsc { get; private set; } = null!;
    public Config<bool> At32Tim8Qe { get; private set; } = null!;
    public Config<int> At32Tim8Qepsc { get; private set; } = null!;
    public Config<bool> At32QencoderFilter { get; private set; } = null!;
    public Choice<InputChannelSamplingFrequency> SelectedInputChannelSamplingFrequency { get; private set; } = null!;
    public Choice<InputChannelEventCount> SelectedInputChannelEventCount { get; private set; } = null!;

    internal At32QEncoderDriverMenu() : base("AT32 QEncoder Driver")
    {
        At32QencoderDisableExtend16btimers = this.Config<bool>("AT32_QENCODER_DISABLE_EXTEND16BTIMERS")
            .Prompt("Disable QEncoder timers extension from 16-bit to 32-bit")
            .Default(false);

        At32QencoderIndexPin = this.Config<bool>("AT32_QENCODER_INDEX_PIN")
            .Prompt("Enable QEncoder timers support for index pin")
            .Default(false);

        if (Symbols.At32Tim1.Value)
        {
            At32Tim1Qe = this.Config<bool>("AT32_TIM1_QE")
                .Prompt("TIM1 QE")
                .Default(false)
                .Help("Reserve TIM1 for use by QEncoder.");
        }

        if (At32Tim1Qe.Value)
        {
            At32Tim1Qepsc = this.Config<int>("AT32_TIM1_QEPSC")
                .Prompt("TIM1 QE pulse prescaler")
                .Default(1)
                .Help("This prescaler divides the number of recorded encoder pulses,\nlimiting the count rate at the expense of resolution.");
        }

        if (Symbols.At32Tim2.Value)
        {
            At32Tim2Qe = this.Config<bool>("AT32_TIM2_QE")
                .Prompt("TIM2 QE")
                .Default(false)
                .Help("Reserve TIM2 for use by QEncoder.");
        }

        if (At32Tim2Qe.Value)
        {
            At32Tim2Qepsc = this.Config<int>("AT32_TIM2_QEPSC")
                .Prompt("TIM2 QE pulse prescaler")
                .Default(1)
                .Help("This prescaler divides the number of recorded encoder pulses,\nlimiting the count rate at the expense of resolution.");
        }

        if (Symbols.At32Tim3.Value)
        {
            At32Tim3Qe = this.Config<bool>("AT32_TIM3_QE")
                .Prompt("TIM3 QE")
                .Default(false)
                .Help("Reserve TIM3 for use by QEncoder.");
        }

        if (At32Tim3Qe.Value)
        {
            At32Tim3Qepsc = this.Config<int>("AT32_TIM3_QEPSC")
                .Prompt("TIM3 QE pulse prescaler")
                .Default(1)
                .Help("This prescaler divides the number of recorded encoder pulses,\nlimiting the count rate at the expense of resolution.");
        }

        if (Symbols.At32Tim4.Value)
        {
            At32Tim4Qe = this.Config<bool>("AT32_TIM4_QE")
                .Prompt("TIM4 QE")
                .Default(false)
                .Help("Reserve TIM4 for use by QEncoder.");
        }

        if (At32Tim4Qe.Value)
        {
            At32Tim4Qepsc = this.Config<int>("AT32_TIM4_QEPSC")
                .Prompt("TIM4 QE pulse prescaler")
                .Default(1)
                .Help("This prescaler divides the number of recorded encoder pulses,\nlimiting the count rate at the expense of resolution.");
        }

        if (Symbols.At32Tim5.Value)
        {
            At32Tim5Qe = this.Config<bool>("AT32_TIM5_QE")
                .Prompt("TIM5 QE")
                .Default(false)
                .Help("Reserve TIM5 for use by QEncoder.");
        }

        if (At32Tim5Qe.Value)
        {
            At32Tim5Qepsc = this.Config<int>("AT32_TIM5_QEPSC")
                .Prompt("TIM5 QE pulse prescaler")
                .Default(1)
                .Help("This prescaler divides the number of recorded encoder pulses,\nlimiting the count rate at the expense of resolution.");
        }

        if (Symbols.At32Tim8.Value)
        {
            At32Tim8Qe = this.Config<bool>("AT32_TIM8_QE")
                .Prompt("TIM8 QE")
                .Default(false)
                .Help("Reserve TIM8 for use by QEncoder.");
        }

        if (At32Tim8Qe.Value)
        {
            At32Tim8Qepsc = this.Config<int>("AT32_TIM8_QEPSC")
                .Prompt("TIM8 QE pulse prescaler")
                .Default(1)
                .Help("This prescaler divides the number of recorded encoder pulses,\nlimiting the count rate at the expense of resolution.");
        }

        At32QencoderFilter = this.Config<bool>("AT32_QENCODER_FILTER")
            .Prompt("Enable filtering on AT32 QEncoder input")
            .Default(true);

        if (At32QencoderFilter.Value)
        {
            SelectedInputChannelSamplingFrequency = this.Choice<InputChannelSamplingFrequency>(choice =>
            {
                choice.Prompt("Input channel sampling frequency");
                choice.Default(InputChannelSamplingFrequency.Fdts4);

                choice.Option(InputChannelSamplingFrequency.Fdts, "AT32_QENCODER_SAMPLE_FDTS", "fDTS");

                choice.Option(InputChannelSamplingFrequency.Ckint, "AT32_QENCODER_SAMPLE_CKINT", "fCK_INT");

                choice.Option(InputChannelSamplingFrequency.Fdts2, "AT32_QENCODER_SAMPLE_FDTS_2", "fDTS/2");

                choice.Option(InputChannelSamplingFrequency.Fdts4, "AT32_QENCODER_SAMPLE_FDTS_4", "fDTS/4");

                choice.Option(InputChannelSamplingFrequency.Fdts8, "AT32_QENCODER_SAMPLE_FDTS_8", "fDTS/8");

                choice.Option(InputChannelSamplingFrequency.Fdts16, "AT32_QENCODER_SAMPLE_FDTS_16", "fDTS/16");

                choice.Option(InputChannelSamplingFrequency.Fdts32, "AT32_QENCODER_SAMPLE_FDTS_32", "fDTS/32");
            });
        }

        if (At32QencoderFilter.Value)
        {
            SelectedInputChannelEventCount = this.Choice<InputChannelEventCount>(choice =>
            {
                choice.Prompt("Input channel event count");
                choice.Default(InputChannelEventCount.Value6);

                if (SelectedInputChannelSamplingFrequency.Is(InputChannelSamplingFrequency.Fdts))
                {
                    choice.Option(InputChannelEventCount.Value1, "AT32_QENCODER_SAMPLE_EVENT_1", "1");
                }

                if (SelectedInputChannelSamplingFrequency.Is(InputChannelSamplingFrequency.Ckint))
                {
                    choice.Option(InputChannelEventCount.Value2, "AT32_QENCODER_SAMPLE_EVENT_2", "2");
                }

                if (SelectedInputChannelSamplingFrequency.Is(InputChannelSamplingFrequency.Ckint))
                {
                    choice.Option(InputChannelEventCount.Value4, "AT32_QENCODER_SAMPLE_EVENT_4", "4");
                }

                if (SelectedInputChannelSamplingFrequency.Is(InputChannelSamplingFrequency.Fdts16) || SelectedInputChannelSamplingFrequency.Is(InputChannelSamplingFrequency.Fdts32))
                {
                    choice.Option(InputChannelEventCount.Value5, "AT32_QENCODER_SAMPLE_EVENT_5", "5");
                }

                if (!SelectedInputChannelSamplingFrequency.Is(InputChannelSamplingFrequency.Fdts) && !SelectedInputChannelSamplingFrequency.Is(InputChannelSamplingFrequency.Ckint))
                {
                    choice.Option(InputChannelEventCount.Value6, "AT32_QENCODER_SAMPLE_EVENT_6", "6");
                }

                if (!SelectedInputChannelSamplingFrequency.Is(InputChannelSamplingFrequency.Fdts))
                {
                    choice.Option(InputChannelEventCount.Value8, "AT32_QENCODER_SAMPLE_EVENT_8", "8");
                }
            });
        }
    }
}

internal sealed class At32TIMxOutputsConfigurationMenu : Menu
{
    public Config<int> At32Tim1Ch1pol { get; private set; } = null!;
    public Config<int> At32Tim1Ch1idle { get; private set; } = null!;
    public Config<int> At32Tim1Ch1npol { get; private set; } = null!;
    public Config<int> At32Tim1Ch1nidle { get; private set; } = null!;
    public Config<int> At32Tim1Ch2pol { get; private set; } = null!;
    public Config<int> At32Tim1Ch2idle { get; private set; } = null!;
    public Config<int> At32Tim1Ch2npol { get; private set; } = null!;
    public Config<int> At32Tim1Ch2nidle { get; private set; } = null!;
    public Config<int> At32Tim1Ch3pol { get; private set; } = null!;
    public Config<int> At32Tim1Ch3idle { get; private set; } = null!;
    public Config<int> At32Tim1Ch3npol { get; private set; } = null!;
    public Config<int> At32Tim1Ch3nidle { get; private set; } = null!;
    public Config<int> At32Tim1Ch4pol { get; private set; } = null!;
    public Config<int> At32Tim1Ch4idle { get; private set; } = null!;
    public Config<int> At32Tim1Ch5pol { get; private set; } = null!;
    public Config<int> At32Tim1Ch5idle { get; private set; } = null!;
    public Config<int> At32Tim1Ch6pol { get; private set; } = null!;
    public Config<int> At32Tim1Ch6idle { get; private set; } = null!;
    public Config<int> At32Tim2Ch1pol { get; private set; } = null!;
    public Config<int> At32Tim2Ch1idle { get; private set; } = null!;
    public Config<int> At32Tim2Ch2pol { get; private set; } = null!;
    public Config<int> At32Tim2Ch2idle { get; private set; } = null!;
    public Config<int> At32Tim2Ch3pol { get; private set; } = null!;
    public Config<int> At32Tim2Ch3idle { get; private set; } = null!;
    public Config<int> At32Tim2Ch4pol { get; private set; } = null!;
    public Config<int> At32Tim2Ch4idle { get; private set; } = null!;
    public Config<int> At32Tim3Ch1pol { get; private set; } = null!;
    public Config<int> At32Tim3Ch1idle { get; private set; } = null!;
    public Config<int> At32Tim3Ch2pol { get; private set; } = null!;
    public Config<int> At32Tim3Ch2idle { get; private set; } = null!;
    public Config<int> At32Tim3Ch3pol { get; private set; } = null!;
    public Config<int> At32Tim3Ch3idle { get; private set; } = null!;
    public Config<int> At32Tim3Ch4pol { get; private set; } = null!;
    public Config<int> At32Tim3Ch4idle { get; private set; } = null!;
    public Config<int> At32Tim4Ch1pol { get; private set; } = null!;
    public Config<int> At32Tim4Ch1idle { get; private set; } = null!;
    public Config<int> At32Tim4Ch2pol { get; private set; } = null!;
    public Config<int> At32Tim4Ch2idle { get; private set; } = null!;
    public Config<int> At32Tim4Ch3pol { get; private set; } = null!;
    public Config<int> At32Tim4Ch3idle { get; private set; } = null!;
    public Config<int> At32Tim4Ch4pol { get; private set; } = null!;
    public Config<int> At32Tim4Ch4idle { get; private set; } = null!;
    public Config<int> At32Tim5Ch1pol { get; private set; } = null!;
    public Config<int> At32Tim5Ch1idle { get; private set; } = null!;
    public Config<int> At32Tim5Ch2pol { get; private set; } = null!;
    public Config<int> At32Tim5Ch2idle { get; private set; } = null!;
    public Config<int> At32Tim5Ch3pol { get; private set; } = null!;
    public Config<int> At32Tim5Ch3idle { get; private set; } = null!;
    public Config<int> At32Tim5Ch4pol { get; private set; } = null!;
    public Config<int> At32Tim5Ch4idle { get; private set; } = null!;
    public Config<int> At32Tim8Ch1pol { get; private set; } = null!;
    public Config<int> At32Tim8Ch1idle { get; private set; } = null!;
    public Config<int> At32Tim8Ch1npol { get; private set; } = null!;
    public Config<int> At32Tim8Ch1nidle { get; private set; } = null!;
    public Config<int> At32Tim8Ch2pol { get; private set; } = null!;
    public Config<int> At32Tim8Ch2idle { get; private set; } = null!;
    public Config<int> At32Tim8Ch2npol { get; private set; } = null!;
    public Config<int> At32Tim8Ch2nidle { get; private set; } = null!;
    public Config<int> At32Tim8Ch3pol { get; private set; } = null!;
    public Config<int> At32Tim8Ch3idle { get; private set; } = null!;
    public Config<int> At32Tim8Ch3npol { get; private set; } = null!;
    public Config<int> At32Tim8Ch3nidle { get; private set; } = null!;
    public Config<int> At32Tim8Ch4pol { get; private set; } = null!;
    public Config<int> At32Tim8Ch4idle { get; private set; } = null!;
    public Config<int> At32Tim8Ch5pol { get; private set; } = null!;
    public Config<int> At32Tim8Ch5idle { get; private set; } = null!;
    public Config<int> At32Tim8Ch6pol { get; private set; } = null!;
    public Config<int> At32Tim8Ch6idle { get; private set; } = null!;
    public Config<int> At32Tim9Ch1pol { get; private set; } = null!;
    public Config<int> At32Tim9Ch1idle { get; private set; } = null!;
    public Config<int> At32Tim9Ch2pol { get; private set; } = null!;
    public Config<int> At32Tim9Ch2idle { get; private set; } = null!;
    public Config<int> At32Tim10Ch1pol { get; private set; } = null!;
    public Config<int> At32Tim10Ch1idle { get; private set; } = null!;
    public Config<int> At32Tim11Ch1pol { get; private set; } = null!;
    public Config<int> At32Tim11Ch1idle { get; private set; } = null!;
    public Config<int> At32Tim12Ch1pol { get; private set; } = null!;
    public Config<int> At32Tim12Ch1idle { get; private set; } = null!;
    public Config<int> At32Tim12Ch2pol { get; private set; } = null!;
    public Config<int> At32Tim12Ch2idle { get; private set; } = null!;
    public Config<int> At32Tim13Ch1pol { get; private set; } = null!;
    public Config<int> At32Tim13Ch1idle { get; private set; } = null!;
    public Config<int> At32Tim14Ch1pol { get; private set; } = null!;
    public Config<int> At32Tim14Ch1idle { get; private set; } = null!;
    public Config<int> At32Tim15Ch1pol { get; private set; } = null!;
    public Config<int> At32Tim15Ch1idle { get; private set; } = null!;
    public Config<int> At32Tim15Ch1npol { get; private set; } = null!;
    public Config<int> At32Tim15Ch1nidle { get; private set; } = null!;
    public Config<int> At32Tim15Ch2pol { get; private set; } = null!;
    public Config<int> At32Tim15Ch2idle { get; private set; } = null!;
    public Config<int> At32Tim15Ch2npol { get; private set; } = null!;
    public Config<int> At32Tim15Ch2nidle { get; private set; } = null!;
    public Config<int> At32Tim16Ch1pol { get; private set; } = null!;
    public Config<int> At32Tim16Ch1idle { get; private set; } = null!;
    public Config<int> At32Tim17Ch1pol { get; private set; } = null!;
    public Config<int> At32Tim17Ch1idle { get; private set; } = null!;
    public Config<int> At32Tim20Ch1pol { get; private set; } = null!;
    public Config<int> At32Tim20Ch1idle { get; private set; } = null!;
    public Config<int> At32Tim20Ch1npol { get; private set; } = null!;
    public Config<int> At32Tim20Ch1nidle { get; private set; } = null!;
    public Config<int> At32Tim20Ch2pol { get; private set; } = null!;
    public Config<int> At32Tim20Ch2idle { get; private set; } = null!;
    public Config<int> At32Tim20Ch2npol { get; private set; } = null!;
    public Config<int> At32Tim20Ch2nidle { get; private set; } = null!;
    public Config<int> At32Tim20Ch3pol { get; private set; } = null!;
    public Config<int> At32Tim20Ch3idle { get; private set; } = null!;
    public Config<int> At32Tim20Ch3npol { get; private set; } = null!;
    public Config<int> At32Tim20Ch3nidle { get; private set; } = null!;
    public Config<int> At32Tim20Ch4pol { get; private set; } = null!;
    public Config<int> At32Tim20Ch4idle { get; private set; } = null!;
    public Config<int> At32Tim20Ch5pol { get; private set; } = null!;
    public Config<int> At32Tim20Ch5idle { get; private set; } = null!;
    public Config<int> At32Tim20Ch6pol { get; private set; } = null!;
    public Config<int> At32Tim20Ch6idle { get; private set; } = null!;

    internal At32TIMxOutputsConfigurationMenu() : base("AT32 TIMx Outputs Configuration")
    {
        if (Symbols.At32Tim1Ch1out.Value)
        {
            At32Tim1Ch1pol = this.Config<int>("AT32_TIM1_CH1POL")
                .Prompt("TIM1 Channel 1 Output polarity")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("TIM1 Channel 1 output polarity");
        }

        if (Symbols.At32Tim1Ch1out.Value)
        {
            At32Tim1Ch1idle = this.Config<int>("AT32_TIM1_CH1IDLE")
                .Prompt("TIM1 Channel 1 Output IDLE")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("TIM1 Channel 1 output IDLE");
        }

        if (Symbols.At32Tim1Ch1nout.Value)
        {
            At32Tim1Ch1npol = this.Config<int>("AT32_TIM1_CH1NPOL")
                .Prompt("TIM1 Channel 1 Complementary Output polarity")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("TIM1 Channel 1 Complementary Output polarity");
        }

        if (Symbols.At32Tim1Ch1nout.Value)
        {
            At32Tim1Ch1nidle = this.Config<int>("AT32_TIM1_CH1NIDLE")
                .Prompt("TIM1 Channel 1 Complementary Output IDLE")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("TIM1 Channel 1 Complementary Output IDLE");
        }

        if (Symbols.At32Tim1Ch2out.Value)
        {
            At32Tim1Ch2pol = this.Config<int>("AT32_TIM1_CH2POL")
                .Prompt("TIM1 Channel 2 Output polarity")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("TIM1 Channel 2 output polarity");
        }

        if (Symbols.At32Tim1Ch2out.Value)
        {
            At32Tim1Ch2idle = this.Config<int>("AT32_TIM1_CH2IDLE")
                .Prompt("TIM1 Channel 2 Output IDLE")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("TIM1 Channel 2 output IDLE");
        }

        if (Symbols.At32Tim1Ch2nout.Value)
        {
            At32Tim1Ch2npol = this.Config<int>("AT32_TIM1_CH2NPOL")
                .Prompt("TIM1 Channel 2 Complementary Output polarity")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("TIM1 Channel 2 Complementary Output polarity");
        }

        if (Symbols.At32Tim1Ch2nout.Value)
        {
            At32Tim1Ch2nidle = this.Config<int>("AT32_TIM1_CH2NIDLE")
                .Prompt("TIM1 Channel 2 Complementary Output IDLE")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("TIM1 Channel 2 Complementary Output IDLE");
        }

        if (Symbols.At32Tim1Ch3out.Value)
        {
            At32Tim1Ch3pol = this.Config<int>("AT32_TIM1_CH3POL")
                .Prompt("TIM1 Channel 3 Output polarity")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("TIM1 Channel 3 output polarity");
        }

        if (Symbols.At32Tim1Ch3out.Value)
        {
            At32Tim1Ch3idle = this.Config<int>("AT32_TIM1_CH3IDLE")
                .Prompt("TIM1 Channel 3 Output IDLE")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("TIM1 Channel 3 output IDLE");
        }

        if (Symbols.At32Tim1Ch3nout.Value)
        {
            At32Tim1Ch3npol = this.Config<int>("AT32_TIM1_CH3NPOL")
                .Prompt("TIM1 Channel 3 Complementary Output polarity")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("TIM1 Channel 3 Complementary Output polarity");
        }

        if (Symbols.At32Tim1Ch3nout.Value)
        {
            At32Tim1Ch3nidle = this.Config<int>("AT32_TIM1_CH3NIDLE")
                .Prompt("TIM1 Channel 3 Complementary Output IDLE")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("TIM1 Channel 3 Complementary Output IDLE");
        }

        if (Symbols.At32Tim1Ch4out.Value)
        {
            At32Tim1Ch4pol = this.Config<int>("AT32_TIM1_CH4POL")
                .Prompt("TIM1 Channel 4 Output polarity")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("TIM1 Channel 4 output polarity");
        }

        if (Symbols.At32Tim1Ch4out.Value)
        {
            At32Tim1Ch4idle = this.Config<int>("AT32_TIM1_CH4IDLE")
                .Prompt("TIM1 Channel 4 Output IDLE")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("TIM1 Channel 4 output IDLE");
        }

        if (Symbols.At32Tim1Ch5out.Value)
        {
            At32Tim1Ch5pol = this.Config<int>("AT32_TIM1_CH5POL")
                .Prompt("TIM1 Channel 5 Output polarity")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("TIM1 Channel 5 output polarity");
        }

        if (Symbols.At32Tim1Ch5out.Value)
        {
            At32Tim1Ch5idle = this.Config<int>("AT32_TIM1_CH5IDLE")
                .Prompt("TIM1 Channel 5 Output IDLE")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("TIM1 Channel 5 output IDLE");
        }

        if (Symbols.At32Tim1Ch6out.Value)
        {
            At32Tim1Ch6pol = this.Config<int>("AT32_TIM1_CH6POL")
                .Prompt("TIM1 Channel 6 Output polarity")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("TIM1 Channel 6 output polarity");
        }

        if (Symbols.At32Tim1Ch6out.Value)
        {
            At32Tim1Ch6idle = this.Config<int>("AT32_TIM1_CH6IDLE")
                .Prompt("TIM1 Channel 6 Output IDLE")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("TIM1 Channel 6 output IDLE");
        }

        if (Symbols.At32Tim2Ch1out.Value)
        {
            At32Tim2Ch1pol = this.Config<int>("AT32_TIM2_CH1POL")
                .Prompt("TIM2 Channel 1 Output polarity")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("TIM2 Channel 1 output polarity");
        }

        if (Symbols.At32Tim2Ch1out.Value)
        {
            At32Tim2Ch1idle = this.Config<int>("AT32_TIM2_CH1IDLE")
                .Prompt("TIM2 Channel 1 Output IDLE")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("TIM2 Channel 1 output IDLE");
        }

        if (Symbols.At32Tim2Ch2out.Value)
        {
            At32Tim2Ch2pol = this.Config<int>("AT32_TIM2_CH2POL")
                .Prompt("TIM2 Channel 2 Output polarity")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("TIM2 Channel 2 output polarity");
        }

        if (Symbols.At32Tim2Ch2out.Value)
        {
            At32Tim2Ch2idle = this.Config<int>("AT32_TIM2_CH2IDLE")
                .Prompt("TIM2 Channel 2 Output IDLE")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("TIM2 Channel 2 output IDLE");
        }

        if (Symbols.At32Tim2Ch3out.Value)
        {
            At32Tim2Ch3pol = this.Config<int>("AT32_TIM2_CH3POL")
                .Prompt("TIM2 Channel 3 Output polarity")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("TIM2 Channel 3 output polarity");
        }

        if (Symbols.At32Tim2Ch3out.Value)
        {
            At32Tim2Ch3idle = this.Config<int>("AT32_TIM2_CH3IDLE")
                .Prompt("TIM2 Channel 3 Output IDLE")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("TIM2 Channel 3 output IDLE");
        }

        if (Symbols.At32Tim2Ch4out.Value)
        {
            At32Tim2Ch4pol = this.Config<int>("AT32_TIM2_CH4POL")
                .Prompt("TIM2 Channel 4 Output polarity")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("TIM2 Channel 4 output polarity");
        }

        if (Symbols.At32Tim2Ch4out.Value)
        {
            At32Tim2Ch4idle = this.Config<int>("AT32_TIM2_CH4IDLE")
                .Prompt("TIM2 Channel 4 Output IDLE")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("TIM2 Channel 4 output IDLE");
        }

        if (Symbols.At32Tim3Ch1out.Value)
        {
            At32Tim3Ch1pol = this.Config<int>("AT32_TIM3_CH1POL")
                .Prompt("TIM3 Channel 1 Output polarity")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("TIM3 Channel 1 output polarity");
        }

        if (Symbols.At32Tim3Ch1out.Value)
        {
            At32Tim3Ch1idle = this.Config<int>("AT32_TIM3_CH1IDLE")
                .Prompt("TIM3 Channel 1 Output IDLE")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("TIM3 Channel 1 output IDLE");
        }

        if (Symbols.At32Tim3Ch2out.Value)
        {
            At32Tim3Ch2pol = this.Config<int>("AT32_TIM3_CH2POL")
                .Prompt("TIM3 Channel 2 Output polarity")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("TIM3 Channel 2 output polarity");
        }

        if (Symbols.At32Tim3Ch2out.Value)
        {
            At32Tim3Ch2idle = this.Config<int>("AT32_TIM3_CH2IDLE")
                .Prompt("TIM3 Channel 2 Output IDLE")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("TIM3 Channel 2 output IDLE");
        }

        if (Symbols.At32Tim3Ch3out.Value)
        {
            At32Tim3Ch3pol = this.Config<int>("AT32_TIM3_CH3POL")
                .Prompt("TIM3 Channel 3 Output polarity")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("TIM3 Channel 3 output polarity");
        }

        if (Symbols.At32Tim3Ch3out.Value)
        {
            At32Tim3Ch3idle = this.Config<int>("AT32_TIM3_CH3IDLE")
                .Prompt("TIM3 Channel 3 Output IDLE")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("TIM3 Channel 3 output IDLE");
        }

        if (Symbols.At32Tim3Ch4out.Value)
        {
            At32Tim3Ch4pol = this.Config<int>("AT32_TIM3_CH4POL")
                .Prompt("TIM3 Channel 4 Output polarity")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("TIM3 Channel 4 output polarity");
        }

        if (Symbols.At32Tim3Ch4out.Value)
        {
            At32Tim3Ch4idle = this.Config<int>("AT32_TIM3_CH4IDLE")
                .Prompt("TIM3 Channel 4 Output IDLE")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("TIM3 Channel 4 output IDLE");
        }

        if (Symbols.At32Tim4Ch1out.Value)
        {
            At32Tim4Ch1pol = this.Config<int>("AT32_TIM4_CH1POL")
                .Prompt("TIM4 Channel 1 Output polarity")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("TIM4 Channel 1 output polarity");
        }

        if (Symbols.At32Tim4Ch1out.Value)
        {
            At32Tim4Ch1idle = this.Config<int>("AT32_TIM4_CH1IDLE")
                .Prompt("TIM4 Channel 1 Output IDLE")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("TIM4 Channel 1 output IDLE");
        }

        if (Symbols.At32Tim4Ch2out.Value)
        {
            At32Tim4Ch2pol = this.Config<int>("AT32_TIM4_CH2POL")
                .Prompt("TIM4 Channel 2 Output polarity")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("TIM4 Channel 2 output polarity");
        }

        if (Symbols.At32Tim4Ch2out.Value)
        {
            At32Tim4Ch2idle = this.Config<int>("AT32_TIM4_CH2IDLE")
                .Prompt("TIM4 Channel 2 Output IDLE")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("TIM4 Channel 2 output IDLE");
        }

        if (Symbols.At32Tim4Ch3out.Value)
        {
            At32Tim4Ch3pol = this.Config<int>("AT32_TIM4_CH3POL")
                .Prompt("TIM4 Channel 3 Output polarity")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("TIM4 Channel 3 output polarity");
        }

        if (Symbols.At32Tim4Ch3out.Value)
        {
            At32Tim4Ch3idle = this.Config<int>("AT32_TIM4_CH3IDLE")
                .Prompt("TIM4 Channel 3 Output IDLE")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("TIM4 Channel 3 output IDLE");
        }

        if (Symbols.At32Tim4Ch4out.Value)
        {
            At32Tim4Ch4pol = this.Config<int>("AT32_TIM4_CH4POL")
                .Prompt("TIM4 Channel 4 Output polarity")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("TIM4 Channel 4 output polarity");
        }

        if (Symbols.At32Tim4Ch4out.Value)
        {
            At32Tim4Ch4idle = this.Config<int>("AT32_TIM4_CH4IDLE")
                .Prompt("TIM4 Channel 4 Output IDLE")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("TIM4 Channel 4 output IDLE");
        }

        if (Symbols.At32Tim5Ch1out.Value)
        {
            At32Tim5Ch1pol = this.Config<int>("AT32_TIM5_CH1POL")
                .Prompt("TIM5 Channel 1 Output polarity")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("TIM5 Channel 1 output polarity");
        }

        if (Symbols.At32Tim5Ch1out.Value)
        {
            At32Tim5Ch1idle = this.Config<int>("AT32_TIM5_CH1IDLE")
                .Prompt("TIM5 Channel 1 Output IDLE")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("TIM5 Channel 1 output IDLE");
        }

        if (Symbols.At32Tim5Ch2out.Value)
        {
            At32Tim5Ch2pol = this.Config<int>("AT32_TIM5_CH2POL")
                .Prompt("TIM5 Channel 2 Output polarity")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("TIM5 Channel 2 output polarity");
        }

        if (Symbols.At32Tim5Ch2out.Value)
        {
            At32Tim5Ch2idle = this.Config<int>("AT32_TIM5_CH2IDLE")
                .Prompt("TIM5 Channel 2 Output IDLE")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("TIM5 Channel 2 output IDLE");
        }

        if (Symbols.At32Tim5Ch3out.Value)
        {
            At32Tim5Ch3pol = this.Config<int>("AT32_TIM5_CH3POL")
                .Prompt("TIM5 Channel 3 Output polarity")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("TIM5 Channel 3 output polarity");
        }

        if (Symbols.At32Tim5Ch3out.Value)
        {
            At32Tim5Ch3idle = this.Config<int>("AT32_TIM5_CH3IDLE")
                .Prompt("TIM5 Channel 3 Output IDLE")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("TIM5 Channel 3 output IDLE");
        }

        if (Symbols.At32Tim5Ch4out.Value)
        {
            At32Tim5Ch4pol = this.Config<int>("AT32_TIM5_CH4POL")
                .Prompt("TIM5 Channel 4 Output polarity")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("TIM5 Channel 4 output polarity");
        }

        if (Symbols.At32Tim5Ch4out.Value)
        {
            At32Tim5Ch4idle = this.Config<int>("AT32_TIM5_CH4IDLE")
                .Prompt("TIM5 Channel 4 Output IDLE")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("TIM5 Channel 4 output IDLE");
        }

        if (Symbols.At32Tim8Ch1out.Value)
        {
            At32Tim8Ch1pol = this.Config<int>("AT32_TIM8_CH1POL")
                .Prompt("TIM8 Channel 1 Output polarity")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("TIM8 Channel 1 output polarity");
        }

        if (Symbols.At32Tim8Ch1out.Value)
        {
            At32Tim8Ch1idle = this.Config<int>("AT32_TIM8_CH1IDLE")
                .Prompt("TIM8 Channel 1 Output IDLE")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("TIM8 Channel 1 output IDLE");
        }

        if (Symbols.At32Tim8Ch1nout.Value)
        {
            At32Tim8Ch1npol = this.Config<int>("AT32_TIM8_CH1NPOL")
                .Prompt("TIM8 Channel 1 Complementary Output polarity")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("TIM8 Channel 1 Complementary Output polarity");
        }

        if (Symbols.At32Tim8Ch1nout.Value)
        {
            At32Tim8Ch1nidle = this.Config<int>("AT32_TIM8_CH1NIDLE")
                .Prompt("TIM8 Channel 1 Complementary Output IDLE")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("TIM8 Channel 1 Complementary Output IDLE");
        }

        if (Symbols.At32Tim8Ch2out.Value)
        {
            At32Tim8Ch2pol = this.Config<int>("AT32_TIM8_CH2POL")
                .Prompt("TIM8 Channel 2 Output polarity")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("TIM8 Channel 2 output polarity");
        }

        if (Symbols.At32Tim8Ch2out.Value)
        {
            At32Tim8Ch2idle = this.Config<int>("AT32_TIM8_CH2IDLE")
                .Prompt("TIM8 Channel 2 Output IDLE")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("TIM8 Channel 2 output IDLE");
        }

        if (Symbols.At32Tim8Ch2nout.Value)
        {
            At32Tim8Ch2npol = this.Config<int>("AT32_TIM8_CH2NPOL")
                .Prompt("TIM8 Channel 2 Complementary Output polarity")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("TIM8 Channel 2 Complementary Output polarity");
        }

        if (Symbols.At32Tim8Ch2nout.Value)
        {
            At32Tim8Ch2nidle = this.Config<int>("AT32_TIM8_CH2NIDLE")
                .Prompt("TIM8 Channel 2 Complementary Output IDLE")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("TIM8 Channel 2 Complementary Output IDLE");
        }

        if (Symbols.At32Tim8Ch3out.Value)
        {
            At32Tim8Ch3pol = this.Config<int>("AT32_TIM8_CH3POL")
                .Prompt("TIM8 Channel 3 Output polarity")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("TIM8 Channel 3 output polarity");
        }

        if (Symbols.At32Tim8Ch3out.Value)
        {
            At32Tim8Ch3idle = this.Config<int>("AT32_TIM8_CH3IDLE")
                .Prompt("TIM8 Channel 3 Output IDLE")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("TIM8 Channel 3 output IDLE");
        }

        if (Symbols.At32Tim8Ch3nout.Value)
        {
            At32Tim8Ch3npol = this.Config<int>("AT32_TIM8_CH3NPOL")
                .Prompt("TIM8 Channel 3 Complementary Output polarity")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("TIM8 Channel 3 Complementary Output polarity");
        }

        if (Symbols.At32Tim8Ch3nout.Value)
        {
            At32Tim8Ch3nidle = this.Config<int>("AT32_TIM8_CH3NIDLE")
                .Prompt("TIM8 Channel 3 Complementary Output IDLE")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("TIM8 Channel 3 Complementary Output IDLE");
        }

        if (Symbols.At32Tim8Ch4out.Value)
        {
            At32Tim8Ch4pol = this.Config<int>("AT32_TIM8_CH4POL")
                .Prompt("TIM8 Channel 4 Output polarity")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("TIM8 Channel 4 output polarity");
        }

        if (Symbols.At32Tim8Ch4out.Value)
        {
            At32Tim8Ch4idle = this.Config<int>("AT32_TIM8_CH4IDLE")
                .Prompt("TIM8 Channel 4 Output IDLE")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("TIM8 Channel 4 output IDLE");
        }

        if (Symbols.At32Tim8Ch5out.Value)
        {
            At32Tim8Ch5pol = this.Config<int>("AT32_TIM8_CH5POL")
                .Prompt("TIM8 Channel 5 Output polarity")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("TIM8 Channel 5 output polarity");
        }

        if (Symbols.At32Tim8Ch5out.Value)
        {
            At32Tim8Ch5idle = this.Config<int>("AT32_TIM8_CH5IDLE")
                .Prompt("TIM8 Channel 5 Output IDLE")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("TIM8 Channel 5 output IDLE");
        }

        if (Symbols.At32Tim8Ch6out.Value)
        {
            At32Tim8Ch6pol = this.Config<int>("AT32_TIM8_CH6POL")
                .Prompt("TIM8 Channel 6 Output polarity")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("TIM8 Channel 6 output polarity");
        }

        if (Symbols.At32Tim8Ch6out.Value)
        {
            At32Tim8Ch6idle = this.Config<int>("AT32_TIM8_CH6IDLE")
                .Prompt("TIM8 Channel 6 Output IDLE")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("TIM8 Channel 6 output IDLE");
        }

        if (Symbols.At32Tim9Ch1out.Value)
        {
            At32Tim9Ch1pol = this.Config<int>("AT32_TIM9_CH1POL")
                .Prompt("TIM9 Channel 1 Output polarity")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("TIM9 Channel 1 output polarity");
        }

        if (Symbols.At32Tim9Ch1out.Value)
        {
            At32Tim9Ch1idle = this.Config<int>("AT32_TIM9_CH1IDLE")
                .Prompt("TIM9 Channel 1 Output IDLE")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("TIM9 Channel 1 output IDLE");
        }

        if (Symbols.At32Tim9Ch2out.Value)
        {
            At32Tim9Ch2pol = this.Config<int>("AT32_TIM9_CH2POL")
                .Prompt("TIM9 Channel 2 Output polarity")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("TIM9 Channel 2 output polarity");
        }

        if (Symbols.At32Tim9Ch2out.Value)
        {
            At32Tim9Ch2idle = this.Config<int>("AT32_TIM9_CH2IDLE")
                .Prompt("TIM9 Channel 2 Output IDLE")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("TIM9 Channel 2 output IDLE");
        }

        if (Symbols.At32Tim10Ch1out.Value)
        {
            At32Tim10Ch1pol = this.Config<int>("AT32_TIM10_CH1POL")
                .Prompt("TIM10 Channel 1 Output polarity")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("TIM10 Channel 1 output polarity");
        }

        if (Symbols.At32Tim10Ch1out.Value)
        {
            At32Tim10Ch1idle = this.Config<int>("AT32_TIM10_CH1IDLE")
                .Prompt("TIM10 Channel 1 Output IDLE")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("TIM10 Channel 1 output IDLE");
        }

        if (Symbols.At32Tim11Ch1out.Value)
        {
            At32Tim11Ch1pol = this.Config<int>("AT32_TIM11_CH1POL")
                .Prompt("TIM11 Channel 1 Output polarity")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("TIM11 Channel 1 output polarity");
        }

        if (Symbols.At32Tim11Ch1out.Value)
        {
            At32Tim11Ch1idle = this.Config<int>("AT32_TIM11_CH1IDLE")
                .Prompt("TIM11 Channel 1 Output IDLE")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("TIM11 Channel 1 output IDLE");
        }

        if (Symbols.At32Tim12Ch1out.Value)
        {
            At32Tim12Ch1pol = this.Config<int>("AT32_TIM12_CH1POL")
                .Prompt("TIM12 Channel 1 Output polarity")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("TIM12 Channel 1 output polarity");
        }

        if (Symbols.At32Tim12Ch1out.Value)
        {
            At32Tim12Ch1idle = this.Config<int>("AT32_TIM12_CH1IDLE")
                .Prompt("TIM12 Channel 1 Output IDLE")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("TIM12 Channel 1 output IDLE");
        }

        if (Symbols.At32Tim12Ch2out.Value)
        {
            At32Tim12Ch2pol = this.Config<int>("AT32_TIM12_CH2POL")
                .Prompt("TIM12 Channel 2 Output polarity")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("TIM12 Channel 2 output polarity");
        }

        if (Symbols.At32Tim12Ch2out.Value)
        {
            At32Tim12Ch2idle = this.Config<int>("AT32_TIM12_CH2IDLE")
                .Prompt("TIM12 Channel 2 Output IDLE")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("TIM12 Channel 2 output IDLE");
        }

        if (Symbols.At32Tim13Ch1out.Value)
        {
            At32Tim13Ch1pol = this.Config<int>("AT32_TIM13_CH1POL")
                .Prompt("TIM13 Channel 1 Output polarity")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("TIM13 Channel 1 output polarity");
        }

        if (Symbols.At32Tim13Ch1out.Value)
        {
            At32Tim13Ch1idle = this.Config<int>("AT32_TIM13_CH1IDLE")
                .Prompt("TIM13 Channel 1 Output IDLE")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("TIM13 Channel 1 output IDLE");
        }

        if (Symbols.At32Tim14Ch1out.Value)
        {
            At32Tim14Ch1pol = this.Config<int>("AT32_TIM14_CH1POL")
                .Prompt("TIM14 Channel 1 Output polarity")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("TIM14 Channel 1 output polarity");
        }

        if (Symbols.At32Tim14Ch1out.Value)
        {
            At32Tim14Ch1idle = this.Config<int>("AT32_TIM14_CH1IDLE")
                .Prompt("TIM14 Channel 1 Output IDLE")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("TIM14 Channel 1 output IDLE");
        }

        if (Symbols.At32Tim15Ch1out.Value)
        {
            At32Tim15Ch1pol = this.Config<int>("AT32_TIM15_CH1POL")
                .Prompt("TIM15 Channel 1 Output polarity")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("TIM15 Channel 1 output polarity");
        }

        if (Symbols.At32Tim15Ch1out.Value)
        {
            At32Tim15Ch1idle = this.Config<int>("AT32_TIM15_CH1IDLE")
                .Prompt("TIM15 Channel 1 Output IDLE")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("TIM15 Channel 1 output IDLE");
        }

        if (Symbols.At32Tim15Ch1nout.Value)
        {
            At32Tim15Ch1npol = this.Config<int>("AT32_TIM15_CH1NPOL")
                .Prompt("TIM15 Channel 1 Complementary Output polarity")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("TIM15 Channel 1 Complementary Output polarity");
        }

        if (Symbols.At32Tim15Ch1nout.Value)
        {
            At32Tim15Ch1nidle = this.Config<int>("AT32_TIM15_CH1NIDLE")
                .Prompt("TIM15 Channel 1 Complementary Output IDLE")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("TIM15 Channel 1 Complementary Output IDLE");
        }

        if (Symbols.At32Tim15Ch2out.Value)
        {
            At32Tim15Ch2pol = this.Config<int>("AT32_TIM15_CH2POL")
                .Prompt("TIM15 Channel 2 Output polarity")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("TIM15 Channel 2 output polarity");
        }

        if (Symbols.At32Tim15Ch2out.Value)
        {
            At32Tim15Ch2idle = this.Config<int>("AT32_TIM15_CH2IDLE")
                .Prompt("TIM15 Channel 2 Output IDLE")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("TIM15 Channel 2 output IDLE");
        }

        if (Symbols.At32Tim15Ch2nout.Value)
        {
            At32Tim15Ch2npol = this.Config<int>("AT32_TIM15_CH2NPOL")
                .Prompt("TIM15 Channel 2 Complementary Output polarity")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("TIM15 Channel 2 Complementary Output polarity");
        }

        if (Symbols.At32Tim15Ch2nout.Value)
        {
            At32Tim15Ch2nidle = this.Config<int>("AT32_TIM15_CH2NIDLE")
                .Prompt("TIM15 Channel 2 Complementary Output IDLE")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("TIM15 Channel 2 Complementary Output IDLE");
        }

        if (Symbols.At32Tim16Ch1out.Value)
        {
            At32Tim16Ch1pol = this.Config<int>("AT32_TIM16_CH1POL")
                .Prompt("TIM16 Channel 1 Output polarity")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("TIM16 Channel 1 output polarity");
        }

        if (Symbols.At32Tim16Ch1out.Value)
        {
            At32Tim16Ch1idle = this.Config<int>("AT32_TIM16_CH1IDLE")
                .Prompt("TIM16 Channel 1 Output IDLE")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("TIM16 Channel 1 output IDLE");
        }

        if (Symbols.At32Tim17Ch1out.Value)
        {
            At32Tim17Ch1pol = this.Config<int>("AT32_TIM17_CH1POL")
                .Prompt("TIM17 Channel 1 Output polarity")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("TIM17 Channel 1 output polarity");
        }

        if (Symbols.At32Tim17Ch1out.Value)
        {
            At32Tim17Ch1idle = this.Config<int>("AT32_TIM17_CH1IDLE")
                .Prompt("TIM17 Channel 1 Output IDLE")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("TIM17 Channel 1 output IDLE");
        }

        if (Symbols.At32Tim20Ch1out.Value)
        {
            At32Tim20Ch1pol = this.Config<int>("AT32_TIM20_CH1POL")
                .Prompt("TIM20 Channel 1 Output polarity")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("TIM20 Channel 1 output polarity");
        }

        if (Symbols.At32Tim20Ch1out.Value)
        {
            At32Tim20Ch1idle = this.Config<int>("AT32_TIM20_CH1IDLE")
                .Prompt("TIM20 Channel 1 Output IDLE")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("TIM20 Channel 1 output IDLE");
        }

        if (Symbols.At32Tim20Ch1nout.Value)
        {
            At32Tim20Ch1npol = this.Config<int>("AT32_TIM20_CH1NPOL")
                .Prompt("TIM20 Channel 1 Complementary Output polarity")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("TIM20 Channel 1 Complementary Output polarity");
        }

        if (Symbols.At32Tim20Ch1nout.Value)
        {
            At32Tim20Ch1nidle = this.Config<int>("AT32_TIM20_CH1NIDLE")
                .Prompt("TIM20 Channel 1 Complementary Output IDLE")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("TIM20 Channel 1 Complementary Output IDLE");
        }

        if (Symbols.At32Tim20Ch2out.Value)
        {
            At32Tim20Ch2pol = this.Config<int>("AT32_TIM20_CH2POL")
                .Prompt("TIM20 Channel 2 Output polarity")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("TIM20 Channel 2 output polarity");
        }

        if (Symbols.At32Tim20Ch2out.Value)
        {
            At32Tim20Ch2idle = this.Config<int>("AT32_TIM20_CH2IDLE")
                .Prompt("TIM20 Channel 2 Output IDLE")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("TIM20 Channel 2 output IDLE");
        }

        if (Symbols.At32Tim20Ch2nout.Value)
        {
            At32Tim20Ch2npol = this.Config<int>("AT32_TIM20_CH2NPOL")
                .Prompt("TIM20 Channel 2 Complementary Output polarity")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("TIM20 Channel 2 Complementary Output polarity");
        }

        if (Symbols.At32Tim20Ch2nout.Value)
        {
            At32Tim20Ch2nidle = this.Config<int>("AT32_TIM20_CH2NIDLE")
                .Prompt("TIM20 Channel 2 Complementary Output IDLE")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("TIM20 Channel 2 Complementary Output IDLE");
        }

        if (Symbols.At32Tim20Ch3out.Value)
        {
            At32Tim20Ch3pol = this.Config<int>("AT32_TIM20_CH3POL")
                .Prompt("TIM20 Channel 3 Output polarity")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("TIM20 Channel 3 output polarity");
        }

        if (Symbols.At32Tim20Ch3out.Value)
        {
            At32Tim20Ch3idle = this.Config<int>("AT32_TIM20_CH3IDLE")
                .Prompt("TIM20 Channel 3 Output IDLE")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("TIM20 Channel 3 output IDLE");
        }

        if (Symbols.At32Tim20Ch3nout.Value)
        {
            At32Tim20Ch3npol = this.Config<int>("AT32_TIM20_CH3NPOL")
                .Prompt("TIM20 Channel 3 Complementary Output polarity")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("TIM20 Channel 3 Complementary Output polarity");
        }

        if (Symbols.At32Tim20Ch3nout.Value)
        {
            At32Tim20Ch3nidle = this.Config<int>("AT32_TIM20_CH3NIDLE")
                .Prompt("TIM20 Channel 3 Complementary Output IDLE")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("TIM20 Channel 3 Complementary Output IDLE");
        }

        if (Symbols.At32Tim20Ch4out.Value)
        {
            At32Tim20Ch4pol = this.Config<int>("AT32_TIM20_CH4POL")
                .Prompt("TIM20 Channel 4 Output polarity")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("TIM20 Channel 4 output polarity");
        }

        if (Symbols.At32Tim20Ch4out.Value)
        {
            At32Tim20Ch4idle = this.Config<int>("AT32_TIM20_CH4IDLE")
                .Prompt("TIM20 Channel 4 Output IDLE")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("TIM20 Channel 4 output IDLE");
        }

        if (Symbols.At32Tim20Ch5out.Value)
        {
            At32Tim20Ch5pol = this.Config<int>("AT32_TIM20_CH5POL")
                .Prompt("TIM20 Channel 5 Output polarity")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("TIM20 Channel 5 output polarity");
        }

        if (Symbols.At32Tim20Ch5out.Value)
        {
            At32Tim20Ch5idle = this.Config<int>("AT32_TIM20_CH5IDLE")
                .Prompt("TIM20 Channel 5 Output IDLE")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("TIM20 Channel 5 output IDLE");
        }

        if (Symbols.At32Tim20Ch6out.Value)
        {
            At32Tim20Ch6pol = this.Config<int>("AT32_TIM20_CH6POL")
                .Prompt("TIM20 Channel 6 Output polarity")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("TIM20 Channel 6 output polarity");
        }

        if (Symbols.At32Tim20Ch6out.Value)
        {
            At32Tim20Ch6idle = this.Config<int>("AT32_TIM20_CH6IDLE")
                .Prompt("TIM20 Channel 6 Output IDLE")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("TIM20 Channel 6 output IDLE");
        }
    }
}

internal sealed class At32SerialDriverConfigurationMenu : Menu
{
    public Config<int> At32SerialRxdmaBufferSize { get; private set; } = null!;
    public Config<bool> At32SerialDisableReordering { get; private set; } = null!;
    public Config<bool> At32FlowcontrolBroken { get; private set; } = null!;
    public Config<bool> At32UsartBreaks { get; private set; } = null!;
    public Config<bool> At32SerialbrkBsdcompat { get; private set; } = null!;
    public Config<bool> At32UsartSinglewire { get; private set; } = null!;

    internal At32SerialDriverConfigurationMenu() : base("Serial Driver Configuration")
    {
        if (Symbols.At32UsartRxdma.Value)
        {
            At32SerialRxdmaBufferSize = this.Config<int>("AT32_SERIAL_RXDMA_BUFFER_SIZE")
                .Prompt("Rx DMA buffer size")
                .Default(32)
                .Range(static () => RuleValue.From("32"), static () => RuleValue.From("4096"))
                .Help("The DMA buffer size when using RX DMA to emulate a FIFO.\n\nWhen streaming data, the generic serial layer will be called\nevery time the FIFO receives half or this number of bytes.\n\nValue given here will be rounded up to next multiple of 4 bytes.");
        }

        At32SerialDisableReordering = this.Config<bool>("AT32_SERIAL_DISABLE_REORDERING")
            .Prompt("Disable reordering of ttySx devices.")
            .Default(false)
            .Help("NuttX per default reorders the serial ports (/dev/ttySx) so that the\nconsole is always on /dev/ttyS0. If more than one UART is in use this\ncan, however, have the side-effect that all port mappings\n(hardware USART1 -> /dev/ttyS0) change if the console is moved to another\nUART. This is in particular relevant if a project uses the USB console\nin some boards and a serial console in other boards, but does not\nwant the side effect of having all serial port names change when just\nthe console is moved from serial to USB.");

        At32FlowcontrolBroken = this.Config<bool>("AT32_FLOWCONTROL_BROKEN")
            .Prompt("Use Software UART RTS flow control")
            .Default(false)
            .Help("Enable UART RTS flow control using Software. Because Artery\nCurrent AT32 have broken HW based RTS behavior (they assert\nnRTS after every byte received)  Enable this setting workaround\nthis issue by using software based management of RTS");

        At32UsartBreaks = this.Config<bool>("AT32_USART_BREAKS")
            .Prompt("Add TIOxSBRK to support sending Breaks")
            .Default(false)
            .Help("Add TIOCxBRK routines to send a line break per the AT32 manual, the\nbreak will be a pulse based on the value M. This is not a BSD compatible\nbreak.");

        if (At32UsartBreaks.Value)
        {
            At32SerialbrkBsdcompat = this.Config<bool>("AT32_SERIALBRK_BSDCOMPAT")
                .Prompt("Use GPIO To send Break")
                .Default(false)
                .Help("Enable using GPIO on the TX pin to send a BSD compatible break:\nTIOCSBRK will start the break and TIOCCBRK will end the break.\nThe current AT32 U[S]ARTS have no way to leave the break on\n(TX=LOW) because software starts the break and then the hardware\nautomatically clears the break. This makes it difficult to send\na long break.");
        }

        if (Symbols.At32Usart.Value)
        {
            At32UsartSinglewire = this.Config<bool>("AT32_USART_SINGLEWIRE")
                .Prompt("Single Wire Support")
                .Default(false)
                .Help("Enable single wire UART support.  The option enables support for the\nTIOCSSINGLEWIRE ioctl in the AT32 serial driver.");
        }
    }
}

internal sealed class At32HciUartDriverConfigurationMenu : Menu
{
    public Config<int> At32HciuartRxdmaBufsize { get; private set; } = null!;
    public Config<Hex> At32HciuartRxdmaprio { get; private set; } = null!;
    public Config<bool> At32HciuartSwRxflow { get; private set; } = null!;
    public Config<int> At32HciuartUpperWatermark { get; private set; } = null!;
    public Config<int> At32HciuartLowerWatermark { get; private set; } = null!;

    internal At32HciUartDriverConfigurationMenu() : base("HCI UART Driver Configuration")
    {
        if (Symbols.At32HciuartRxdma.Value)
        {
            At32HciuartRxdmaBufsize = this.Config<int>("AT32_HCIUART_RXDMA_BUFSIZE")
                .Prompt("Rx DMA buffer size")
                .Default(32)
                .Range(static () => RuleValue.From("32"), static () => RuleValue.From("4096"))
                .Help("The DMA buffer size when using RX DMA to emulate a FIFO.\n\nWhen streaming data, the generic serial layer will be called\nevery time the FIFO receives half or this number of bytes.\n\nValue given here will be rounded up to next multiple of 4 bytes.");
        }

        if (Symbols.At32HciuartRxdma.Value)
        {
            At32HciuartRxdmaprio = this.Config<Hex>("AT32_HCIUART_RXDMAPRIO")
                .Prompt("HCI UART DMA priority")
                .Default(static () => RuleValue.From("0x00001000"))
                .Help("Select HCI UART DMA priority.");
        }

        At32HciuartSwRxflow = this.Config<bool>("AT32_HCIUART_SW_RXFLOW")
            .Prompt("Use Software UART RTS flow control")
            .Default(false)
            .Help("Enable UART RTS flow control using Software.  Current AT32 have\nbroken HW based RTS behavior (they assert nRTS after every byte\nreceived)  Enable this setting workaround this issue by using\nsoftware based management of RTS\n\nIf HCI UART DMA is enabled, this is probably the better selection\nas well. In that case, the Rx DMA buffer will avoid Rx overrun due\nto short, bursty activity.  Software RTS management will probably\nresult in overall better throughput and should still avoid Rx data\noverrun conditions.");

        if (At32HciuartSwRxflow.Value)
        {
            At32HciuartUpperWatermark = this.Config<int>("AT32_HCIUART_UPPER_WATERMARK")
                .Prompt("RTS flow control upper watermark (%)")
                .Default(75)
                .Range(static () => RuleValue.From("2"), static () => RuleValue.From("100"))
                .Help("If software RTS flow control is enable, then RTS will be asserted\nwhen this amount of Rx data has been buffered.  The amount is\nexpressed as a percentage of the Rx buffer size.");
        }

        if (At32HciuartSwRxflow.Value)
        {
            At32HciuartLowerWatermark = this.Config<int>("AT32_HCIUART_LOWER_WATERMARK")
                .Prompt("RTS flow control lower watermark (%)")
                .Default(25)
                .Range(static () => RuleValue.From("1"), static () => RuleValue.From("99"))
                .Help("If software RTS flow control is enable, then RTS will be de-asserted\nwhen there is less than this amount ofdata in the Rx buffere.  The\namount is expressed as a percentage of the Rx buffer size.");
        }
    }
}
