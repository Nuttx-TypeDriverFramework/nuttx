using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Arch.Arm.Src.Lpc43xx;

internal sealed class Lpc43xxMenu : Menu
{
    public enum Lpc43xxChipSelection { Lpc4310fbd144, Lpc4310fet100, Lpc4320fbd144, Lpc4320fet100, Lpc4330fbd144, Lpc4330fet100, Lpc4330fet180, Lpc4330fet256, Lpc4337jbd144, Lpc4337jet100, Lpc4337fet256, Lpc4350fbd208, Lpc4350fet180, Lpc4350fet256, Lpc4353fbd208, Lpc4353fet180, Lpc4353fet256, Lpc4357fet180, Lpc4357fbd208, Lpc4357fet256, Lpc4370fet100 }
    public enum Lpc43xxBootConfiguration { Sram, Spifi, Flasha, Flashb, Cs0flash, Cs1flash, Cs2flash, Cs3flash }
    public Choice<Lpc43xxChipSelection> SelectedLpc43xxChipSelection { get; private set; } = null!;
    public Config<bool> ArchFamilyLpc4310 { get; private set; } = null!;
    public Config<bool> ArchFamilyLpc4320 { get; private set; } = null!;
    public Config<bool> ArchFamilyLpc4330 { get; private set; } = null!;
    public Config<bool> ArchFamilyLpc4337 { get; private set; } = null!;
    public Config<bool> ArchFamilyLpc4350 { get; private set; } = null!;
    public Config<bool> ArchFamilyLpc4353 { get; private set; } = null!;
    public Config<bool> ArchFamilyLpc4357 { get; private set; } = null!;
    public Config<bool> ArchFamilyLpc4370 { get; private set; } = null!;
    public Choice<Lpc43xxBootConfiguration> SelectedLpc43xxBootConfiguration { get; private set; } = null!;
    public Lpc43xxLPC43xxPeripheralSupportMenu LPC43xxPeripheralSupport { get; private set; } = null!;
    public Config<bool> Lpc43GpioIrq { get; private set; } = null!;
    public Lpc43xxInternalMemoryConfigurationMenu InternalMemoryConfiguration { get; private set; } = null!;
    public Lpc43xxExternalMemoryConfigurationMenu ExternalMemoryConfiguration { get; private set; } = null!;
    public Lpc43xxSdMmcConfigurationMenu SdMmcConfiguration { get; private set; } = null!;
    public Lpc43xxEthernetMacConfigurationMenu EthernetMacConfiguration { get; private set; } = null!;
    public Lpc43xxAdcDriverOptionsMenu AdcDriverOptions { get; private set; } = null!;
    public Lpc43xxRs485ConfigurationMenu Rs485Configuration { get; private set; } = null!;
    public Lpc43xxI2cConfigutionMenu I2cConfigution { get; private set; } = null!;
    public Lpc43xxCanDriverOptionsMenu CanDriverOptions { get; private set; } = null!;
    public Lpc43xxUsbHostControllerDriverHcdOptionsMenu UsbHostControllerDriverHcdOptions { get; private set; } = null!;
    public Lpc43xxUsbHostControllerDriverHcdOptionsMenu2 UsbHostControllerDriverHcdOptions2 { get; private set; } = null!;
    public Lpc43xxUsbDeviceControllerDriverDcdOptionsMenu UsbDeviceControllerDriverDcdOptions { get; private set; } = null!;

