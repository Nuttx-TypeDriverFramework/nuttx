using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Arch.Arm.Src.Lpc17xx40xx;

internal sealed class Lpc17xx40xxMenu : Menu
{
    public enum NxpLpc17xxLpc40xxChipSelection { Lpc1751, Lpc1752, Lpc1754, Lpc1756, Lpc1758, Lpc1759, Lpc1764, Lpc1765, Lpc1766, Lpc1767, Lpc1768, Lpc1769, Lpc1773, Lpc1774, Lpc1776, Lpc1777, Lpc1778, Lpc1785, Lpc1786, Lpc1787, Lpc1788, Lpc4072, Lpc4074, Lpc4076, Lpc4078, Lpc4088 }
    public Choice<NxpLpc17xxLpc40xxChipSelection> SelectedNxpLpc17xxLpc40xxChipSelection { get; private set; } = null!;
    public Config<bool> ArchFamilyLpc175x { get; private set; } = null!;
    public Config<bool> ArchFamilyLpc176x { get; private set; } = null!;
    public Config<bool> ArchFamilyLpc177x { get; private set; } = null!;
    public Config<bool> ArchFamilyLpc178x { get; private set; } = null!;
    public Config<bool> ArchFamilyLpc407x { get; private set; } = null!;
    public Config<bool> ArchFamilyLpc408x { get; private set; } = null!;
    public Config<bool> Lpc1740HaveSpifi { get; private set; } = null!;
    public Config<bool> Lpc1740Can { get; private set; } = null!;
    public Lpc17xx40xxLPC17xxLPC40xxPeripheralSupportMenu LPC17xxLPC40xxPeripheralSupport { get; private set; } = null!;
    public Lpc17xx40xxExternalMemoryConfigurationMenu ExternalMemoryConfiguration { get; private set; } = null!;
    public Lpc17xx40xxSerialDriverOptionsMenu SerialDriverOptions { get; private set; } = null!;
    public Lpc17xx40xxAdcDriverOptionsMenu AdcDriverOptions { get; private set; } = null!;
    public Lpc17xx40xxCanDriverOptionsMenu CanDriverOptions { get; private set; } = null!;
    public Config<bool> Lpc1740Gpioirq { get; private set; } = null!;
    public Lpc17xx40xxI2cDriverOptionsMenu I2cDriverOptions { get; private set; } = null!;
    public Lpc17xx40xxSdcardConfigurationMenu SdcardConfiguration { get; private set; } = null!;
    public Lpc17xx40xxEthernetDriverOptionsMenu EthernetDriverOptions { get; private set; } = null!;
    public Lpc17xx40xxLcdDeviceDriverOptionsMenu LcdDeviceDriverOptions { get; private set; } = null!;
    public Lpc17xx40xxUsbDeviceDriverOptionsMenu UsbDeviceDriverOptions { get; private set; } = null!;
    public Lpc17xx40xxUsbHostDriverOptionsMenu UsbHostDriverOptions { get; private set; } = null!;