    internal Lpc43xxMenu()
    {
        this.Comment("LPC43xx Configuration Options");

        if (Symbols.ArchChipLpc43xx.Value)
        {
            SelectedLpc43xxChipSelection = this.Choice<Lpc43xxChipSelection>(choice =>
            {
                choice.Prompt("LPC43XX Chip Selection");
                choice.Default(Lpc43xxChipSelection.Lpc4330fet100);

                choice.Option(Lpc43xxChipSelection.Lpc4310fbd144, "ARCH_CHIP_LPC4310FBD144", "LPC4310FBD144");

                choice.Option(Lpc43xxChipSelection.Lpc4310fet100, "ARCH_CHIP_LPC4310FET100", "LPC4310FET100");

                choice.Option(Lpc43xxChipSelection.Lpc4320fbd144, "ARCH_CHIP_LPC4320FBD144", "LPC4320FBD144");

                choice.Option(Lpc43xxChipSelection.Lpc4320fet100, "ARCH_CHIP_LPC4320FET100", "LPC4320FET100");

                choice.Option(Lpc43xxChipSelection.Lpc4330fbd144, "ARCH_CHIP_LPC4330FBD144", "LPC4330FBD144");

                choice.Option(Lpc43xxChipSelection.Lpc4330fet100, "ARCH_CHIP_LPC4330FET100", "LPC4330FET100");

                choice.Option(Lpc43xxChipSelection.Lpc4330fet180, "ARCH_CHIP_LPC4330FET180", "LPC4330FET180");

                choice.Option(Lpc43xxChipSelection.Lpc4330fet256, "ARCH_CHIP_LPC4330FET256", "LPC4330FET256");

                choice.Option(Lpc43xxChipSelection.Lpc4337jbd144, "ARCH_CHIP_LPC4337JBD144", "LPC4337JBD144");

                choice.Option(Lpc43xxChipSelection.Lpc4337jet100, "ARCH_CHIP_LPC4337JET100", "LPC4337JET100");

                choice.Option(Lpc43xxChipSelection.Lpc4337fet256, "ARCH_CHIP_LPC4337FET256", "LPC4337FET256");

                choice.Option(Lpc43xxChipSelection.Lpc4350fbd208, "ARCH_CHIP_LPC4350FBD208", "LPC4350FBD208");

                choice.Option(Lpc43xxChipSelection.Lpc4350fet180, "ARCH_CHIP_LPC4350FET180", "LPC4350FET180");

                choice.Option(Lpc43xxChipSelection.Lpc4350fet256, "ARCH_CHIP_LPC4350FET256", "LPC4350FET256");

                choice.Option(Lpc43xxChipSelection.Lpc4353fbd208, "ARCH_CHIP_LPC4353FBD208", "LPC4353FBD208");

                choice.Option(Lpc43xxChipSelection.Lpc4353fet180, "ARCH_CHIP_LPC4353FET180", "LPC4353FET180");

                choice.Option(Lpc43xxChipSelection.Lpc4353fet256, "ARCH_CHIP_LPC4353FET256", "LPC4353FET256");

                choice.Option(Lpc43xxChipSelection.Lpc4357fet180, "ARCH_CHIP_LPC4357FET180", "LPC4357FET180");

                choice.Option(Lpc43xxChipSelection.Lpc4357fbd208, "ARCH_CHIP_LPC4357FBD208", "LPC4357FBD208");

                choice.Option(Lpc43xxChipSelection.Lpc4357fet256, "ARCH_CHIP_LPC4357FET256", "LPC4357FET256");

                choice.Option(Lpc43xxChipSelection.Lpc4370fet100, "ARCH_CHIP_LPC4370FET100", "LPC4370FET100");
            });
        }

        ArchFamilyLpc4310 = this.Config<bool>("ARCH_FAMILY_LPC4310")
            .Default(() => SelectedLpc43xxChipSelection.Is(Lpc43xxChipSelection.Lpc4310fbd144) || SelectedLpc43xxChipSelection.Is(Lpc43xxChipSelection.Lpc4310fet100));
        if (Symbols.ArchFamilyLpc4310.Value)
        {
            Symbols.ArchHaveTickless.Value = true;
        }

        ArchFamilyLpc4320 = this.Config<bool>("ARCH_FAMILY_LPC4320")
            .Default(() => SelectedLpc43xxChipSelection.Is(Lpc43xxChipSelection.Lpc4320fbd144) || SelectedLpc43xxChipSelection.Is(Lpc43xxChipSelection.Lpc4320fet100));
        if (Symbols.ArchFamilyLpc4320.Value)
        {
            Symbols.ArchHaveTickless.Value = true;
            Symbols.ArchHaveAhbSramBank1.Value = true;
        }

        ArchFamilyLpc4330 = this.Config<bool>("ARCH_FAMILY_LPC4330")
            .Default(() => SelectedLpc43xxChipSelection.Is(Lpc43xxChipSelection.Lpc4330fbd144) || SelectedLpc43xxChipSelection.Is(Lpc43xxChipSelection.Lpc4330fet100) || SelectedLpc43xxChipSelection.Is(Lpc43xxChipSelection.Lpc4330fet180) || SelectedLpc43xxChipSelection.Is(Lpc43xxChipSelection.Lpc4330fet256) || SelectedLpc43xxChipSelection.Is(Lpc43xxChipSelection.Lpc4337jet100));
        if (Symbols.ArchFamilyLpc4330.Value)
        {
            Symbols.ArchHaveTickless.Value = true;
            Symbols.ArchHaveAhbSramBank1.Value = true;
        }

        ArchFamilyLpc4337 = this.Config<bool>("ARCH_FAMILY_LPC4337")
            .Default(() => SelectedLpc43xxChipSelection.Is(Lpc43xxChipSelection.Lpc4337jbd144) || SelectedLpc43xxChipSelection.Is(Lpc43xxChipSelection.Lpc4337fet256));
        if (Symbols.ArchFamilyLpc4337.Value)
        {
            Symbols.ArchHaveTickless.Value = true;
            Symbols.ArchHaveAhbSramBank1.Value = true;
        }

        ArchFamilyLpc4350 = this.Config<bool>("ARCH_FAMILY_LPC4350")
            .Default(() => SelectedLpc43xxChipSelection.Is(Lpc43xxChipSelection.Lpc4350fbd208) || SelectedLpc43xxChipSelection.Is(Lpc43xxChipSelection.Lpc4350fet180) || SelectedLpc43xxChipSelection.Is(Lpc43xxChipSelection.Lpc4350fet256));
        if (Symbols.ArchFamilyLpc4350.Value)
        {
            Symbols.ArchHaveTickless.Value = true;
            Symbols.ArchHaveAhbSramBank1.Value = true;
        }

        ArchFamilyLpc4353 = this.Config<bool>("ARCH_FAMILY_LPC4353")
            .Default(() => SelectedLpc43xxChipSelection.Is(Lpc43xxChipSelection.Lpc4353fbd208) || SelectedLpc43xxChipSelection.Is(Lpc43xxChipSelection.Lpc4353fet180) || SelectedLpc43xxChipSelection.Is(Lpc43xxChipSelection.Lpc4353fet256));
        if (Symbols.ArchFamilyLpc4353.Value)
        {
            Symbols.ArchHaveTickless.Value = true;
            Symbols.ArchHaveAhbSramBank1.Value = true;
        }

        ArchFamilyLpc4357 = this.Config<bool>("ARCH_FAMILY_LPC4357")
            .Default(() => SelectedLpc43xxChipSelection.Is(Lpc43xxChipSelection.Lpc4357fet180) || SelectedLpc43xxChipSelection.Is(Lpc43xxChipSelection.Lpc4357fbd208) || SelectedLpc43xxChipSelection.Is(Lpc43xxChipSelection.Lpc4357fet256));
        if (Symbols.ArchFamilyLpc4357.Value)
        {
            Symbols.ArchHaveTickless.Value = true;
            Symbols.ArchHaveAhbSramBank1.Value = true;
        }

        ArchFamilyLpc4370 = this.Config<bool>("ARCH_FAMILY_LPC4370")
            .Default(() => SelectedLpc43xxChipSelection.Is(Lpc43xxChipSelection.Lpc4370fet100));
        if (Symbols.ArchFamilyLpc4370.Value)
        {
            Symbols.ArchHaveTickless.Value = true;
            Symbols.ArchHaveAhbSramBank1.Value = true;
        }

        if (Symbols.ArchChipLpc43xx.Value)
        {
            SelectedLpc43xxBootConfiguration = this.Choice<Lpc43xxBootConfiguration>(choice =>
            {
                choice.Prompt("LPC43XX Boot Configuration");
                choice.Default(Lpc43xxBootConfiguration.Sram);
                choice.Help("The startup code needs to know if the code is running from internal FLASH,\nexternal FLASH, SPIFI, or SRAM in order to initialize properly.  Note that\na boot device is not specified for cases where the code is copied into SRAM;\nthose cases are all covered by LPC43_BOOT_SRAM.");

                choice.Option(Lpc43xxBootConfiguration.Sram, "LPC43_BOOT_SRAM", "Running from SRAM");

                choice.Option(Lpc43xxBootConfiguration.Spifi, "LPC43_BOOT_SPIFI", "Running from QuadFLASH");

                choice.Option(Lpc43xxBootConfiguration.Flasha, "LPC43_BOOT_FLASHA", "Running in internal FLASHA");

                choice.Option(Lpc43xxBootConfiguration.Flashb, "LPC43_BOOT_FLASHB", "Running in internal FLASHB");

                choice.Option(Lpc43xxBootConfiguration.Cs0flash, "LPC43_BOOT_CS0FLASH", "Running in external FLASH CS0");

                choice.Option(Lpc43xxBootConfiguration.Cs1flash, "LPC43_BOOT_CS1FLASH", "Running in external FLASH CS1");

                choice.Option(Lpc43xxBootConfiguration.Cs2flash, "LPC43_BOOT_CS2FLASH", "Running in external FLASH CS2");

                choice.Option(Lpc43xxBootConfiguration.Cs3flash, "LPC43_BOOT_CS3FLASH", "Running in external FLASH CS3");
            });
        }

        LPC43xxPeripheralSupport = this.Add(new Lpc43xxLPC43xxPeripheralSupportMenu());

        Lpc43GpioIrq = this.Config<bool>("LPC43_GPIO_IRQ")
            .Prompt("GPIO interrupt support")
            .Default(false)
            .Help("Enable support for GPIO interrupts");

        InternalMemoryConfiguration = this.Add(new Lpc43xxInternalMemoryConfigurationMenu());

        ExternalMemoryConfiguration = this.Add(new Lpc43xxExternalMemoryConfigurationMenu());

        if (Symbols.Lpc43Sdmmc.Value)
        {
            SdMmcConfiguration = this.Add(new Lpc43xxSdMmcConfigurationMenu());
        }

        if (Symbols.Lpc43Ethernet.Value)
        {
            EthernetMacConfiguration = this.Add(new Lpc43xxEthernetMacConfigurationMenu());
        }

        if (Symbols.Lpc43Adc0.Value || Symbols.Lpc43Adc1.Value)
        {
            AdcDriverOptions = this.Add(new Lpc43xxAdcDriverOptionsMenu());
        }

        Rs485Configuration = this.Add(new Lpc43xxRs485ConfigurationMenu());

        if (Symbols.Lpc43I2c0.Value)
        {
            I2cConfigution = this.Add(new Lpc43xxI2cConfigutionMenu());
        }

        if (Symbols.Lpc43Can0.Value || Symbols.Lpc43Can1.Value)
        {
            CanDriverOptions = this.Add(new Lpc43xxCanDriverOptionsMenu());
        }

        if (Symbols.Lpc43Usbotg.Value && Symbols.Usbhost.Value)
        {
            UsbHostControllerDriverHcdOptions = this.Add(new Lpc43xxUsbHostControllerDriverHcdOptionsMenu());
        }

        if (Symbols.Lpc43Usbotg.Value && Symbols.Usbhost.Value)
        {
            UsbHostControllerDriverHcdOptions2 = this.Add(new Lpc43xxUsbHostControllerDriverHcdOptionsMenu2());
        }

        if (Symbols.Lpc43Usb0.Value || Symbols.Lpc43Usb1.Value)
        {
            UsbDeviceControllerDriverDcdOptions = this.Add(new Lpc43xxUsbDeviceControllerDriverDcdOptionsMenu());
        }
    }
}