    internal Lpc17xx40xxMenu()
    {
        this.Comment("LPC17xx/40xx Configuration Options");

        if (Symbols.ArchChipLpc17xx40Xx.Value)
        {
            SelectedNxpLpc17xxLpc40xxChipSelection = this.Choice<NxpLpc17xxLpc40xxChipSelection>(choice =>
            {
                choice.Prompt("NXP LPC17XX/LPC40XX Chip Selection");
                choice.Default(NxpLpc17xxLpc40xxChipSelection.Lpc1768);

                choice.Option(NxpLpc17xxLpc40xxChipSelection.Lpc1751, "ARCH_CHIP_LPC1751", "LPC1751");
                if (choice.Is(NxpLpc17xxLpc40xxChipSelection.Lpc1751))
                {
                    Symbols.ArchFamilyLpc175x.Value = true;
                    Symbols.ArchCortexm3.Value = true;
                }

                choice.Option(NxpLpc17xxLpc40xxChipSelection.Lpc1752, "ARCH_CHIP_LPC1752", "LPC1752");
                if (choice.Is(NxpLpc17xxLpc40xxChipSelection.Lpc1752))
                {
                    Symbols.ArchFamilyLpc175x.Value = true;
                    Symbols.ArchCortexm3.Value = true;
                }

                choice.Option(NxpLpc17xxLpc40xxChipSelection.Lpc1754, "ARCH_CHIP_LPC1754", "LPC1754");
                if (choice.Is(NxpLpc17xxLpc40xxChipSelection.Lpc1754))
                {
                    Symbols.ArchFamilyLpc175x.Value = true;
                    Symbols.ArchCortexm3.Value = true;
                }

                choice.Option(NxpLpc17xxLpc40xxChipSelection.Lpc1756, "ARCH_CHIP_LPC1756", "LPC1756");
                if (choice.Is(NxpLpc17xxLpc40xxChipSelection.Lpc1756))
                {
                    Symbols.ArchFamilyLpc175x.Value = true;
                    Symbols.ArchCortexm3.Value = true;
                }

                choice.Option(NxpLpc17xxLpc40xxChipSelection.Lpc1758, "ARCH_CHIP_LPC1758", "LPC1758");
                if (choice.Is(NxpLpc17xxLpc40xxChipSelection.Lpc1758))
                {
                    Symbols.ArchFamilyLpc175x.Value = true;
                    Symbols.ArchCortexm3.Value = true;
                }

                choice.Option(NxpLpc17xxLpc40xxChipSelection.Lpc1759, "ARCH_CHIP_LPC1759", "LPC1759");
                if (choice.Is(NxpLpc17xxLpc40xxChipSelection.Lpc1759))
                {
                    Symbols.ArchFamilyLpc175x.Value = true;
                    Symbols.ArchCortexm3.Value = true;
                }

                choice.Option(NxpLpc17xxLpc40xxChipSelection.Lpc1764, "ARCH_CHIP_LPC1764", "LPC1764");
                if (choice.Is(NxpLpc17xxLpc40xxChipSelection.Lpc1764))
                {
                    Symbols.ArchFamilyLpc176x.Value = true;
                    Symbols.ArchCortexm3.Value = true;
                }

                choice.Option(NxpLpc17xxLpc40xxChipSelection.Lpc1765, "ARCH_CHIP_LPC1765", "LPC1765");
                if (choice.Is(NxpLpc17xxLpc40xxChipSelection.Lpc1765))
                {
                    Symbols.ArchFamilyLpc176x.Value = true;
                    Symbols.ArchCortexm3.Value = true;
                }

                choice.Option(NxpLpc17xxLpc40xxChipSelection.Lpc1766, "ARCH_CHIP_LPC1766", "LPC1766");
                if (choice.Is(NxpLpc17xxLpc40xxChipSelection.Lpc1766))
                {
                    Symbols.ArchFamilyLpc176x.Value = true;
                    Symbols.ArchCortexm3.Value = true;
                }

                choice.Option(NxpLpc17xxLpc40xxChipSelection.Lpc1767, "ARCH_CHIP_LPC1767", "LPC1767");
                if (choice.Is(NxpLpc17xxLpc40xxChipSelection.Lpc1767))
                {
                    Symbols.ArchFamilyLpc176x.Value = true;
                    Symbols.ArchCortexm3.Value = true;
                }

                choice.Option(NxpLpc17xxLpc40xxChipSelection.Lpc1768, "ARCH_CHIP_LPC1768", "LPC1768");
                if (choice.Is(NxpLpc17xxLpc40xxChipSelection.Lpc1768))
                {
                    Symbols.ArchFamilyLpc176x.Value = true;
                    Symbols.ArchCortexm3.Value = true;
                }

                choice.Option(NxpLpc17xxLpc40xxChipSelection.Lpc1769, "ARCH_CHIP_LPC1769", "LPC1769");
                if (choice.Is(NxpLpc17xxLpc40xxChipSelection.Lpc1769))
                {
                    Symbols.ArchFamilyLpc176x.Value = true;
                    Symbols.ArchCortexm3.Value = true;
                }

                choice.Option(NxpLpc17xxLpc40xxChipSelection.Lpc1773, "ARCH_CHIP_LPC1773", "LPC1773");
                if (choice.Is(NxpLpc17xxLpc40xxChipSelection.Lpc1773))
                {
                    Symbols.ArchFamilyLpc177x.Value = true;
                    Symbols.Lpc1740HaveSpifi.Value = true;
                    Symbols.ArchCortexm3.Value = true;
                }

                choice.Option(NxpLpc17xxLpc40xxChipSelection.Lpc1774, "ARCH_CHIP_LPC1774", "LPC1774");
                if (choice.Is(NxpLpc17xxLpc40xxChipSelection.Lpc1774))
                {
                    Symbols.ArchFamilyLpc177x.Value = true;
                    Symbols.ArchCortexm3.Value = true;
                }

                choice.Option(NxpLpc17xxLpc40xxChipSelection.Lpc1776, "ARCH_CHIP_LPC1776", "LPC1776");
                if (choice.Is(NxpLpc17xxLpc40xxChipSelection.Lpc1776))
                {
                    Symbols.ArchFamilyLpc177x.Value = true;
                    Symbols.ArchCortexm3.Value = true;
                }

                choice.Option(NxpLpc17xxLpc40xxChipSelection.Lpc1777, "ARCH_CHIP_LPC1777", "LPC1777");
                if (choice.Is(NxpLpc17xxLpc40xxChipSelection.Lpc1777))
                {
                    Symbols.ArchFamilyLpc177x.Value = true;
                    Symbols.ArchCortexm3.Value = true;
                }

                choice.Option(NxpLpc17xxLpc40xxChipSelection.Lpc1778, "ARCH_CHIP_LPC1778", "LPC1778");
                if (choice.Is(NxpLpc17xxLpc40xxChipSelection.Lpc1778))
                {
                    Symbols.ArchFamilyLpc177x.Value = true;
                    Symbols.ArchCortexm3.Value = true;
                }

                choice.Option(NxpLpc17xxLpc40xxChipSelection.Lpc1785, "ARCH_CHIP_LPC1785", "LPC1785");
                if (choice.Is(NxpLpc17xxLpc40xxChipSelection.Lpc1785))
                {
                    Symbols.ArchFamilyLpc178x.Value = true;
                    Symbols.ArchCortexm3.Value = true;
                }

                choice.Option(NxpLpc17xxLpc40xxChipSelection.Lpc1786, "ARCH_CHIP_LPC1786", "LPC1786");
                if (choice.Is(NxpLpc17xxLpc40xxChipSelection.Lpc1786))
                {
                    Symbols.ArchFamilyLpc178x.Value = true;
                    Symbols.ArchCortexm3.Value = true;
                }

                choice.Option(NxpLpc17xxLpc40xxChipSelection.Lpc1787, "ARCH_CHIP_LPC1787", "LPC1787");
                if (choice.Is(NxpLpc17xxLpc40xxChipSelection.Lpc1787))
                {
                    Symbols.ArchFamilyLpc178x.Value = true;
                    Symbols.ArchCortexm3.Value = true;
                }

                choice.Option(NxpLpc17xxLpc40xxChipSelection.Lpc1788, "ARCH_CHIP_LPC1788", "LPC1788");
                if (choice.Is(NxpLpc17xxLpc40xxChipSelection.Lpc1788))
                {
                    Symbols.ArchFamilyLpc178x.Value = true;
                    Symbols.ArchCortexm3.Value = true;
                }

                choice.Option(NxpLpc17xxLpc40xxChipSelection.Lpc4072, "ARCH_CHIP_LPC4072", "LPC4072");
                if (choice.Is(NxpLpc17xxLpc40xxChipSelection.Lpc4072))
                {
                    Symbols.ArchFamilyLpc407x.Value = true;
                    Symbols.Lpc1740HaveSpifi.Value = true;
                    Symbols.ArchCortexm4.Value = true;
                }

                choice.Option(NxpLpc17xxLpc40xxChipSelection.Lpc4074, "ARCH_CHIP_LPC4074", "LPC4074");
                if (choice.Is(NxpLpc17xxLpc40xxChipSelection.Lpc4074))
                {
                    Symbols.ArchFamilyLpc407x.Value = true;
                    Symbols.Lpc1740HaveSpifi.Value = true;
                    Symbols.ArchCortexm4.Value = true;
                }

                choice.Option(NxpLpc17xxLpc40xxChipSelection.Lpc4076, "ARCH_CHIP_LPC4076", "LPC4076");
                if (choice.Is(NxpLpc17xxLpc40xxChipSelection.Lpc4076))
                {
                    Symbols.ArchFamilyLpc407x.Value = true;
                    Symbols.Lpc1740HaveSpifi.Value = true;
                    Symbols.ArchCortexm4.Value = true;
                    Symbols.ArchHaveFpu.Value = true;
                }

                choice.Option(NxpLpc17xxLpc40xxChipSelection.Lpc4078, "ARCH_CHIP_LPC4078", "LPC4078");
                if (choice.Is(NxpLpc17xxLpc40xxChipSelection.Lpc4078))
                {
                    Symbols.ArchFamilyLpc407x.Value = true;
                    Symbols.Lpc1740HaveSpifi.Value = true;
                    Symbols.ArchCortexm4.Value = true;
                    Symbols.ArchHaveFpu.Value = true;
                }

                choice.Option(NxpLpc17xxLpc40xxChipSelection.Lpc4088, "ARCH_CHIP_LPC4088", "LPC4088");
                if (choice.Is(NxpLpc17xxLpc40xxChipSelection.Lpc4088))
                {
                    Symbols.ArchFamilyLpc408x.Value = true;
                    Symbols.Lpc1740HaveSpifi.Value = true;
                    Symbols.ArchCortexm4.Value = true;
                    Symbols.ArchHaveFpu.Value = true;
                }
            });
        }

        ArchFamilyLpc175x = this.Config<bool>("ARCH_FAMILY_LPC175X");

        ArchFamilyLpc176x = this.Config<bool>("ARCH_FAMILY_LPC176X");

        ArchFamilyLpc177x = this.Config<bool>("ARCH_FAMILY_LPC177X");

        ArchFamilyLpc178x = this.Config<bool>("ARCH_FAMILY_LPC178X");

        ArchFamilyLpc407x = this.Config<bool>("ARCH_FAMILY_LPC407X");

        ArchFamilyLpc408x = this.Config<bool>("ARCH_FAMILY_LPC408X");

        Lpc1740HaveSpifi = this.Config<bool>("LPC17_40_HAVE_SPIFI");

        Lpc1740Can = this.Config<bool>("LPC17_40_CAN");

        LPC17xxLPC40xxPeripheralSupport = this.Add(new Lpc17xx40xxLPC17xxLPC40xxPeripheralSupportMenu());

        ExternalMemoryConfiguration = this.Add(new Lpc17xx40xxExternalMemoryConfigurationMenu());

        if (Symbols.Lpc1740Uart0.Value || Symbols.Lpc1740Uart1.Value || Symbols.Lpc1740Uart2.Value || Symbols.Lpc1740Uart3.Value || Symbols.Lpc1740Uart4.Value)
        {
            SerialDriverOptions = this.Add(new Lpc17xx40xxSerialDriverOptionsMenu());
        }

        if (Symbols.Lpc1740Adc.Value)
        {
            AdcDriverOptions = this.Add(new Lpc17xx40xxAdcDriverOptionsMenu());
        }

        if (Lpc1740Can.Value)
        {
            CanDriverOptions = this.Add(new Lpc17xx40xxCanDriverOptionsMenu());
        }

        Lpc1740Gpioirq = this.Config<bool>("LPC17_40_GPIOIRQ")
            .Prompt("GPIO interrupt support")
            .Default(false)
            .Help("Enable support for GPIO interrupts");

        if (Symbols.Lpc1740I2c0.Value || Symbols.Lpc1740I2c1.Value || Symbols.Lpc1740I2c2.Value)
        {
            I2cDriverOptions = this.Add(new Lpc17xx40xxI2cDriverOptionsMenu());
        }

        if (Symbols.Lpc1740Sdcard.Value)
        {
            SdcardConfiguration = this.Add(new Lpc17xx40xxSdcardConfigurationMenu());
        }

        if (Symbols.Lpc1740Ethernet.Value)
        {
            EthernetDriverOptions = this.Add(new Lpc17xx40xxEthernetDriverOptionsMenu());
        }

        if (Symbols.Lpc1740Lcd.Value)
        {
            LcdDeviceDriverOptions = this.Add(new Lpc17xx40xxLcdDeviceDriverOptionsMenu());
        }

        if (Symbols.Lpc1740Usbdev.Value)
        {
            UsbDeviceDriverOptions = this.Add(new Lpc17xx40xxUsbDeviceDriverOptionsMenu());
        }

        if (Symbols.Lpc1740Usbhost.Value)
        {
            UsbHostDriverOptions = this.Add(new Lpc17xx40xxUsbHostDriverOptionsMenu());
        }
    }
}