internal sealed class Lpc43xxLPC43xxPeripheralSupportMenu : Menu
{
    public Config<bool> Lpc43Adc0 { get; private set; } = null!;
    public Config<bool> Lpc43Adc1 { get; private set; } = null!;
    public Config<bool> Lpc43Atimer { get; private set; } = null!;
    public Config<bool> Lpc43Can0 { get; private set; } = null!;
    public Config<bool> Lpc43Can1 { get; private set; } = null!;
    public Config<bool> Lpc43Dac { get; private set; } = null!;
    public Config<bool> Lpc43Emc { get; private set; } = null!;
    public Config<bool> Lpc43Ethernet { get; private set; } = null!;
    public Config<bool> Lpc43Evntmntr { get; private set; } = null!;
    public Config<bool> Lpc43Gpdma { get; private set; } = null!;
    public Config<bool> Lpc43I2c0 { get; private set; } = null!;
    public Config<bool> Lpc43I2c1 { get; private set; } = null!;
    public Config<bool> Lpc43I2s0 { get; private set; } = null!;
    public Config<bool> Lpc43I2s1 { get; private set; } = null!;
    public Config<bool> Lpc43Lcd { get; private set; } = null!;
    public Config<bool> Lpc43Mcpwm { get; private set; } = null!;
    public Config<bool> Lpc43Qei { get; private set; } = null!;
    public Config<bool> Lpc43Rit { get; private set; } = null!;
    public Config<int> Lpc43RitRes { get; private set; } = null!;
    public Config<bool> Lpc43Rtc { get; private set; } = null!;
    public Config<bool> Lpc43Sct { get; private set; } = null!;
    public Config<bool> Lpc43Sdmmc { get; private set; } = null!;
    public Config<bool> Lpc43Spi { get; private set; } = null!;
    public Config<bool> Lpc43Spifi { get; private set; } = null!;
    public Config<bool> Lpc43Ssp0 { get; private set; } = null!;
    public Config<bool> Lpc43Ssp1 { get; private set; } = null!;
    public Config<bool> Lpc43Tmr0 { get; private set; } = null!;
    public Config<bool> Lpc43Tmr1 { get; private set; } = null!;
    public Config<bool> Lpc43Tmr2 { get; private set; } = null!;
    public Config<bool> Lpc43Tmr3 { get; private set; } = null!;
    public Config<bool> Lpc43Timer { get; private set; } = null!;
    public Config<bool> Lpc43Usart0 { get; private set; } = null!;
    public Config<bool> Lpc43Uart1 { get; private set; } = null!;
    public Config<bool> Lpc43Usart2 { get; private set; } = null!;
    public Config<bool> Lpc43Usart3 { get; private set; } = null!;
    public Config<bool> Lpc43Usbotg { get; private set; } = null!;
    public Config<bool> Lpc43Usb0 { get; private set; } = null!;
    public Config<bool> Lpc43Usb1 { get; private set; } = null!;
    public Config<bool> Lpc43Wwdt { get; private set; } = null!;