internal sealed class Lpc17xx40xxLPC17xxLPC40xxPeripheralSupportMenu : Menu
{
    public Config<bool> Lpc1740Mainosc { get; private set; } = null!;
    public Config<bool> Lpc1740Pll0 { get; private set; } = null!;
    public Config<bool> Lpc1740Pll1 { get; private set; } = null!;
    public Config<bool> Lpc1740Emc { get; private set; } = null!;
    public Config<bool> Lpc1740Ethernet { get; private set; } = null!;
    public Config<bool> Lpc1740Lcd { get; private set; } = null!;
    public Config<bool> Lpc1740Usbhost { get; private set; } = null!;
    public Config<bool> Lpc1740Usbdev { get; private set; } = null!;
    public Config<bool> Lpc1740Usbotg { get; private set; } = null!;
    public Config<bool> Lpc1740Sdcard { get; private set; } = null!;
    public Config<bool> Lpc1740Uart0 { get; private set; } = null!;
    public Config<bool> Lpc1740Uart1 { get; private set; } = null!;
    public Config<bool> Lpc1740Uart2 { get; private set; } = null!;
    public Config<bool> Lpc1740Uart3 { get; private set; } = null!;
    public Config<bool> Lpc1740Uart4 { get; private set; } = null!;
    public Config<bool> Lpc1740Can1 { get; private set; } = null!;
    public Config<bool> Lpc1740Can2 { get; private set; } = null!;
    public Config<bool> Lpc1740Spi { get; private set; } = null!;
    public Config<bool> Lpc1740Ssp0 { get; private set; } = null!;
    public Config<bool> Lpc1740Ssp1 { get; private set; } = null!;
    public Config<bool> Lpc1740Ssp2 { get; private set; } = null!;
    public Config<bool> Lpc1740Spifi { get; private set; } = null!;
    public Config<bool> Lpc1740I2c0 { get; private set; } = null!;
    public Config<bool> Lpc1740I2c1 { get; private set; } = null!;
    public Config<bool> Lpc1740I2c2 { get; private set; } = null!;
    public Config<bool> Lpc1740I2s { get; private set; } = null!;
    public Config<bool> Lpc1740Tmr0 { get; private set; } = null!;
    public Config<int> Lpc1740Mat0Pin { get; private set; } = null!;
    public Config<bool> Lpc1740Tmr1 { get; private set; } = null!;
    public Config<bool> Lpc1740Tmr2 { get; private set; } = null!;
    public Config<bool> Lpc1740Tmr3 { get; private set; } = null!;
    public Config<bool> Lpc1740Rit { get; private set; } = null!;
    public Config<bool> Lpc1740Pwm0 { get; private set; } = null!;
    public Config<bool> Lpc1740Pwm1 { get; private set; } = null!;
    public Config<int> Lpc1740Pwm1Pin { get; private set; } = null!;
    public Config<bool> Lpc1740Pwm1Channel1 { get; private set; } = null!;
    public Config<bool> Lpc1740Pwm1Channel2 { get; private set; } = null!;
    public Config<bool> Lpc1740Pwm1Channel3 { get; private set; } = null!;
    public Config<bool> Lpc1740Pwm1Channel4 { get; private set; } = null!;
    public Config<bool> Lpc1740Pwm1Channel5 { get; private set; } = null!;
    public Config<bool> Lpc1740Pwm1Channel6 { get; private set; } = null!;
    public Config<bool> Lpc1740Mcpwm { get; private set; } = null!;
    public Config<int> Lpc1740Mcpwm1Pin { get; private set; } = null!;
    public Config<bool> Lpc1740Qei { get; private set; } = null!;
    public Config<bool> Lpc1740Rtc { get; private set; } = null!;
    public Config<bool> Lpc1740Rtcev { get; private set; } = null!;
    public Config<bool> Lpc1740Wdt { get; private set; } = null!;
    public Config<bool> Lpc1740Adc { get; private set; } = null!;
    public Config<bool> Lpc1740Dac { get; private set; } = null!;
    public Config<bool> Lpc1740Gpdma { get; private set; } = null!;
    public Config<bool> Lpc1740Crc { get; private set; } = null!;
    public Config<bool> Lpc1740Flash { get; private set; } = null!;
    public Config<bool> Lpc1740Eeprom { get; private set; } = null!;
    public Config<bool> Lpc1740Progmem { get; private set; } = null!;