    internal Lpc43xxLPC43xxPeripheralSupportMenu() : base("LPC43xx Peripheral Support")
    {
        Lpc43Adc0 = this.Config<bool>("LPC43_ADC0")
            .Prompt("ADC0")
            .Default(false);

        Lpc43Adc1 = this.Config<bool>("LPC43_ADC1")
            .Prompt("ADC1")
            .Default(false);

        Lpc43Atimer = this.Config<bool>("LPC43_ATIMER")
            .Prompt("Alarm timer")
            .Default(false);

        Lpc43Can0 = this.Config<bool>("LPC43_CAN0")
            .Prompt("C_CAN0")
            .Default(false);

        Lpc43Can1 = this.Config<bool>("LPC43_CAN1")
            .Prompt("C_CAN1")
            .Default(false);

        Lpc43Dac = this.Config<bool>("LPC43_DAC")
            .Prompt("DAC")
            .Default(false);

        Lpc43Emc = this.Config<bool>("LPC43_EMC")
            .Prompt("External Memory Controller (EMC)")
            .Default(false);
        if (Symbols.Lpc43Emc.Value)
        {
            Symbols.ArchHaveExtsdram0.Value = true;
            Symbols.ArchHaveExtsdram1.Value = true;
            Symbols.ArchHaveExtsdram2.Value = true;
            Symbols.ArchHaveExtsdram3.Value = true;
        }

        Lpc43Ethernet = this.Config<bool>("LPC43_ETHERNET")
            .Prompt("Ethernet")
            .Default(false);
        if (Symbols.Lpc43Ethernet.Value)
        {
            Symbols.Netdevices.Value = true;
            Symbols.ArchHavePhy.Value = true;
        }

        Lpc43Evntmntr = this.Config<bool>("LPC43_EVNTMNTR")
            .Prompt("Event Monitor")
            .Default(false);

        Lpc43Gpdma = this.Config<bool>("LPC43_GPDMA")
            .Prompt("GPDMA")
            .Default(false);

        Lpc43I2c0 = this.Config<bool>("LPC43_I2C0")
            .Prompt("I2C0")
            .Default(false);

        Lpc43I2c1 = this.Config<bool>("LPC43_I2C1")
            .Prompt("I2C1")
            .Default(false);

        Lpc43I2s0 = this.Config<bool>("LPC43_I2S0")
            .Prompt("I2S0")
            .Default(false);

        Lpc43I2s1 = this.Config<bool>("LPC43_I2S1")
            .Prompt("I2S1")
            .Default(false);

        Lpc43Lcd = this.Config<bool>("LPC43_LCD")
            .Prompt("LCD")
            .Default(false);

        Lpc43Mcpwm = this.Config<bool>("LPC43_MCPWM")
            .Prompt("Motor Control PWM (MCPWM)")
            .Default(false);

        Lpc43Qei = this.Config<bool>("LPC43_QEI")
            .Prompt("Quadrature Controller Interface (QEI)")
            .Default(false);

        Lpc43Rit = this.Config<bool>("LPC43_RIT")
            .Prompt("Repetitive Interrupt Timer (RIT)")
            .Default(false);

        if (Lpc43Rit.Value)
        {
            Lpc43RitRes = this.Config<int>("LPC43_RIT_RES")
                .Prompt("Interrupt schedule resolution (nS)")
                .Default(250);
        }

        Lpc43Rtc = this.Config<bool>("LPC43_RTC")
            .Prompt("Real Time Clock (RTC)")
            .Default(false);

        Lpc43Sct = this.Config<bool>("LPC43_SCT")
            .Prompt("State Configurable Timer (SCT)")
            .Default(false);

        Lpc43Sdmmc = this.Config<bool>("LPC43_SDMMC")
            .Prompt("SD/MMC")
            .Default(false);
        if (Symbols.Lpc43Sdmmc.Value)
        {
            Symbols.ArchHaveSdio.Value = true;
            Symbols.SdioBlocksetup.Value = true;
        }

        Lpc43Spi = this.Config<bool>("LPC43_SPI")
            .Prompt("SPI")
            .Default(false);

        Lpc43Spifi = this.Config<bool>("LPC43_SPIFI")
            .Prompt("SPI Flash Interface (SPIFI)")
            .Default(false);

        Lpc43Ssp0 = this.Config<bool>("LPC43_SSP0")
            .Prompt("SSP0")
            .Default(false);

        Lpc43Ssp1 = this.Config<bool>("LPC43_SSP1")
            .Prompt("SSP1")
            .Default(false);

        Lpc43Tmr0 = this.Config<bool>("LPC43_TMR0")
            .Prompt("Timer 0")
            .Default(false);
        if (Symbols.Lpc43Tmr0.Value)
        {
            Symbols.Lpc43Timer.Value = true;
        }

        Lpc43Tmr1 = this.Config<bool>("LPC43_TMR1")
            .Prompt("Timer 1")
            .Default(false);

        Lpc43Tmr2 = this.Config<bool>("LPC43_TMR2")
            .Prompt("Timer 2")
            .Default(false);
        if (Symbols.Lpc43Tmr2.Value)
        {
            Symbols.Lpc43Timer.Value = true;
        }

        Lpc43Tmr3 = this.Config<bool>("LPC43_TMR3")
            .Prompt("Timer 3")
            .Default(false);
        if (Symbols.Lpc43Tmr3.Value)
        {
            Symbols.Lpc43Timer.Value = true;
        }

        Lpc43Timer = this.Config<bool>("LPC43_TIMER")
            .Default(false);
        if (Symbols.Lpc43Timer.Value)
        {
            Symbols.ArchHaveExtclk.Value = true;
        }

        Lpc43Usart0 = this.Config<bool>("LPC43_USART0")
            .Prompt("USART0")
            .Default(false);
        if (Symbols.Lpc43Usart0.Value)
        {
            Symbols.Usart0Serialdriver.Value = true;
            Symbols.ArchHaveSerialTermios.Value = true;
        }

        Lpc43Uart1 = this.Config<bool>("LPC43_UART1")
            .Prompt("UART1")
            .Default(false);
        if (Symbols.Lpc43Uart1.Value)
        {
            Symbols.Uart1Serialdriver.Value = true;
            Symbols.ArchHaveSerialTermios.Value = true;
        }

        Lpc43Usart2 = this.Config<bool>("LPC43_USART2")
            .Prompt("USART2")
            .Default(false);
        if (Symbols.Lpc43Usart2.Value)
        {
            Symbols.Usart2Serialdriver.Value = true;
            Symbols.ArchHaveSerialTermios.Value = true;
        }

        Lpc43Usart3 = this.Config<bool>("LPC43_USART3")
            .Prompt("USART3")
            .Default(false);
        if (Symbols.Lpc43Usart3.Value)
        {
            Symbols.Usart3Serialdriver.Value = true;
            Symbols.ArchHaveSerialTermios.Value = true;
        }

        Lpc43Usbotg = this.Config<bool>("LPC43_USBOTG")
            .Prompt("USB EHCI")
            .Default(false);
        if (Symbols.Lpc43Usbotg.Value)
        {
            if (Symbols.Usbhost.Value)
            {
                Symbols.UsbhostHaveAsynch.Value = true;
            }
        }

        Lpc43Usb0 = this.Config<bool>("LPC43_USB0")
            .Prompt("USB0")
            .Default(false);

        Lpc43Usb1 = this.Config<bool>("LPC43_USB1")
            .Prompt("USB1")
            .Default(false);

        Lpc43Wwdt = this.Config<bool>("LPC43_WWDT")
            .Prompt("Windowing Watchdog Timer (WWDT)")
            .Default(false);
    }
}

internal sealed class Lpc43xxInternalMemoryConfigurationMenu : Menu
{
    public Config<bool> ArchHaveAhbSramBank1 { get; private set; } = null!;
    public Config<bool> Lpc43UseLocsramBank1 { get; private set; } = null!;
    public Config<bool> Lpc43UseAhbsramBank0 { get; private set; } = null!;
    public Config<bool> Lpc43UseAhbsramBank1 { get; private set; } = null!;
    public Config<bool> Lpc43HeapAhbsramBank2 { get; private set; } = null!;

    internal Lpc43xxInternalMemoryConfigurationMenu() : base("Internal Memory Configuration")
    {
        ArchHaveAhbSramBank1 = this.Config<bool>("ARCH_HAVE_AHB_SRAM_BANK1");

        if (!Symbols.Lpc43BootSram.Value)
        {
            Lpc43UseLocsramBank1 = this.Config<bool>("LPC43_USE_LOCSRAM_BANK1")
                .Prompt("Use local SRAM bank 1 memory region")
                .Default(false)
                .Help("Add local SRAM bank 1 memory region.");
        }

        Lpc43UseAhbsramBank0 = this.Config<bool>("LPC43_USE_AHBSRAM_BANK0")
            .Prompt("Use AHB SRAM bank 0 memory region")
            .Default(false)
            .Help("Add local AHB SRAM bank 0 memory region.");

        if (ArchHaveAhbSramBank1.Value)
        {
            Lpc43UseAhbsramBank1 = this.Config<bool>("LPC43_USE_AHBSRAM_BANK1")
                .Prompt("Use AHB SRAM bank 1 memory region")
                .Default(false)
                .Help("Add local AHB SRAM bank 1 memory region.");
        }

        Lpc43HeapAhbsramBank2 = this.Config<bool>("LPC43_HEAP_AHBSRAM_BANK2")
            .Prompt("Use AHB SRAM bank 2 (ETB SRAM) memory region")
            .Default(false)
            .Help("Add local AHB SRAM bank 2 (ETB SRAM) memory region.");
    }
}