    internal Lpc17xx40xxLPC17xxLPC40xxPeripheralSupportMenu() : base("LPC17xx/LPC40xx Peripheral Support")
    {
        Lpc1740Mainosc = this.Config<bool>("LPC17_40_MAINOSC")
            .Prompt("Main oscillator")
            .Default(true);

        Lpc1740Pll0 = this.Config<bool>("LPC17_40_PLL0")
            .Prompt("PLL0")
            .Default(true);

        Lpc1740Pll1 = this.Config<bool>("LPC17_40_PLL1")
            .Prompt("PLL1")
            .Default(true);

        if (Symbols.ArchFamilyLpc177x.Value || Symbols.ArchFamilyLpc178x.Value || Symbols.ArchFamilyLpc407x.Value || Symbols.ArchFamilyLpc408x.Value)
        {
            Lpc1740Emc = this.Config<bool>("LPC17_40_EMC")
                .Prompt("EMC")
                .Default(true);
            if (Symbols.Lpc1740Emc.Value)
            {
                Symbols.Lpc1740HaveExtnand.Value = true;
                Symbols.Lpc1740HaveExtsram0.Value = true;
                Symbols.Lpc1740HaveExtdram.Value = true;
                Symbols.Lpc1740HaveExtnor.Value = true;
            }
        }

        Lpc1740Ethernet = this.Config<bool>("LPC17_40_ETHERNET")
            .Prompt("Ethernet")
            .Default(false);
        if (Symbols.Lpc1740Ethernet.Value)
        {
            Symbols.Netdevices.Value = true;
            Symbols.ArchHavePhy.Value = true;
            Symbols.ArchHaveNetdevStatistics.Value = true;
        }

        if (Symbols.ArchFamilyLpc178x.Value || Symbols.ArchFamilyLpc408x.Value)
        {
            Lpc1740Lcd = this.Config<bool>("LPC17_40_LCD")
                .Prompt("LCD controller")
                .Default(false);
        }

        Lpc1740Usbhost = this.Config<bool>("LPC17_40_USBHOST")
            .Prompt("USB host")
            .Default(false);
        if (Symbols.Lpc1740Usbhost.Value)
        {
            Symbols.Usbhost.Value = true;
            Symbols.UsbhostHaveAsynch.Value = true;
        }

        Lpc1740Usbdev = this.Config<bool>("LPC17_40_USBDEV")
            .Prompt("USB Device")
            .Default(false);
        if (Symbols.Lpc1740Usbdev.Value)
        {
            Symbols.Usbdev.Value = true;
        }

        if (Lpc1740Usbhost.Value && Lpc1740Usbdev.Value)
        {
            Lpc1740Usbotg = this.Config<bool>("LPC17_40_USBOTG")
                .Prompt("USB OTG")
                .Default(false);
        }

        if (Symbols.ArchFamilyLpc177x.Value || Symbols.ArchFamilyLpc178x.Value || Symbols.ArchFamilyLpc407x.Value || Symbols.ArchFamilyLpc408x.Value)
        {
            Lpc1740Sdcard = this.Config<bool>("LPC17_40_SDCARD")
                .Prompt("SD Card Interface")
                .Default(false);
            if (Symbols.Lpc1740Sdcard.Value)
            {
                Symbols.ArchHaveSdio.Value = true;
            }
        }

        Lpc1740Uart0 = this.Config<bool>("LPC17_40_UART0")
            .Prompt("UART0")
            .Default(false);
        if (Symbols.Lpc1740Uart0.Value)
        {
            Symbols.Uart0Serialdriver.Value = true;
            Symbols.ArchHaveSerialTermios.Value = true;
        }

        Lpc1740Uart1 = this.Config<bool>("LPC17_40_UART1")
            .Prompt("UART1")
            .Default(false);
        if (Symbols.Lpc1740Uart1.Value)
        {
            Symbols.Uart1Serialdriver.Value = true;
            Symbols.ArchHaveSerialTermios.Value = true;
        }

        Lpc1740Uart2 = this.Config<bool>("LPC17_40_UART2")
            .Prompt("UART2")
            .Default(false);
        if (Symbols.Lpc1740Uart2.Value)
        {
            Symbols.Uart2Serialdriver.Value = true;
            Symbols.ArchHaveSerialTermios.Value = true;
        }

        Lpc1740Uart3 = this.Config<bool>("LPC17_40_UART3")
            .Prompt("UART3")
            .Default(false);
        if (Symbols.Lpc1740Uart3.Value)
        {
            Symbols.Uart3Serialdriver.Value = true;
            Symbols.ArchHaveSerialTermios.Value = true;
        }

        if (Symbols.ArchFamilyLpc177x.Value || Symbols.ArchFamilyLpc178x.Value || Symbols.ArchFamilyLpc407x.Value || Symbols.ArchFamilyLpc408x.Value)
        {
            Lpc1740Uart4 = this.Config<bool>("LPC17_40_UART4")
                .Prompt("UART4")
                .Default(false);
            if (Symbols.Lpc1740Uart4.Value)
            {
                Symbols.Uart4Serialdriver.Value = true;
                Symbols.ArchHaveSerialTermios.Value = true;
            }
        }

        Lpc1740Can1 = this.Config<bool>("LPC17_40_CAN1")
            .Prompt("CAN1")
            .Default(false);
        if (Symbols.Lpc1740Can1.Value)
        {
            Symbols.Lpc1740Can.Value = true;
        }

        Lpc1740Can2 = this.Config<bool>("LPC17_40_CAN2")
            .Prompt("CAN2")
            .Default(false);
        if (Symbols.Lpc1740Can2.Value)
        {
            Symbols.Lpc1740Can.Value = true;
        }

        if (Symbols.ArchFamilyLpc175x.Value || Symbols.ArchFamilyLpc176x.Value)
        {
            Lpc1740Spi = this.Config<bool>("LPC17_40_SPI")
                .Prompt("SPI")
                .Default(false);
        }

        Lpc1740Ssp0 = this.Config<bool>("LPC17_40_SSP0")
            .Prompt("SSP0")
            .Default(false);

        Lpc1740Ssp1 = this.Config<bool>("LPC17_40_SSP1")
            .Prompt("SSP1")
            .Default(false);

        if (Symbols.ArchFamilyLpc177x.Value || Symbols.ArchFamilyLpc178x.Value || Symbols.ArchFamilyLpc407x.Value || Symbols.ArchFamilyLpc408x.Value)
        {
            Lpc1740Ssp2 = this.Config<bool>("LPC17_40_SSP2")
                .Prompt("SSP2")
                .Default(false);
        }

        if (Symbols.Lpc1740HaveSpifi.Value)
        {
            Lpc1740Spifi = this.Config<bool>("LPC17_40_SPIFI")
                .Prompt("SPIFI Interface")
                .Default(false);
        }

        Lpc1740I2c0 = this.Config<bool>("LPC17_40_I2C0")
            .Prompt("I2C0")
            .Default(false);

        Lpc1740I2c1 = this.Config<bool>("LPC17_40_I2C1")
            .Prompt("I2C1")
            .Default(false);

        Lpc1740I2c2 = this.Config<bool>("LPC17_40_I2C2")
            .Prompt("I2C2")
            .Default(false);

        Lpc1740I2s = this.Config<bool>("LPC17_40_I2S")
            .Prompt("I2S")
            .Default(false);

        Lpc1740Tmr0 = this.Config<bool>("LPC17_40_TMR0")
            .Prompt("Timer 0")
            .Default(false);

        if (Lpc1740Tmr0.Value)
        {
            Lpc1740Mat0Pin = this.Config<int>("LPC17_40_MAT0_PIN")
                .Prompt("TIM1 MAT0 Output Pin")
                .Default(1)
                .Range(static () => RuleValue.From("1"), static () => RuleValue.From("4"))
                .Help("If TIM1 is enabled for PWM usage, you also need specifies the timer output\nchannel {1,..,4}");
        }

        Lpc1740Tmr1 = this.Config<bool>("LPC17_40_TMR1")
            .Prompt("Timer 1")
            .Default(false);

        Lpc1740Tmr2 = this.Config<bool>("LPC17_40_TMR2")
            .Prompt("Timer 2")
            .Default(false);

        Lpc1740Tmr3 = this.Config<bool>("LPC17_40_TMR3")
            .Prompt("Timer 3")
            .Default(false);

        Lpc1740Rit = this.Config<bool>("LPC17_40_RIT")
            .Prompt("RIT")
            .Default(false);

        if (Symbols.ArchFamilyLpc177x.Value || Symbols.ArchFamilyLpc178x.Value || Symbols.ArchFamilyLpc407x.Value || Symbols.ArchFamilyLpc408x.Value)
        {
            Lpc1740Pwm0 = this.Config<bool>("LPC17_40_PWM0")
                .Prompt("PWM0")
                .Default(false);
        }

        Lpc1740Pwm1 = this.Config<bool>("LPC17_40_PWM1")
            .Prompt("PWM1")
            .Default(false);

        if (Lpc1740Pwm1.Value)
        {
            Lpc1740Pwm1Pin = this.Config<int>("LPC17_40_PWM1_PIN")
                .Prompt("TIM1 PWM Output Pin")
                .Default(1)
                .Range(static () => RuleValue.From("1"), static () => RuleValue.From("4"))
                .Help("If TIM1 is enabled for PWM usage, you also need specifies the timer output\nchannel {1,..,4}");
        }

        if (Lpc1740Pwm1.Value)
        {
            Lpc1740Pwm1Channel1 = this.Config<bool>("LPC17_40_PWM1_CHANNEL1")
                .Prompt("PWM1 Channel 1")
                .Default(true)
                .Help("Enable PWM1 channel 1, board has to define pin GPIO_PWM1p1");
        }

        if (Lpc1740Pwm1.Value)
        {
            Lpc1740Pwm1Channel2 = this.Config<bool>("LPC17_40_PWM1_CHANNEL2")
                .Prompt("PWM1 Channel 2")
                .Default(false)
                .Help("Enable PWM1 channel 2, board has to define pin GPIO_PWM1p2");
        }

        if (Lpc1740Pwm1.Value)
        {
            Lpc1740Pwm1Channel3 = this.Config<bool>("LPC17_40_PWM1_CHANNEL3")
                .Prompt("PWM1 Channel 3")
                .Default(false)
                .Help("Enable PWM1 channel 3, board has to define pin GPIO_PWM1p3");
        }

        if (Lpc1740Pwm1.Value)
        {
            Lpc1740Pwm1Channel4 = this.Config<bool>("LPC17_40_PWM1_CHANNEL4")
                .Prompt("PWM1 Channel 4")
                .Default(false)
                .Help("Enable PWM1 channel 4, board has to define pin GPIO_PWM1p4");
        }

        if (Lpc1740Pwm1.Value)
        {
            Lpc1740Pwm1Channel5 = this.Config<bool>("LPC17_40_PWM1_CHANNEL5")
                .Prompt("PWM1 Channel 5")
                .Default(false)
                .Help("Enable PWM1 channel 5, board has to define pin GPIO_PWM1p5");
        }

        if (Lpc1740Pwm1.Value)
        {
            Lpc1740Pwm1Channel6 = this.Config<bool>("LPC17_40_PWM1_CHANNEL6")
                .Prompt("PWM1 Channel 6")
                .Default(false)
                .Help("Enable PWM1 channel 6, board has to define pin GPIO_PWM1p6");
        }

        if (Symbols.ArchFamilyLpc175x.Value || Symbols.ArchFamilyLpc176x.Value)
        {
            Lpc1740Mcpwm = this.Config<bool>("LPC17_40_MCPWM")
                .Prompt("MCPWM")
                .Default(false);
        }

        if (Lpc1740Mcpwm.Value)
        {
            Lpc1740Mcpwm1Pin = this.Config<int>("LPC17_40_MCPWM1_PIN")
                .Prompt("TIM1 MCPWM Output Pin")
                .Default(1)
                .Range(static () => RuleValue.From("1"), static () => RuleValue.From("4"))
                .Help("If TIM1 is enabled for PWM usage, you also need specifies the timer output\nchannel {1,..,4}");
        }

        Lpc1740Qei = this.Config<bool>("LPC17_40_QEI")
            .Prompt("QEI")
            .Default(false);

        Lpc1740Rtc = this.Config<bool>("LPC17_40_RTC")
            .Prompt("RTC")
            .Default(false);

        if (Lpc1740Rtc.Value)
        {
            Lpc1740Rtcev = this.Config<bool>("LPC17_40_RTCEV")
                .Prompt("RTC event monitor")
                .Default(false);
        }

        Lpc1740Wdt = this.Config<bool>("LPC17_40_WDT")
            .Prompt("WDT")
            .Default(false);
        if (Symbols.Lpc1740Wdt.Value)
        {
            Symbols.Watchdog.Value = true;
        }

        Lpc1740Adc = this.Config<bool>("LPC17_40_ADC")
            .Prompt("ADC")
            .Default(false);

        Lpc1740Dac = this.Config<bool>("LPC17_40_DAC")
            .Prompt("DAC")
            .Default(false);

        Lpc1740Gpdma = this.Config<bool>("LPC17_40_GPDMA")
            .Prompt("GPDMA")
            .Default(false);
        if (Symbols.Lpc1740Gpdma.Value)
        {
            Symbols.ArchDma.Value = true;
        }

        if (Symbols.ArchFamilyLpc177x.Value || Symbols.ArchFamilyLpc178x.Value || Symbols.ArchFamilyLpc407x.Value || Symbols.ArchFamilyLpc408x.Value)
        {
            Lpc1740Crc = this.Config<bool>("LPC17_40_CRC")
                .Prompt("CRC engine")
                .Default(false);
        }

        Lpc1740Flash = this.Config<bool>("LPC17_40_FLASH")
            .Prompt("FLASH")
            .Default(false);

        if (Symbols.ArchFamilyLpc177x.Value || Symbols.ArchFamilyLpc178x.Value || Symbols.ArchFamilyLpc407x.Value || Symbols.ArchFamilyLpc408x.Value)
        {
            Lpc1740Eeprom = this.Config<bool>("LPC17_40_EEPROM")
                .Prompt("EEPROM")
                .Default(false);
        }

        Lpc1740Progmem = this.Config<bool>("LPC17_40_PROGMEM")
            .Prompt("PROGMEM")
            .Default(false)
            .Help("Use a part of LPC17xx/LPC40xx's internal flash memory as a\nMemory-Technology-Device (MTD).");
        if (Symbols.Lpc1740Progmem.Value)
        {
            Symbols.ArchHaveProgmem.Value = true;
        }
    }
}

internal sealed class Lpc17xx40xxExternalMemoryConfigurationMenu : Menu
{
    public enum SdramWidthSelection { Value8bit, Value16bit, Value32bit }
    public Config<bool> Lpc1740HaveExtnand { get; private set; } = null!;
    public Config<bool> Lpc1740HaveExtnor { get; private set; } = null!;
    public Config<bool> Lpc1740HaveExtdram { get; private set; } = null!;
    public Config<bool> Lpc1740HaveExtsram0 { get; private set; } = null!;
    public Config<bool> Lpc1740Extnand { get; private set; } = null!;
    public Config<int> Lpc1740Extnandsize { get; private set; } = null!;
    public Config<bool> Lpc1740Extnor { get; private set; } = null!;
    public Config<int> Lpc1740Extnorsize { get; private set; } = null!;
    public Config<bool> Lpc1740Extdram { get; private set; } = null!;
    public Config<int> Lpc1740Extdramsize { get; private set; } = null!;
    public Choice<SdramWidthSelection> SelectedSdramWidthSelection { get; private set; } = null!;
    public Config<bool> Lpc1740Extdramheap { get; private set; } = null!;
    public Config<int> Lpc1740ExtdramheapOffset { get; private set; } = null!;
    public Config<bool> Lpc1740Extsram0 { get; private set; } = null!;
    public Config<int> Lpc1740Extsram0size { get; private set; } = null!;
    public Config<bool> Lpc1740Extsram0heap { get; private set; } = null!;

    internal Lpc17xx40xxExternalMemoryConfigurationMenu() : base("External Memory Configuration")
    {
        Lpc1740HaveExtnand = this.Config<bool>("LPC17_40_HAVE_EXTNAND");

        Lpc1740HaveExtnor = this.Config<bool>("LPC17_40_HAVE_EXTNOR");

        Lpc1740HaveExtdram = this.Config<bool>("LPC17_40_HAVE_EXTDRAM");

        Lpc1740HaveExtsram0 = this.Config<bool>("LPC17_40_HAVE_EXTSRAM0");

        if (Lpc1740HaveExtnand.Value)
        {
            Lpc1740Extnand = this.Config<bool>("LPC17_40_EXTNAND")
                .Prompt("Configure external NAND")
                .Default(false)
                .Help("Configure external NAND memory and, if applicable, map then external\nNAND into the memory map.");
        }

        if (Lpc1740Extnand.Value)
        {
            Lpc1740Extnandsize = this.Config<int>("LPC17_40_EXTNANDSIZE")
                .Prompt("External NAND size")
                .Default(0)
                .Help("Size of the external NAND in bytes.");
        }

        if (Lpc1740HaveExtnor.Value)
        {
            Lpc1740Extnor = this.Config<bool>("LPC17_40_EXTNOR")
                .Prompt("Configure external NOR memory")
                .Default(false)
                .Help("Configure external NOR memory and, if applicable, map then external\nNOR into the memory map.");
        }

        if (Lpc1740Extnor.Value)
        {
            Lpc1740Extnorsize = this.Config<int>("LPC17_40_EXTNORSIZE")
                .Prompt("External NOR size")
                .Default(0)
                .Help("Size of the external NOR in bytes.");
        }

        if (Lpc1740HaveExtdram.Value)
        {
            Lpc1740Extdram = this.Config<bool>("LPC17_40_EXTDRAM")
                .Prompt("Configure external DRAM")
                .Default(false)
                .Help("Configure external DRAM memory and, if applicable, map then external\nDRAM into the memory map.");
            if (Symbols.Lpc1740Extdram.Value)
            {
                Symbols.ArchHaveSdram.Value = true;
            }
        }

        if (Lpc1740Extdram.Value)
        {
            Lpc1740Extdramsize = this.Config<int>("LPC17_40_EXTDRAMSIZE")
                .Prompt("External SDRAM size")
                .Default(0)
                .Help("Size of the external SDRAM in bytes.");

            SelectedSdramWidthSelection = this.Choice<SdramWidthSelection>(choice =>
            {
                choice.Prompt("SDRAM Width Selection");
                choice.Default(SdramWidthSelection.Value16bit);

                choice.Option(SdramWidthSelection.Value8bit, "LPC17_40_SDRAM_8BIT", "8-bit");

                choice.Option(SdramWidthSelection.Value16bit, "LPC17_40_SDRAM_16BIT", "16-bit");

                choice.Option(SdramWidthSelection.Value32bit, "LPC17_40_SDRAM_32BIT", "32-bit");
            });

            Lpc1740Extdramheap = this.Config<bool>("LPC17_40_EXTDRAMHEAP")
                .Prompt("Add external SDRAM to the heap")
                .Default(true)
                .Help("Add the external SDRAM into the heap.");

            if (Lpc1740Extdramheap.Value)
            {
                Lpc1740ExtdramheapOffset = this.Config<int>("LPC17_40_EXTDRAMHEAP_OFFSET")
                    .Prompt("DRAM heap offset")
                    .Default(0)
                    .Help("Memory may be reserved at the beginning of DRAM for other purposes\n(for example for video framebuffers).  Memory can similar be\nreserved at the end of DRAM using LPC17_40_EXTDRAMSIZE.  The amount to\nbe added to the heap will be from DRAM_BASE + LPC17_40_EXTDRAMHEAP_OFFSET\nthrough DRAM_BASE + LPC17_40_EXTDRAMSIZE where (DRAM_BASE is the base\naddress of CS0).");
            }
        }

        if (Lpc1740HaveExtsram0.Value)
        {
            Lpc1740Extsram0 = this.Config<bool>("LPC17_40_EXTSRAM0")
                .Prompt("Configure external SRAM (Bank 0)")
                .Default(false)
                .Help("Configure external SRAM Bank 0 memory and, if applicable, map then\nexternal SRAM Bank 0 into the memory map.");
        }

        if (Lpc1740Extsram0.Value)
        {
            Lpc1740Extsram0size = this.Config<int>("LPC17_40_EXTSRAM0SIZE")
                .Prompt("External SRAM size")
                .Default(0)
                .Help("Size of the external SRAM Bank 0 in bytes.");

            Lpc1740Extsram0heap = this.Config<bool>("LPC17_40_EXTSRAM0HEAP")
                .Prompt("Add external SRAM (Bank 0) to the heap")
                .Default(true)
                .Help("Add external SRAM Bank 0 into the heap.");
        }
    }
}

internal sealed class Lpc17xx40xxSerialDriverOptionsMenu : Menu
{
    public Config<bool> Lpc1740Uart1Ringindicator { get; private set; } = null!;
    public Config<bool> Lpc1740Uart1Rs485 { get; private set; } = null!;
    public Config<int> Lpc1740Rs485DirPolarity { get; private set; } = null!;
    public Config<bool> Lpc1740Uart1Rs485DirDtr { get; private set; } = null!;
    public Config<bool> Lpc1740UartUseFractionalDivider { get; private set; } = null!;

    internal Lpc17xx40xxSerialDriverOptionsMenu() : base("Serial driver options")
    {
        if (Symbols.Lpc1740Uart1.Value)
        {
            Lpc1740Uart1Ringindicator = this.Config<bool>("LPC17_40_UART1_RINGINDICATOR")
                .Prompt("UART1 ring indicator")
                .Default(false)
                .Help("Enable UART1 ring indicator");
        }

        if (Symbols.Lpc1740Uart1.Value)
        {
            Lpc1740Uart1Rs485 = this.Config<bool>("LPC17_40_UART1_RS485")
                .Prompt("RS-485 on UART1")
                .Default(false)
                .Help("Enable RS-485 interface on UART1. Your board config will have to\nprovide GPIO_UART1_RS485_DIR pin definition.");
        }

        if (Lpc1740Uart1Rs485.Value)
        {
            Lpc1740Rs485DirPolarity = this.Config<int>("LPC17_40_RS485_DIR_POLARITY")
                .Prompt("UART1 RS-485 DIR pin polarity")
                .Default(1)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("Polarity of DIR pin for RS-485 on UART1. Set to state on DIR pin which\nenables TX (0 - low / nTXEN, 1 - high / TXEN).");
        }

        if (Lpc1740Uart1Rs485.Value)
        {
            Lpc1740Uart1Rs485DirDtr = this.Config<bool>("LPC17_40_UART1_RS485_DIR_DTR")
                .Prompt("UART1 RS-485 DIR pin use DTR")
                .Default(false)
                .Help("Selects between RTS and DTR pins for RS485 DIR. This must correspond to\nthe GPIO_USART1_RS485_DIR pin specified in your board config. The DTR pin\nwill be used if selected, the RTS pin will be used otherwise.");
        }

        Lpc1740UartUseFractionalDivider = this.Config<bool>("LPC17_40_UART_USE_FRACTIONAL_DIVIDER")
            .Prompt("Use fractional divider for UART baud rate")
            .Default(false);
    }
}