internal sealed class Lpc43xxExternalMemoryConfigurationMenu : Menu
{
    public Config<bool> ArchHaveExtsdram0 { get; private set; } = null!;
    public Config<bool> ArchHaveExtsdram1 { get; private set; } = null!;
    public Config<bool> ArchHaveExtsdram2 { get; private set; } = null!;
    public Config<bool> ArchHaveExtsdram3 { get; private set; } = null!;
    public Config<bool> Lpc43Extsdram0 { get; private set; } = null!;
    public Config<int> Lpc43Extsdram0Size { get; private set; } = null!;
    public Config<bool> Lpc43Extsdram0Heap { get; private set; } = null!;
    public Config<bool> Lpc43Extsdram1 { get; private set; } = null!;
    public Config<int> Lpc43Extsdram1Size { get; private set; } = null!;
    public Config<bool> Lpc43Extsdram1Heap { get; private set; } = null!;
    public Config<bool> Lpc43Extsdram2 { get; private set; } = null!;
    public Config<int> Lpc43Extsdram2Size { get; private set; } = null!;
    public Config<bool> Lpc43Extsdram2Heap { get; private set; } = null!;
    public Config<bool> Lpc43Extsdram3 { get; private set; } = null!;
    public Config<int> Lpc43Extsdram3Size { get; private set; } = null!;
    public Config<bool> Lpc43Extsdram3Heap { get; private set; } = null!;

    internal Lpc43xxExternalMemoryConfigurationMenu() : base("External Memory Configuration")
    {
        ArchHaveExtsdram0 = this.Config<bool>("ARCH_HAVE_EXTSDRAM0");

        ArchHaveExtsdram1 = this.Config<bool>("ARCH_HAVE_EXTSDRAM1");

        ArchHaveExtsdram2 = this.Config<bool>("ARCH_HAVE_EXTSDRAM2");

        ArchHaveExtsdram3 = this.Config<bool>("ARCH_HAVE_EXTSDRAM3");

        if (ArchHaveExtsdram0.Value)
        {
            Lpc43Extsdram0 = this.Config<bool>("LPC43_EXTSDRAM0")
                .Prompt("Configure external SDRAM0 (on DYNCS0)")
                .Default(false)
                .Help("Configure external SDRAM memory and, if applicable, map then external\nSDRAM into the memory map.");
            if (Symbols.Lpc43Extsdram0.Value)
            {
                Symbols.ArchHaveExtsdram.Raw = "y";
            }
        }

        if (Lpc43Extsdram0.Value)
        {
            Lpc43Extsdram0Size = this.Config<int>("LPC43_EXTSDRAM0_SIZE")
                .Prompt("External SDRAM0 size")
                .Default(0)
                .Help("Size of the external SDRAM on DYNCS0 in bytes.");

            Lpc43Extsdram0Heap = this.Config<bool>("LPC43_EXTSDRAM0_HEAP")
                .Prompt("Add external SDRAM on DYNCS0 to the heap")
                .Default(true)
                .Help("Add the external SDRAM on DYNCS0 into the heap.");
        }

        if (ArchHaveExtsdram1.Value)
        {
            Lpc43Extsdram1 = this.Config<bool>("LPC43_EXTSDRAM1")
                .Prompt("Configure external SDRAM1 (on DYNCS1)")
                .Default(false)
                .Help("Configure external SDRAM memory, if applicable, map then external\nSDRAM into the memory map.");
            if (Symbols.Lpc43Extsdram1.Value)
            {
                Symbols.ArchHaveExtsdram.Raw = "y";
            }
        }

        if (Lpc43Extsdram1.Value)
        {
            Lpc43Extsdram1Size = this.Config<int>("LPC43_EXTSDRAM1_SIZE")
                .Prompt("External SDRAM1 size")
                .Default(0)
                .Help("Size of the external SDRAM on DYNCS1 in bytes.");

            Lpc43Extsdram1Heap = this.Config<bool>("LPC43_EXTSDRAM1_HEAP")
                .Prompt("Add external SDRAM on DYNCS1 to the heap")
                .Default(true)
                .Help("Add the external SDRAM on DYNCS1 into the heap.");
        }

        if (ArchHaveExtsdram2.Value)
        {
            Lpc43Extsdram2 = this.Config<bool>("LPC43_EXTSDRAM2")
                .Prompt("Configure external SDRAM2 (on DYNCS2)")
                .Default(false)
                .Help("Configure external SDRAM memory, if applicable, map then external\nSDRAM into the memory map.");
            if (Symbols.Lpc43Extsdram2.Value)
            {
                Symbols.ArchHaveExtsdram.Raw = "y";
            }
        }

        if (Lpc43Extsdram2.Value)
        {
            Lpc43Extsdram2Size = this.Config<int>("LPC43_EXTSDRAM2_SIZE")
                .Prompt("External SDRAM2 size")
                .Default(0)
                .Help("Size of the external SDRAM on DYNCS2 in bytes.");

            Lpc43Extsdram2Heap = this.Config<bool>("LPC43_EXTSDRAM2_HEAP")
                .Prompt("Add external SDRAM on DYNCS2 to the heap")
                .Default(true)
                .Help("Add the external SDRAM on DYNCS2 into the heap.");
        }

        if (ArchHaveExtsdram3.Value)
        {
            Lpc43Extsdram3 = this.Config<bool>("LPC43_EXTSDRAM3")
                .Prompt("Configure external SDRAM3 (on DYNCS3)")
                .Default(false)
                .Help("Configure external SDRAM memory, if applicable, map then external\nSDRAM into the memory map.");
            if (Symbols.Lpc43Extsdram3.Value)
            {
                Symbols.ArchHaveExtsdram.Raw = "y";
            }
        }

        if (Lpc43Extsdram3.Value)
        {
            Lpc43Extsdram3Size = this.Config<int>("LPC43_EXTSDRAM3_SIZE")
                .Prompt("External SDRAM3 size")
                .Default(0)
                .Help("Size of the external SDRAM in bytes.");

            Lpc43Extsdram3Heap = this.Config<bool>("LPC43_EXTSDRAM3_HEAP")
                .Prompt("Add external SDRAM on DYNCS3 to the heap")
                .Default(true)
                .Help("Add the external SDRAM on DYNCS3 into the heap.");
        }
    }
}

internal sealed class Lpc43xxSdMmcConfigurationMenu : Menu
{
    public Config<bool> Lpc43SdmmcPwrctrl { get; private set; } = null!;
    public Config<bool> Lpc43SdmmcDma { get; private set; } = null!;
    public Config<bool> Lpc43SdmmcRegdebug { get; private set; } = null!;