internal sealed class Lpc17xx40xxAdcDriverOptionsMenu : Menu
{
    public Config<int> Lpc1740Adc0Average { get; private set; } = null!;
    public Config<Hex> Lpc1740Adc0Mask { get; private set; } = null!;
    public Config<int> Lpc1740Adc0Sps { get; private set; } = null!;
    public Config<bool> Lpc1740AdcChanlist { get; private set; } = null!;
    public Config<bool> Lpc1740AdcBurstmode { get; private set; } = null!;
    public Config<int> Lpc1740AdcNchannels { get; private set; } = null!;

    internal Lpc17xx40xxAdcDriverOptionsMenu() : base("ADC driver options")
    {
        Lpc1740Adc0Average = this.Config<int>("LPC17_40_ADC0_AVERAGE")
            .Prompt("ADC0 average")
            .Default(200);

        Lpc1740Adc0Mask = this.Config<Hex>("LPC17_40_ADC0_MASK")
            .Prompt("ADC0 mask")
            .Default(static () => RuleValue.From("0x01"));

        Lpc1740Adc0Sps = this.Config<int>("LPC17_40_ADC0_SPS")
            .Prompt("ADC0 SPS")
            .Default(1000);

        Lpc1740AdcChanlist = this.Config<bool>("LPC17_40_ADC_CHANLIST")
            .Prompt("Use ADC channel list")
            .Default(false)
            .Help("The errata that states: \"A/D Global Data register should not be used\nwith burst mode or hardware triggering\".  If this option is selected,\nthen the ADC driver will grab from the individual channel registers\nrather than from the global data register as this is the stated\nworkaround in the errata.\n\nThe ADC interrupt will trigger on conversion complete on the last\nchannel listed in the array g_adc_chanlist[] (as opposed to\ntriggering interrupt from the global DONE flag).\n\nIf this option is enabled, then the platform specific code must do\ntwo things:  (1) define LPC17_40_ADC_NCHANNELS in the configuration file\nand (2) provide an array g_adc_chanlist[] with the channel numbers\nmatching the LPC17_40_ADC0_MASK within the board-specific library.");

        Lpc1740AdcBurstmode = this.Config<bool>("LPC17_40_ADC_BURSTMODE")
            .Prompt("One interrupt at the end of all ADC conversions")
            .Default(false)
            .Help("Select this if you want to generate only one interrupt once all selected\nchannels has been converted by the ADC");

        if (Lpc1740AdcChanlist.Value)
        {
            Lpc1740AdcNchannels = this.Config<int>("LPC17_40_ADC_NCHANNELS")
                .Prompt("ADC0 number of channels")
                .Default(0)
                .Help("If LPC17_40_ADC_CHANLIST is enabled, then the platform specific code\nmust do two things:  (1) define LPC17_40_ADC_NCHANNELS in the configuration\nfile and (2) provide an array g_adc_chanlist[] with the channel\nnumbers matching the LPC17_40_ADC0_MASK within the board-specific\nlibrary.");
        }
    }
}

internal sealed class Lpc17xx40xxCanDriverOptionsMenu : Menu
{
    public Config<int> Lpc1740Can1Baud { get; private set; } = null!;
    public Config<int> Lpc1740Can2Baud { get; private set; } = null!;
    public Config<int> Lpc1740Can1Divisor { get; private set; } = null!;
    public Config<int> Lpc1740Can2Divisor { get; private set; } = null!;
    public Config<int> Lpc1740CanTseg1 { get; private set; } = null!;
    public Config<int> Lpc1740CanTseg2 { get; private set; } = null!;
    public Config<bool> Lpc1740CanSam { get; private set; } = null!;
    public Config<bool> Lpc1740CanRegdebug { get; private set; } = null!;

    internal Lpc17xx40xxCanDriverOptionsMenu() : base("CAN driver options")
    {
        if (Symbols.Lpc1740Can1.Value)
        {
            Lpc1740Can1Baud = this.Config<int>("LPC17_40_CAN1_BAUD")
                .Prompt("CAN1 BAUD")
                .Help("CAN1 BAUD rate.  Required if LPC17_40_CAN1 is defined.");
        }

        if (Symbols.Lpc1740Can2.Value)
        {
            Lpc1740Can2Baud = this.Config<int>("LPC17_40_CAN2_BAUD")
                .Prompt("CAN2 BAUD")
                .Help("CAN2 BAUD rate.  Required if LPC17_40_CAN2 is defined.");
        }

        if (Symbols.Lpc1740Can1.Value)
        {
            Lpc1740Can1Divisor = this.Config<int>("LPC17_40_CAN1_DIVISOR")
                .Prompt("CAN1 CCLK divisor")
                .Default(4)
                .Help("CAN1 is clocked at CCLK divided by this number. (the CCLK frequency is divided\nby this number to get the CAN clock). Options = {1,2,4,6}. Default: 4.");
        }

        if (Symbols.Lpc1740Can2.Value)
        {
            Lpc1740Can2Divisor = this.Config<int>("LPC17_40_CAN2_DIVISOR")
                .Prompt("CAN2 CCLK divisor")
                .Default(4)
                .Help("CAN2 is clocked at CCLK divided by this number. (the CCLK frequency is divided\nby this number to get the CAN clock). Options = {1,2,4,6}. Default: 4.");
        }

        Lpc1740CanTseg1 = this.Config<int>("LPC17_40_CAN_TSEG1")
            .Prompt("TSEG1 quanta")
            .Default(6)
            .Help("The number of CAN time quanta in segment 1. Default: 6");

        Lpc1740CanTseg2 = this.Config<int>("LPC17_40_CAN_TSEG2")
            .Prompt("TSEG2 quanta")
            .Default(4)
            .Help("The number of CAN time quanta in segment 2. Default: 7");

        Lpc1740CanSam = this.Config<bool>("LPC17_40_CAN_SAM")
            .Prompt("CAN sampling")
            .Default(false)
            .Help("The bus is sampled 3 times (recommended for low to medium speed buses to spikes on the bus-line).");

        if (Symbols.DebugCanInfo.Value)
        {
            Lpc1740CanRegdebug = this.Config<bool>("LPC17_40_CAN_REGDEBUG")
                .Prompt("Register level debug")
                .Default(false)
                .Help("Output detailed register-level CAN debug information.  Requires also\nCONFIG_DEBUG_CAN_INFO.");
        }
    }
}

internal sealed class Lpc17xx40xxI2cDriverOptionsMenu : Menu
{
    public Config<int> Lpc1740I2c0Frequency { get; private set; } = null!;
    public Config<int> Lpc1740I2c1Frequency { get; private set; } = null!;
    public Config<int> Lpc1740I2c2Frequency { get; private set; } = null!;

    internal Lpc17xx40xxI2cDriverOptionsMenu() : base("I2C driver options")
    {
        if (Symbols.Lpc1740I2c0.Value)
        {
            Lpc1740I2c0Frequency = this.Config<int>("LPC17_40_I2C0_FREQUENCY")
                .Prompt("I2C0 frequency")
                .Default(100000);
        }

        if (Symbols.Lpc1740I2c1.Value)
        {
            Lpc1740I2c1Frequency = this.Config<int>("LPC17_40_I2C1_FREQUENCY")
                .Prompt("I2C1 frequency")
                .Default(100000);
        }

        if (Symbols.Lpc1740I2c2.Value)
        {
            Lpc1740I2c2Frequency = this.Config<int>("LPC17_40_I2C2_FREQUENCY")
                .Prompt("I2C2 frequency")
                .Default(100000);
        }
    }
}

internal sealed class Lpc17xx40xxSdcardConfigurationMenu : Menu
{
    public Config<bool> Lpc1740SdcardDma { get; private set; } = null!;
    public Config<bool> Lpc1740SdcardWidthD1Only { get; private set; } = null!;

    internal Lpc17xx40xxSdcardConfigurationMenu() : base("SDCARD Configuration")
    {
        if (Symbols.Lpc1740Gpdma.Value)
        {
            Lpc1740SdcardDma = this.Config<bool>("LPC17_40_SDCARD_DMA")
                .Prompt("Support DMA data transfers")
                .Default(static () => Symbols.Lpc1740Gpdma.Value)
                .Help("Support DMA data transfers.\nEnable SD card DMA data transfers.  This is marginally optional.\nFor most usages, SD accesses will cause data overruns if used without\nDMA.");
            if (Symbols.Lpc1740SdcardDma.Value)
            {
                Symbols.SdioDma.Value = true;
            }
        }

        Lpc1740SdcardWidthD1Only = this.Config<bool>("LPC17_40_SDCARD_WIDTH_D1_ONLY")
            .Prompt("Use D1 only")
            .Default(false)
            .Help("Select 1-bit transfer mode.  This may be selected to force the driver\noperate with only a single data line (the default is to use all\n4 SD data lines).Default: 4-bit transfer mode.");
    }
}