    internal Lpc43xxSdMmcConfigurationMenu() : base("SD/MMC Configuration")
    {
        Lpc43SdmmcPwrctrl = this.Config<bool>("LPC43_SDMMC_PWRCTRL")
            .Prompt("Power-enable pin")
            .Default(false)
            .Help("Select if the board supports a power-enable pin that must be selected\nto provide power to the SD card.");

        Lpc43SdmmcDma = this.Config<bool>("LPC43_SDMMC_DMA")
            .Prompt("Support DMA data transfers")
            .Default(true)
            .Help("Support DMA data transfers.");
        if (Symbols.Lpc43SdmmcDma.Value)
        {
            Symbols.SdioDma.Value = true;
        }

        if (Symbols.DebugMemcardInfo.Value)
        {
            Lpc43SdmmcRegdebug = this.Config<bool>("LPC43_SDMMC_REGDEBUG")
                .Prompt("Register level debug")
                .Default(false)
                .Help("Output detailed register-level SD/MMC debug information.");
        }
    }
}

internal sealed class Lpc43xxEthernetMacConfigurationMenu : Menu
{
    public Config<int> Lpc43Phyaddr { get; private set; } = null!;
    public Config<bool> Lpc43Phyinit { get; private set; } = null!;
    public Config<bool> Lpc43Mii { get; private set; } = null!;
    public Config<bool> Lpc43Autoneg { get; private set; } = null!;
    public Config<bool> Lpc43Ethfd { get; private set; } = null!;
    public Config<bool> Lpc43Eth100mbps { get; private set; } = null!;
    public Config<int> Lpc43Physr { get; private set; } = null!;
    public Config<bool> Lpc43PhysrAltconfig { get; private set; } = null!;
    public Config<Hex> Lpc43PhysrSpeed { get; private set; } = null!;
    public Config<Hex> Lpc43Physr100mbps { get; private set; } = null!;
    public Config<Hex> Lpc43PhysrMode { get; private set; } = null!;
    public Config<Hex> Lpc43PhysrFullduplex { get; private set; } = null!;
    public Config<Hex> Lpc43PhysrAltmode { get; private set; } = null!;
    public Config<Hex> Lpc43Physr10hd { get; private set; } = null!;
    public Config<Hex> Lpc43Physr100hd { get; private set; } = null!;
    public Config<Hex> Lpc43Physr10fd { get; private set; } = null!;
    public Config<Hex> Lpc43Physr100fd { get; private set; } = null!;
    public Config<bool> Lpc43Rmii { get; private set; } = null!;
    public Config<bool> Lpc43EthernetRegdebug { get; private set; } = null!;

    internal Lpc43xxEthernetMacConfigurationMenu() : base("Ethernet MAC configuration")
    {
        Lpc43Phyaddr = this.Config<int>("LPC43_PHYADDR")
            .Prompt("PHY address")
            .Default(1)
            .Help("The 5-bit address of the PHY on the board.  Default: 1");

        Lpc43Phyinit = this.Config<bool>("LPC43_PHYINIT")
            .Prompt("Board-specific PHY Initialization")
            .Default(false)
            .Help("Some boards require specialized initialization of the PHY before it can be used.\nThis may include such things as configuring GPIOs, resetting the PHY, etc.  If\nLPC43_PHYINIT is defined in the configuration then the board specific logic must\nprovide lpc43_phyinitialize();  The LPC43 Ethernet driver will call this function\none time before it first uses the PHY.");

        Lpc43Mii = this.Config<bool>("LPC43_MII")
            .Prompt("Use MII interface")
            .Default(false)
            .Help("Support Ethernet MII interface.");

        Lpc43Autoneg = this.Config<bool>("LPC43_AUTONEG")
            .Prompt("Use autonegotiation")
            .Default(true)
            .Help("Use PHY autonegotiation to determine speed and mode");

        if (!Lpc43Autoneg.Value)
        {
            Lpc43Ethfd = this.Config<bool>("LPC43_ETHFD")
                .Prompt("Full duplex")
                .Default(false)
                .Help("If LPC43_AUTONEG is not defined, then this may be defined to select full duplex\nmode. Default: half-duplex");
        }

        if (!Lpc43Autoneg.Value)
        {
            Lpc43Eth100mbps = this.Config<bool>("LPC43_ETH100MBPS")
                .Prompt("100 Mbps")
                .Default(false)
                .Help("If LPC43_AUTONEG is not defined, then this may be defined to select 100 MBps\nspeed.  Default: 10 Mbps");
        }

        if (Lpc43Autoneg.Value)
        {
            Lpc43Physr = this.Config<int>("LPC43_PHYSR")
                .Prompt("PHY Status Register Address (decimal)")
                .Help("This must be provided if LPC43_AUTONEG is defined.  The PHY status register\naddress may diff from PHY to PHY.  This configuration sets the address of\nthe PHY status register.");
        }

        if (Lpc43Autoneg.Value)
        {
            Lpc43PhysrAltconfig = this.Config<bool>("LPC43_PHYSR_ALTCONFIG")
                .Prompt("PHY Status Alternate Bit Layout")
                .Default(false)
                .Help("Different PHYs present speed and mode information in different ways.  Some\nwill present separate information for speed and mode (this is the default).\nThose PHYs, for example, may provide a 10/100 Mbps indication and a separate\nfull/half duplex indication. This options selects an alternative representation\nwhere speed and mode information are combined.  This might mean, for example,\nseparate bits for 10HD, 100HD, 10FD and 100FD.");
        }

        if (Lpc43Autoneg.Value && !Lpc43PhysrAltconfig.Value)
        {
            Lpc43PhysrSpeed = this.Config<Hex>("LPC43_PHYSR_SPEED")
                .Prompt("PHY Speed Mask")
                .Help("This must be provided if LPC43_AUTONEG is defined.  This provides bit mask\nfor isolating the 10 or 100MBps speed indication.");
        }

        if (Lpc43Autoneg.Value && !Lpc43PhysrAltconfig.Value)
        {
            Lpc43Physr100mbps = this.Config<Hex>("LPC43_PHYSR_100MBPS")
                .Prompt("PHY 100Mbps Speed Value")
                .Help("This must be provided if LPC43_AUTONEG is defined.  This provides the value\nof the speed bit(s) indicating 100MBps speed.");
        }

        if (Lpc43Autoneg.Value && !Lpc43PhysrAltconfig.Value)
        {
            Lpc43PhysrMode = this.Config<Hex>("LPC43_PHYSR_MODE")
                .Prompt("PHY Mode Mask")
                .Help("This must be provided if LPC43_AUTONEG is defined.  This provide bit mask\nfor isolating the full or half duplex mode bits.");
        }

        if (Lpc43Autoneg.Value && !Lpc43PhysrAltconfig.Value)
        {
            Lpc43PhysrFullduplex = this.Config<Hex>("LPC43_PHYSR_FULLDUPLEX")
                .Prompt("PHY Full Duplex Mode Value")
                .Help("This must be provided if LPC43_AUTONEG is defined.  This provides the\nvalue of the mode bits indicating full duplex mode.");
        }

        if (Lpc43Autoneg.Value && Lpc43PhysrAltconfig.Value)
        {
            Lpc43PhysrAltmode = this.Config<Hex>("LPC43_PHYSR_ALTMODE")
                .Prompt("PHY Mode Mask")
                .Help("This must be provided if LPC43_AUTONEG is defined.  This provide bit mask\nfor isolating the speed and full/half duplex mode bits.");
        }

        if (Lpc43Autoneg.Value && Lpc43PhysrAltconfig.Value)
        {
            Lpc43Physr10hd = this.Config<Hex>("LPC43_PHYSR_10HD")
                .Prompt("10MBase-T Half Duplex Value")
                .Help("This must be provided if LPC43_AUTONEG is defined.  This is the value\nunder the bit mask that represents the 10Mbps, half duplex setting.");
        }

        if (Lpc43Autoneg.Value && Lpc43PhysrAltconfig.Value)
        {
            Lpc43Physr100hd = this.Config<Hex>("LPC43_PHYSR_100HD")
                .Prompt("100Base-T Half Duplex Value")
                .Help("This must be provided if LPC43_AUTONEG is defined.  This is the value\nunder the bit mask that represents the 100Mbps, half duplex setting.");
        }

        if (Lpc43Autoneg.Value && Lpc43PhysrAltconfig.Value)
        {
            Lpc43Physr10fd = this.Config<Hex>("LPC43_PHYSR_10FD")
                .Prompt("10Base-T Full Duplex Value")
                .Help("This must be provided if LPC43_AUTONEG is defined.  This is the value\nunder the bit mask that represents the 10Mbps, full duplex setting.");
        }

        if (Lpc43Autoneg.Value && Lpc43PhysrAltconfig.Value)
        {
            Lpc43Physr100fd = this.Config<Hex>("LPC43_PHYSR_100FD")
                .Prompt("100Base-T Full Duplex Value")
                .Help("This must be provided if LPC43_AUTONEG is defined.  This is the value\nunder the bit mask that represents the 100Mbps, full duplex setting.");
        }

        Lpc43Rmii = this.Config<bool>("LPC43_RMII")
            .Default(() => !Lpc43Mii.Value);

        if (Symbols.DebugNetInfo.Value)
        {
            Lpc43EthernetRegdebug = this.Config<bool>("LPC43_ETHERNET_REGDEBUG")
                .Prompt("Register-Level Debug")
                .Default(false)
                .Help("Enable very low-level register access debug.  Depends on CONFIG_DEBUG_NET_INFO.");
        }
    }
}

internal sealed class Lpc43xxAdcDriverOptionsMenu : Menu
{
    public Config<Hex> Lpc43Adc0Mask { get; private set; } = null!;
    public Config<int> Lpc43Adc0Freq { get; private set; } = null!;

    internal Lpc43xxAdcDriverOptionsMenu() : base("ADC driver options")
    {
        Lpc43Adc0Mask = this.Config<Hex>("LPC43_ADC0_MASK")
            .Prompt("ADC0 mask")
            .Default(static () => RuleValue.From("0x01"));

        Lpc43Adc0Freq = this.Config<int>("LPC43_ADC0_FREQ")
            .Prompt("ADC0 frequency")
            .Default(4500000);
    }
}

internal sealed class Lpc43xxRs485ConfigurationMenu : Menu
{
    public Config<bool> Usart0Rs485mode { get; private set; } = null!;
    public Config<bool> Usart0Rs485diroin { get; private set; } = null!;
    public Config<bool> Uart1Rs485mode { get; private set; } = null!;
    public Config<bool> Uart1Rs485Dtrdir { get; private set; } = null!;
    public Config<bool> Usart2Rs485mode { get; private set; } = null!;
    public Config<bool> Usart0Rs485diroin2 { get; private set; } = null!;
    public Config<bool> Usart3Rs485mode { get; private set; } = null!;
    public Config<bool> Usart3Rs485diroin { get; private set; } = null!;

    internal Lpc43xxRs485ConfigurationMenu() : base("RS-485 Configuration")
    {
        if (Symbols.Lpc43Usart0.Value)
        {
            Usart0Rs485mode = this.Config<bool>("USART0_RS485MODE")
                .Prompt("RS-485 on USART0")
                .Default(false)
                .Help("Enable RS-485 interface on USART0.");

            if (Symbols.Usart0Rs485Mode.Raw)
            {
                Usart0Rs485diroin = this.Config<bool>("USART0_RS485DIROIN")
                    .Prompt("Invert direction control pin polarity")
                    .Default(false)
                    .Help("If disabled, control pin will be driven to logic 0 when the\ntransmitter has data to be sent.  It will be driven to logic 1 after\nthe last bit of data has been transmitted.");
            }
        }

        if (Symbols.Lpc43Uart1.Value)
        {
            Uart1Rs485mode = this.Config<bool>("UART1_RS485MODE")
                .Prompt("RS-485 on UART1")
                .Default(false)
                .Help("Enable RS-485 interface on USRT1.");

            Uart1Rs485Dtrdir = this.Config<bool>("UART1_RS485_DTRDIR")
                .Prompt("UART1 DTR for DIR")
                .Default(false)
                .Help("Use the UART DTR pin for the DIR pin");
        }

        if (Symbols.Lpc43Usart2.Value)
        {
            Usart2Rs485mode = this.Config<bool>("USART2_RS485MODE")
                .Prompt("RS-485 on USART2")
                .Default(false)
                .Help("Enable RS-485 interface on USART2.");

            if (Usart2Rs485mode.Value)
            {
                Usart0Rs485diroin2 = this.Config<bool>("USART0_RS485DIROIN")
                    .Prompt("Invert direction control pin polarity")
                    .Default(false)
                    .Help("If disabled, control pin will be driven to logic 0 when the transmitter has data to be sent.\nIt will be driven to logic 1 after the last bit of data has been transmitted.");
            }
        }

        if (Symbols.Lpc43Usart3.Value)
        {
            Usart3Rs485mode = this.Config<bool>("USART3_RS485MODE")
                .Prompt("RS-485 on USART3")
                .Default(false)
                .Help("Enable RS-485 interface on USART3.");

            if (Usart3Rs485mode.Value)
            {
                Usart3Rs485diroin = this.Config<bool>("USART3_RS485DIROIN")
                    .Prompt("Invert direction control pin polarity")
                    .Default(false)
                    .Help("If disabled, control pin will be driven to logic 0 when the transmitter has data to be sent.\nIt will be driven to logic 1 after the last bit of data has been transmitted.");
            }
        }
    }
}

internal sealed class Lpc43xxI2cConfigutionMenu : Menu
{
    public Config<bool> Lpc43I2c0Superfast { get; private set; } = null!;

    internal Lpc43xxI2cConfigutionMenu() : base("I2C Configution")
    {
        if (Symbols.Lpc43I2c0.Value)
        {
            Lpc43I2c0Superfast = this.Config<bool>("LPC43_I2C0_SUPERFAST")
                .Prompt("I2C0 super fast mode")
                .Default(false);
        }
    }
}