internal sealed class Lpc17xx40xxEthernetDriverOptionsMenu : Menu
{
    public Config<bool> Lpc1740PhyAutoneg { get; private set; } = null!;
    public Config<bool> Lpc1740PhyCementDisable { get; private set; } = null!;
    public Config<bool> Lpc1740PhySpeed100 { get; private set; } = null!;
    public Config<bool> Lpc1740PhyFduplex { get; private set; } = null!;
    public Config<int> Lpc1740EmacramSize { get; private set; } = null!;
    public Config<int> Lpc1740EthNtxdesc { get; private set; } = null!;
    public Config<int> Lpc1740EthNrxdesc { get; private set; } = null!;
    public Config<bool> Lpc1740NetWol { get; private set; } = null!;
    public Config<bool> Lpc1740NetRegdebug { get; private set; } = null!;
    public Config<bool> Lpc1740EthHash { get; private set; } = null!;
    public Config<bool> Lpc1740Multicast { get; private set; } = null!;

    internal Lpc17xx40xxEthernetDriverOptionsMenu() : base("Ethernet driver options")
    {
        Lpc1740PhyAutoneg = this.Config<bool>("LPC17_40_PHY_AUTONEG")
            .Prompt("Autonegotiation")
            .Help("Enable auto-negotiation");

        Lpc1740PhyCementDisable = this.Config<bool>("LPC17_40_PHY_CEMENT_DISABLE")
            .Prompt("Don't re-write the PHY mode")
            .Help("Re-writing the PHY mode might cause problems with some PHYs.");

        if (!Lpc1740PhyAutoneg.Value)
        {
            Lpc1740PhySpeed100 = this.Config<bool>("LPC17_40_PHY_SPEED100")
                .Prompt("100Mbit/Sec")
                .Help("Select 100Mbit vs. 10Mbit speed.");
        }

        if (!Lpc1740PhyAutoneg.Value)
        {
            Lpc1740PhyFduplex = this.Config<bool>("LPC17_40_PHY_FDUPLEX")
                .Prompt("Full duplex")
                .Help("Select full (vs. half) duplex");
        }

        Lpc1740EmacramSize = this.Config<int>("LPC17_40_EMACRAM_SIZE")
            .Prompt("EMAC RAM Size")
            .Default(16384)
            .Help("Size of EMAC RAM.  Default: 16384 bytes");

        Lpc1740EthNtxdesc = this.Config<int>("LPC17_40_ETH_NTXDESC")
            .Prompt("Number of Tx descriptors")
            .Default(13)
            .Help("Configured number of Tx descriptors. Default: 13");

        Lpc1740EthNrxdesc = this.Config<int>("LPC17_40_ETH_NRXDESC")
            .Prompt("Number of Rx descriptors")
            .Default(13)
            .Help("Configured number of Rx descriptors. Default: 13");

        Lpc1740NetWol = this.Config<bool>("LPC17_40_NET_WOL")
            .Prompt("Wake-up on LAN")
            .Default(false)
            .Help("Enable Wake-up on Lan (not fully implemented).");

        if (Symbols.DebugNetInfo.Value)
        {
            Lpc1740NetRegdebug = this.Config<bool>("LPC17_40_NET_REGDEBUG")
                .Prompt("Ethernet register-level debug")
                .Default(false)
                .Help("Enable low level register debug.  Also needs CONFIG_DEBUG_NET_INFO.");
        }

        Lpc1740EthHash = this.Config<bool>("LPC17_40_ETH_HASH")
            .Prompt("Hashing")
            .Default(false)
            .Help("Enable receipt of near-perfect match frames.");

        Lpc1740Multicast = this.Config<bool>("LPC17_40_MULTICAST")
            .Prompt("Multicast")
            .Default(static () => Symbols.NetMcastgroup.Value)
            .Help("Enable receipt of multicast (and unicast) frames. Automatically set\nif NET_MCASTGROUP is selected.");
    }
}

internal sealed class Lpc17xx40xxLcdDeviceDriverOptionsMenu : Menu
{
    public enum BitsPerPixel { Bpp1, Bpp2, Bpp4, Bpp8, Bpp16, Bpp24, Bpp16565, Bpp12444 }
    public Config<Hex> Lpc1740LcdVrambase { get; private set; } = null!;
    public Config<int> Lpc1740LcdRefreshFreq { get; private set; } = null!;
    public Config<bool> Lpc1740LcdBacklight { get; private set; } = null!;
    public Config<bool> Lpc1740LcdTftpanel { get; private set; } = null!;
    public Config<bool> Lpc1740LcdMonochrome { get; private set; } = null!;
    public Choice<BitsPerPixel> SelectedBitsPerPixel { get; private set; } = null!;
    public Config<Hex> Lpc1740LcdBackcolor { get; private set; } = null!;
    public Config<int> Lpc1740LcdHwidth { get; private set; } = null!;
    public Config<int> Lpc1740LcdHpulse { get; private set; } = null!;
    public Config<int> Lpc1740LcdHfrontporch { get; private set; } = null!;
    public Config<int> Lpc1740LcdHbackporch { get; private set; } = null!;
    public Config<int> Lpc1740LcdVheight { get; private set; } = null!;
    public Config<int> Lpc1740LcdVpulse { get; private set; } = null!;
    public Config<int> Lpc1740LcdVfrontporch { get; private set; } = null!;
    public Config<int> Lpc1740LcdVbackporch { get; private set; } = null!;

    internal Lpc17xx40xxLcdDeviceDriverOptionsMenu() : base("LCD device driver options")
    {
        Lpc1740LcdVrambase = this.Config<Hex>("LPC17_40_LCD_VRAMBASE")
            .Prompt("Video RAM base address")
            .Default(static () => RuleValue.From("0xa0010000"))
            .Help("Base address of the video RAM frame buffer.  The default is\n(LPC17_40_EXTDRAM_CS0 + 0x00010000)");

        Lpc1740LcdRefreshFreq = this.Config<int>("LPC17_40_LCD_REFRESH_FREQ")
            .Prompt("LCD refresh rate (Hz)")
            .Default(50)
            .Help("LCD refresh rate (Hz)");

        Lpc1740LcdBacklight = this.Config<bool>("LPC17_40_LCD_BACKLIGHT")
            .Prompt("Enable backlight")
            .Default(true)
            .Help("Enable backlight support.  If LPC17_40_LCD_BACKLIGHT is selected, then\nthe board-specific logic must provide this lpc17_40_backlight()\ninterface so that the LCD driver can turn the backlight on and off\nas necessary.  You should select this option and implement\nlpc17_40_backlight() if your board provides GPIO control over the\nbacklight.  This interface provides only ON/OFF control of the\nbacklight.  If you want finer control over the backlight level (for\nexample, using PWM), then this interface would need to be extended.");

        Lpc1740LcdTftpanel = this.Config<bool>("LPC17_40_LCD_TFTPANEL")
            .Prompt("TFT Panel")
            .Default(true)
            .Help("TFT Panel vs. STN display.  STN display panels require algorithmic\npixel pattern generation to provide pseudo gray scaling on\nmonochrome displays, or color creation on color displays.  TFT\ndisplay panels require the digital color value of each pixel to be\napplied to the display data inputs.");

        if (!Lpc1740LcdTftpanel.Value)
        {
            Lpc1740LcdMonochrome = this.Config<bool>("LPC17_40_LCD_MONOCHROME")
                .Prompt("Monochrome LCD")
                .Default(false)
                .Help("STN LCD monochrome/color selection.  Selects monochrome LCD.  This\nselection has no meaning for a TFT panel.");
        }

        SelectedBitsPerPixel = this.Choice<BitsPerPixel>(choice =>
        {
            choice.Prompt("Bits per pixel");
            choice.Default(BitsPerPixel.Bpp24, when: () => Lpc1740LcdTftpanel.Value);
            choice.Default(BitsPerPixel.Bpp16565, when: () => !Lpc1740LcdTftpanel.Value);

            choice.Option(BitsPerPixel.Bpp1, "LPC17_40_LCD_BPP1", "1 bit per pixel");

            choice.Option(BitsPerPixel.Bpp2, "LPC17_40_LCD_BPP2", "2 bit per pixel");

            choice.Option(BitsPerPixel.Bpp4, "LPC17_40_LCD_BPP4", "4 bit per pixel");

            choice.Option(BitsPerPixel.Bpp8, "LPC17_40_LCD_BPP8", "8 bit per pixel");

            if (!Lpc1740LcdMonochrome.Value)
            {
                choice.Option(BitsPerPixel.Bpp16, "LPC17_40_LCD_BPP16", "16 bit per pixel");
            }

            if (Lpc1740LcdTftpanel.Value)
            {
                choice.Option(BitsPerPixel.Bpp24, "LPC17_40_LCD_BPP24", "24 bit per pixel");
            }

            if (!Lpc1740LcdMonochrome.Value)
            {
                choice.Option(BitsPerPixel.Bpp16565, "LPC17_40_LCD_BPP16_565", "16 bpp, 5:6:5 mode");
            }

            if (!Lpc1740LcdMonochrome.Value)
            {
                choice.Option(BitsPerPixel.Bpp12444, "LPC17_40_LCD_BPP12_444", "12 bpp, 4:4:4 mode");
            }
        });

        Lpc1740LcdBackcolor = this.Config<Hex>("LPC17_40_LCD_BACKCOLOR")
            .Prompt("Initial background color")
            .Default(static () => RuleValue.From("0x0"))
            .Help("Initial background color");

        Lpc1740LcdHwidth = this.Config<int>("LPC17_40_LCD_HWIDTH")
            .Prompt("Display width (pixels)")
            .Default(480)
            .Help("Horizontal width the display in pixels");

        Lpc1740LcdHpulse = this.Config<int>("LPC17_40_LCD_HPULSE")
            .Prompt("Horizontal pulse")
            .Default(2);

        Lpc1740LcdHfrontporch = this.Config<int>("LPC17_40_LCD_HFRONTPORCH")
            .Prompt("Horizontal front porch")
            .Default(5);

        Lpc1740LcdHbackporch = this.Config<int>("LPC17_40_LCD_HBACKPORCH")
            .Prompt("Horizontal back porch")
            .Default(40);

        Lpc1740LcdVheight = this.Config<int>("LPC17_40_LCD_VHEIGHT")
            .Prompt("Display height (rows)")
            .Default(272)
            .Help("Vertical height of the display in rows");

        Lpc1740LcdVpulse = this.Config<int>("LPC17_40_LCD_VPULSE")
            .Prompt("Vertical pulse")
            .Default(2);

        Lpc1740LcdVfrontporch = this.Config<int>("LPC17_40_LCD_VFRONTPORCH")
            .Prompt("Vertical front porch")
            .Default(8);

        Lpc1740LcdVbackporch = this.Config<int>("LPC17_40_LCD_VBACKPORCH")
            .Prompt("Vertical back porch")
            .Default(8);
    }
}