internal sealed class Lpc43xxCanDriverOptionsMenu : Menu
{
    public Config<int> Lpc43Can0Baud { get; private set; } = null!;
    public Config<int> Lpc43Can1Baud { get; private set; } = null!;
    public Config<int> Lpc43CanTseg1 { get; private set; } = null!;
    public Config<int> Lpc43CanTseg2 { get; private set; } = null!;
    public Config<bool> Lpc43CanRegdebug { get; private set; } = null!;

    internal Lpc43xxCanDriverOptionsMenu() : base("CAN driver options")
    {
        if (Symbols.Lpc43Can0.Value)
        {
            Lpc43Can0Baud = this.Config<int>("LPC43_CAN0_BAUD")
                .Prompt("CAN0 BAUD")
                .Default(1000000)
                .Help("CAN0 BAUD rate.");
        }

        if (Symbols.Lpc43Can1.Value)
        {
            Lpc43Can1Baud = this.Config<int>("LPC43_CAN1_BAUD")
                .Prompt("CAN1 BAUD")
                .Default(1000000)
                .Help("CAN1 BAUD rate.");
        }

        Lpc43CanTseg1 = this.Config<int>("LPC43_CAN_TSEG1")
            .Prompt("TSEG1 quanta")
            .Default(12)
            .Help("The number of CAN time quanta in segment 1. Default: 6");

        Lpc43CanTseg2 = this.Config<int>("LPC43_CAN_TSEG2")
            .Prompt("TSEG2 quanta")
            .Default(4)
            .Help("The number of CAN time quanta in segment 2. Default: 7");

        if (Symbols.DebugCanInfo.Value)
        {
            Lpc43CanRegdebug = this.Config<bool>("LPC43_CAN_REGDEBUG")
                .Prompt("Register level debug")
                .Default(false)
                .Help("Output detailed register-level CAN debug information.  Requires also\nCONFIG_DEBUG_CAN_INFO.");
        }
    }
}

internal sealed class Lpc43xxUsbHostControllerDriverHcdOptionsMenu : Menu
{
    public Config<int> Lpc43EhciNqhs { get; private set; } = null!;
    public Config<int> Lpc43EhciNqtds { get; private set; } = null!;
    public Config<int> Lpc43EhciBufsize { get; private set; } = null!;
    public Config<bool> Lpc43EhciPreallocate { get; private set; } = null!;

    internal Lpc43xxUsbHostControllerDriverHcdOptionsMenu() : base("USB host controller driver (HCD) options")
    {
        Lpc43EhciNqhs = this.Config<int>("LPC43_EHCI_NQHS")
            .Prompt("Number of Queue Head (QH) structures")
            .Default(4)
            .Help("Configurable number of Queue Head (QH) structures.  The default is\none per Root hub port plus one for EP0 (4).");

        Lpc43EhciNqtds = this.Config<int>("LPC43_EHCI_NQTDS")
            .Prompt("Number of Queue Element Transfer Descriptor (qTDs)")
            .Default(6)
            .Help("Configurable number of Queue Element Transfer Descriptor (qTDs).\nThe default is one per root hub plus three from EP0 (6).");

        Lpc43EhciBufsize = this.Config<int>("LPC43_EHCI_BUFSIZE")
            .Prompt("Size of one request/descriptor buffer")
            .Default(128)
            .Help("The size of one request/descriptor buffer in bytes.  The TD buffe\nsize must be an even number of 32-bit words and must be large enough\nto hangle the largest transfer via a SETUP request.");

        Lpc43EhciPreallocate = this.Config<bool>("LPC43_EHCI_PREALLOCATE")
            .Prompt("Preallocate descriptor pool")
            .Default(true)
            .Help("Select this option to pre-allocate EHCI queue and descriptor\nstructure pools in .bss.  Otherwise, these pools will be\ndynamically allocated using kmm_memalign().");
    }
}

internal sealed class Lpc43xxUsbHostControllerDriverHcdOptionsMenu2 : Menu
{
    public Config<int> Lpc43EhciNqhs { get; private set; } = null!;
    public Config<int> Lpc43EhciNqtds { get; private set; } = null!;
    public Config<int> Lpc43EhciBufsize { get; private set; } = null!;
    public Config<bool> Lpc43EhciPreallocate { get; private set; } = null!;

    internal Lpc43xxUsbHostControllerDriverHcdOptionsMenu2() : base("USB host controller driver (HCD) options")
    {
        Lpc43EhciNqhs = this.Config<int>("LPC43_EHCI_NQHS")
            .Prompt("Number of Queue Head (QH) structures")
            .Default(4)
            .Help("Configurable number of Queue Head (QH) structures.  The default is\none per Root hub port plus one for EP0 (4).");

        Lpc43EhciNqtds = this.Config<int>("LPC43_EHCI_NQTDS")
            .Prompt("Number of Queue Element Transfer Descriptor (qTDs)")
            .Default(6)
            .Help("Configurable number of Queue Element Transfer Descriptor (qTDs).\nThe default is one per root hub plus three from EP0 (6).");

        Lpc43EhciBufsize = this.Config<int>("LPC43_EHCI_BUFSIZE")
            .Prompt("Size of one request/descriptor buffer")
            .Default(128)
            .Help("The size of one request/descriptor buffer in bytes.  The TD buffe\nsize must be an even number of 32-bit words and must be large enough\nto hangle the largest transfer via a SETUP request.");

        Lpc43EhciPreallocate = this.Config<bool>("LPC43_EHCI_PREALLOCATE")
            .Prompt("Preallocate descriptor pool")
            .Default(true)
            .Help("Select this option to pre-allocate EHCI queue and descriptor\nstructure pools in .bss.  Otherwise, these pools will be\ndynamically allocated using kmm_memalign().");
    }
}

internal sealed class Lpc43xxUsbDeviceControllerDriverDcdOptionsMenu : Menu
{
    public Config<bool> Lpc43Usb0devNovbus { get; private set; } = null!;
    public Config<bool> Lpc43Usb1Ulpi { get; private set; } = null!;
    public Config<bool> Lpc43Usb1devNovbus { get; private set; } = null!;

    internal Lpc43xxUsbDeviceControllerDriverDcdOptionsMenu() : base("USB device controller driver (DCD) options")
    {
        if (Symbols.Lpc43Usb0.Value && Symbols.Usbdev.Value)
        {
            Lpc43Usb0devNovbus = this.Config<bool>("LPC43_USB0DEV_NOVBUS")
                .Prompt("No USB0 VBUS sensing")
                .Default(false);
        }

        if (Symbols.Lpc43Usb1.Value)
        {
            Lpc43Usb1Ulpi = this.Config<bool>("LPC43_USB1_ULPI")
                .Prompt("USB1 with ULPI")
                .Default(false);
        }

        if (Symbols.Lpc43Usb1.Value && Symbols.Usbdev.Value)
        {
            Lpc43Usb1devNovbus = this.Config<bool>("LPC43_USB1DEV_NOVBUS")
                .Prompt("No USB1 VBUS sensing")
                .Default(false);
        }
    }
}