internal sealed class Lpc17xx40xxUsbDeviceDriverOptionsMenu : Menu
{
    public Config<int> Lpc1740UsbdevEp0Maxsize { get; private set; } = null!;
    public Config<bool> Lpc1740UsbdevFrameInterrupt { get; private set; } = null!;
    public Config<bool> Lpc1740UsbdevEpfastInterrupt { get; private set; } = null!;
    public Config<int> Lpc1740UsbdevNdmadescriptors { get; private set; } = null!;
    public Config<bool> Lpc1740UsbdevDma { get; private set; } = null!;
    public Config<bool> Lpc1740UsbdevNovbus { get; private set; } = null!;
    public Config<bool> Lpc1740UsbdevNosoftconnect { get; private set; } = null!;
    public Config<bool> Lpc1740UsbdevNoled { get; private set; } = null!;
    public Config<bool> Lpc1740UsbdevRegdebug { get; private set; } = null!;

    internal Lpc17xx40xxUsbDeviceDriverOptionsMenu() : base("USB device driver options")
    {
        Lpc1740UsbdevEp0Maxsize = this.Config<int>("LPC17_40_USBDEV_EP0_MAXSIZE")
            .Prompt("EP0 Max packet size")
            .Default(64)
            .Help("Endpoint 0 maximum packet size.  Default: 64");

        Lpc1740UsbdevFrameInterrupt = this.Config<bool>("LPC17_40_USBDEV_FRAME_INTERRUPT")
            .Prompt("USB frame interrupt")
            .Default(false)
            .Help("Handle USB Start-Of-Frame events.  Enable reading SOF from interrupt\nhandler vs. simply reading on demand. Probably a bad idea... Unless\nthere is some issue with sampling the SOF from hardware asynchronously.");

        Lpc1740UsbdevEpfastInterrupt = this.Config<bool>("LPC17_40_USBDEV_EPFAST_INTERRUPT")
            .Prompt("EP fast interrupt handling")
            .Default(false)
            .Help("Enable high priority interrupts.  I have no idea why you might want to do that");

        Lpc1740UsbdevNdmadescriptors = this.Config<int>("LPC17_40_USBDEV_NDMADESCRIPTORS")
            .Prompt("Number of DMA descriptors")
            .Default(8)
            .Help("Number of DMA descriptors to allocate in SRAM.  Default: 8");

        Lpc1740UsbdevDma = this.Config<bool>("LPC17_40_USBDEV_DMA")
            .Prompt("Enable USB device DMA")
            .Default(false)
            .Help("Enable lpc17xx/lpc40xx-specific DMA support");

        Lpc1740UsbdevNovbus = this.Config<bool>("LPC17_40_USBDEV_NOVBUS")
            .Prompt("Disable VBUS support")
            .Default(false)
            .Help("Define if the hardware implementation does not support the VBUS signal");

        Lpc1740UsbdevNosoftconnect = this.Config<bool>("LPC17_40_USBDEV_NOSOFTCONNECT")
            .Prompt("Disable Softconnect support")
            .Default(false)
            .Help("Define if the hardware implementation does not support the Softconnect signal");

        Lpc1740UsbdevNoled = this.Config<bool>("LPC17_40_USBDEV_NOLED")
            .Prompt("Disable USB device LED support")
            .Default(false)
            .Help("Define if the hardware implementation does not support the LED output");

        if (Symbols.DebugUsbInfo.Value)
        {
            Lpc1740UsbdevRegdebug = this.Config<bool>("LPC17_40_USBDEV_REGDEBUG")
                .Prompt("Register level debug")
                .Default(false)
                .Help("Output detailed register-level USB device debug information.  Requires\nalso CONFIG_DEBUG_USB_INFO.");
        }
    }
}

internal sealed class Lpc17xx40xxUsbHostDriverOptionsMenu : Menu
{
    public Config<int> Lpc1740OhciramSize { get; private set; } = null!;
    public Config<int> Lpc1740UsbhostNeds { get; private set; } = null!;
    public Config<int> Lpc1740UsbhostNtds { get; private set; } = null!;
    public Config<int> Lpc1740UsbhostTdbuffers { get; private set; } = null!;
    public Config<int> Lpc1740UsbhostTdbufsize { get; private set; } = null!;
    public Config<int> Lpc1740UsbhostIobufsize { get; private set; } = null!;
    public Config<int> Lpc1740UsbhostNprealloc { get; private set; } = null!;
    public Config<bool> Lpc1740UsbhostRegdebug { get; private set; } = null!;

    internal Lpc17xx40xxUsbHostDriverOptionsMenu() : base("USB host driver options")
    {
        Lpc1740OhciramSize = this.Config<int>("LPC17_40_OHCIRAM_SIZE")
            .Prompt("OHCI RAM Size")
            .Default(16384)
            .Help("Total size of OHCI RAM (in AHB SRAM Bank 1).  Default: 16384");

        Lpc1740UsbhostNeds = this.Config<int>("LPC17_40_USBHOST_NEDS")
            .Prompt("Number of Endpoint Descriptors")
            .Default(2)
            .Help("Number of endpoint descriptors.  Default: 2");

        Lpc1740UsbhostNtds = this.Config<int>("LPC17_40_USBHOST_NTDS")
            .Prompt("Number of transfer descriptors")
            .Default(3)
            .Help("Number of transfer descriptors. Default: 3");

        Lpc1740UsbhostTdbuffers = this.Config<int>("LPC17_40_USBHOST_TDBUFFERS")
            .Prompt("Number of descriptor buffers")
            .Default(2)
            .Help("Number of transfer descriptor buffers.  Default: 2");

        Lpc1740UsbhostTdbufsize = this.Config<int>("LPC17_40_USBHOST_TDBUFSIZE")
            .Prompt("Descriptor buffer size")
            .Default(128)
            .Help("Size of one transfer descriptor buffer.  Default 128");

        Lpc1740UsbhostIobufsize = this.Config<int>("LPC17_40_USBHOST_IOBUFSIZE")
            .Prompt("I/O buffer size")
            .Default(512)
            .Help("Size of one end-user I/O buffer.  This can be zero if the application\ncan guarantee that all end-user I/O buffers reside in AHB SRAM.");

        Lpc1740UsbhostNprealloc = this.Config<int>("LPC17_40_USBHOST_NPREALLOC")
            .Prompt("Max concurrent transfers")
            .Default(8, when: static () => Symbols.UsbhostHub.Value)
            .Default(4, when: static () => !Symbols.UsbhostHub.Value)
            .Help("This number represents a number of pre-allocated structures to support\nconcurrent data transfers.  This number limits that number of concurrent\nasynchronous IN endpoint transfer that can be supported.");

        if (Symbols.DebugUsbInfo.Value)
        {
            Lpc1740UsbhostRegdebug = this.Config<bool>("LPC17_40_USBHOST_REGDEBUG")
                .Prompt("Register level debug")
                .Default(false)
                .Help("Output detailed register-level USB host debug information.  Requires\nalso CONFIG_DEBUG_USB_INFO.");
        }
    }
}
