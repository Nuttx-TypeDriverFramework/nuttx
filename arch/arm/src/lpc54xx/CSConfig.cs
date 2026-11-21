using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Arch.Arm.Src.Lpc54xx;

internal sealed class Lpc54xxMenu : Menu
{
    public enum Lpc54xxChipSelection { Lpc54628, Lpc54618, Lpc54616, Lpc54608, Lpc54607, Lpc54606, Lpc54605 }
    public Choice<Lpc54xxChipSelection> SelectedLpc54xxChipSelection { get; private set; } = null!;
    public Config<bool> ArchFamilyLpc546xx { get; private set; } = null!;
    public Config<bool> ArchLpc54HaveFsusb { get; private set; } = null!;
    public Config<bool> ArchLpc54HaveHsusb { get; private set; } = null!;
    public Config<bool> ArchLpc54HaveEthernet { get; private set; } = null!;
    public Config<bool> ArchLpc54HaveCan20 { get; private set; } = null!;
    public Config<bool> ArchLpc54HaveCanfd { get; private set; } = null!;
    public Config<bool> ArchLpc54HaveLcd { get; private set; } = null!;
    public Config<bool> ArchLpc54HaveSha { get; private set; } = null!;
    public Config<bool> Lpc54HaveI2cMaster { get; private set; } = null!;
    public Config<bool> Lpc54HaveFlexcomm { get; private set; } = null!;
    public Config<bool> Lpc54Flexcomm0 { get; private set; } = null!;
    public Config<bool> Lpc54Flexcomm1 { get; private set; } = null!;
    public Config<bool> Lpc54Flexcomm2 { get; private set; } = null!;
    public Config<bool> Lpc54Flexcomm3 { get; private set; } = null!;
    public Config<bool> Lpc54Flexcomm4 { get; private set; } = null!;
    public Config<bool> Lpc54Flexcomm5 { get; private set; } = null!;
    public Config<bool> Lpc54Flexcomm6 { get; private set; } = null!;
    public Config<bool> Lpc54Flexcomm7 { get; private set; } = null!;
    public Config<bool> Lpc54Flexcomm8 { get; private set; } = null!;
    public Config<bool> Lpc54Flexcomm9 { get; private set; } = null!;
    public Config<bool> Lpc54HaveSpiMaster { get; private set; } = null!;
    public Config<bool> Lpc54HaveUsart { get; private set; } = null!;
    public Lpc54xxLPC54xxPeripheralSelectionMenu LPC54xxPeripheralSelection { get; private set; } = null!;
    public Lpc54xxGpioInterruptConfigurationMenu GpioInterruptConfiguration { get; private set; } = null!;
    public Lpc54xxEmcConfigurationMenu EmcConfiguration { get; private set; } = null!;
    public Lpc54xxSpiMasterConfigurationMenu SpiMasterConfiguration { get; private set; } = null!;
    public Lpc54xxUsb0OhciOptionsMenu Usb0OhciOptions { get; private set; } = null!;
    public Lpc54xxEthernetConfigurationMenu EthernetConfiguration { get; private set; } = null!;
    public Lpc54xxSdMmcConfigurationMenu SdMmcConfiguration { get; private set; } = null!;
    public Lpc54xxLcdConfigurationMenu LcdConfiguration { get; private set; } = null!;

    internal Lpc54xxMenu()
    {
        this.Comment("LPC54xx Configuration Options");

        if (Symbols.ArchChipLpc54xx.Value)
        {
            SelectedLpc54xxChipSelection = this.Choice<Lpc54xxChipSelection>(choice =>
            {
                choice.Prompt("LPC54XX Chip Selection");
                choice.Default(Lpc54xxChipSelection.Lpc54628);

                choice.Option(Lpc54xxChipSelection.Lpc54628, "ARCH_CHIP_LPC54628", "LPC54628");
                if (choice.Is(Lpc54xxChipSelection.Lpc54628))
                {
                    Symbols.ArchFamilyLpc546xx.Value = true;
                    Symbols.ArchLpc54HaveFsusb.Value = true;
                    Symbols.ArchLpc54HaveHsusb.Value = true;
                    Symbols.ArchLpc54HaveEthernet.Value = true;
                    Symbols.ArchLpc54HaveCan20.Value = true;
                    Symbols.ArchLpc54HaveCanfd.Value = true;
                    Symbols.ArchLpc54HaveLcd.Value = true;
                    Symbols.ArchLpc54HaveSha.Value = true;
                }

                choice.Option(Lpc54xxChipSelection.Lpc54618, "ARCH_CHIP_LPC54618", "LPC54618");
                if (choice.Is(Lpc54xxChipSelection.Lpc54618))
                {
                    Symbols.ArchFamilyLpc546xx.Value = true;
                    Symbols.ArchLpc54HaveFsusb.Value = true;
                    Symbols.ArchLpc54HaveHsusb.Value = true;
                    Symbols.ArchLpc54HaveEthernet.Value = true;
                    Symbols.ArchLpc54HaveCan20.Value = true;
                    Symbols.ArchLpc54HaveCanfd.Value = true;
                    Symbols.ArchLpc54HaveLcd.Value = true;
                }

                choice.Option(Lpc54xxChipSelection.Lpc54616, "ARCH_CHIP_LPC54616", "LPC54616");
                if (choice.Is(Lpc54xxChipSelection.Lpc54616))
                {
                    Symbols.ArchFamilyLpc546xx.Value = true;
                    Symbols.ArchLpc54HaveFsusb.Value = true;
                    Symbols.ArchLpc54HaveHsusb.Value = true;
                    Symbols.ArchLpc54HaveEthernet.Value = true;
                    Symbols.ArchLpc54HaveCan20.Value = true;
                    Symbols.ArchLpc54HaveCanfd.Value = true;
                }

                choice.Option(Lpc54xxChipSelection.Lpc54608, "ARCH_CHIP_LPC54608", "LPC54608");
                if (choice.Is(Lpc54xxChipSelection.Lpc54608))
                {
                    Symbols.ArchFamilyLpc546xx.Value = true;
                    Symbols.ArchLpc54HaveFsusb.Value = true;
                    Symbols.ArchLpc54HaveEthernet.Value = true;
                    Symbols.ArchLpc54HaveCan20.Value = true;
                    Symbols.ArchLpc54HaveLcd.Value = true;
                }

                choice.Option(Lpc54xxChipSelection.Lpc54607, "ARCH_CHIP_LPC54607", "LPC54607");
                if (choice.Is(Lpc54xxChipSelection.Lpc54607))
                {
                    Symbols.ArchFamilyLpc546xx.Value = true;
                    Symbols.ArchLpc54HaveFsusb.Value = true;
                    Symbols.ArchLpc54HaveHsusb.Value = true;
                    Symbols.ArchLpc54HaveEthernet.Value = true;
                }

                choice.Option(Lpc54xxChipSelection.Lpc54606, "ARCH_CHIP_LPC54606", "LPC54606");
                if (choice.Is(Lpc54xxChipSelection.Lpc54606))
                {
                    Symbols.ArchFamilyLpc546xx.Value = true;
                    Symbols.ArchLpc54HaveFsusb.Value = true;
                    Symbols.ArchLpc54HaveHsusb.Value = true;
                    Symbols.ArchLpc54HaveEthernet.Value = true;
                    Symbols.ArchLpc54HaveCan20.Value = true;
                }

                choice.Option(Lpc54xxChipSelection.Lpc54605, "ARCH_CHIP_LPC54605", "LPC54605");
                if (choice.Is(Lpc54xxChipSelection.Lpc54605))
                {
                    Symbols.ArchFamilyLpc546xx.Value = true;
                    Symbols.ArchLpc54HaveFsusb.Value = true;
                    Symbols.ArchLpc54HaveHsusb.Value = true;
                }
            });
        }

        ArchFamilyLpc546xx = this.Config<bool>("ARCH_FAMILY_LPC546XX")
            .Default(false);

        ArchLpc54HaveFsusb = this.Config<bool>("ARCH_LPC54_HAVE_FSUSB")
            .Default(false);

        ArchLpc54HaveHsusb = this.Config<bool>("ARCH_LPC54_HAVE_HSUSB")
            .Default(false);

        ArchLpc54HaveEthernet = this.Config<bool>("ARCH_LPC54_HAVE_ETHERNET")
            .Default(false);

        ArchLpc54HaveCan20 = this.Config<bool>("ARCH_LPC54_HAVE_CAN20")
            .Default(false);

        ArchLpc54HaveCanfd = this.Config<bool>("ARCH_LPC54_HAVE_CANFD")
            .Default(false);

        ArchLpc54HaveLcd = this.Config<bool>("ARCH_LPC54_HAVE_LCD")
            .Default(false);

        ArchLpc54HaveSha = this.Config<bool>("ARCH_LPC54_HAVE_SHA")
            .Default(false);

        Lpc54HaveI2cMaster = this.Config<bool>("LPC54_HAVE_I2C_MASTER")
            .Default(false);

        Lpc54HaveFlexcomm = this.Config<bool>("LPC54_HAVE_FLEXCOMM")
            .Default(false);

        Lpc54Flexcomm0 = this.Config<bool>("LPC54_FLEXCOMM0")
            .Default(false);
        if (Symbols.Lpc54Flexcomm0.Value)
        {
            Symbols.Lpc54HaveFlexcomm.Value = true;
        }

        Lpc54Flexcomm1 = this.Config<bool>("LPC54_FLEXCOMM1")
            .Default(false);
        if (Symbols.Lpc54Flexcomm1.Value)
        {
            Symbols.Lpc54HaveFlexcomm.Value = true;
        }

        Lpc54Flexcomm2 = this.Config<bool>("LPC54_FLEXCOMM2")
            .Default(false);
        if (Symbols.Lpc54Flexcomm2.Value)
        {
            Symbols.Lpc54HaveFlexcomm.Value = true;
        }

        Lpc54Flexcomm3 = this.Config<bool>("LPC54_FLEXCOMM3")
            .Default(false);
        if (Symbols.Lpc54Flexcomm3.Value)
        {
            Symbols.Lpc54HaveFlexcomm.Value = true;
        }

        Lpc54Flexcomm4 = this.Config<bool>("LPC54_FLEXCOMM4")
            .Default(false);
        if (Symbols.Lpc54Flexcomm4.Value)
        {
            Symbols.Lpc54HaveFlexcomm.Value = true;
        }

        Lpc54Flexcomm5 = this.Config<bool>("LPC54_FLEXCOMM5")
            .Default(false);
        if (Symbols.Lpc54Flexcomm5.Value)
        {
            Symbols.Lpc54HaveFlexcomm.Value = true;
        }

        Lpc54Flexcomm6 = this.Config<bool>("LPC54_FLEXCOMM6")
            .Default(false);
        if (Symbols.Lpc54Flexcomm6.Value)
        {
            Symbols.Lpc54HaveFlexcomm.Value = true;
        }

        Lpc54Flexcomm7 = this.Config<bool>("LPC54_FLEXCOMM7")
            .Default(false);
        if (Symbols.Lpc54Flexcomm7.Value)
        {
            Symbols.Lpc54HaveFlexcomm.Value = true;
        }

        Lpc54Flexcomm8 = this.Config<bool>("LPC54_FLEXCOMM8")
            .Default(false);
        if (Symbols.Lpc54Flexcomm8.Value)
        {
            Symbols.Lpc54HaveFlexcomm.Value = true;
        }

        Lpc54Flexcomm9 = this.Config<bool>("LPC54_FLEXCOMM9")
            .Default(false);
        if (Symbols.Lpc54Flexcomm9.Value)
        {
            Symbols.Lpc54HaveFlexcomm.Value = true;
        }

        Lpc54HaveSpiMaster = this.Config<bool>("LPC54_HAVE_SPI_MASTER")
            .Default(false);

        Lpc54HaveUsart = this.Config<bool>("LPC54_HAVE_USART")
            .Default(false);

        LPC54xxPeripheralSelection = this.Add(new Lpc54xxLPC54xxPeripheralSelectionMenu());

        GpioInterruptConfiguration = this.Add(new Lpc54xxGpioInterruptConfigurationMenu());

        if (Symbols.Lpc54Emc.Value)
        {
            EmcConfiguration = this.Add(new Lpc54xxEmcConfigurationMenu());
        }

        if (Lpc54HaveSpiMaster.Value)
        {
            SpiMasterConfiguration = this.Add(new Lpc54xxSpiMasterConfigurationMenu());
        }

        if (Symbols.Lpc54Ohci.Value)
        {
            Usb0OhciOptions = this.Add(new Lpc54xxUsb0OhciOptionsMenu());
        }

        if (Symbols.Lpc54Ethernet.Value)
        {
            EthernetConfiguration = this.Add(new Lpc54xxEthernetConfigurationMenu());
        }

        if (Symbols.Lpc54Sdmmc.Value)
        {
            SdMmcConfiguration = this.Add(new Lpc54xxSdMmcConfigurationMenu());
        }

        if (Symbols.Lpc54Lcd.Value)
        {
            LcdConfiguration = this.Add(new Lpc54xxLcdConfigurationMenu());
        }
    }
}

internal sealed class Lpc54xxLPC54xxPeripheralSelectionMenu : Menu
{
    public Config<bool> Lpc54Dma { get; private set; } = null!;
    public Lpc54xxFlexcommPeripheralsMenu FlexcommPeripherals { get; private set; } = null!;
    public Config<bool> Lpc54Emc { get; private set; } = null!;
    public Config<bool> Lpc54Ohci { get; private set; } = null!;
    public Config<bool> Lpc54Ethernet { get; private set; } = null!;
    public Config<bool> Lpc54Lcd { get; private set; } = null!;
    public Config<bool> Lpc54Rng { get; private set; } = null!;
    public Config<bool> Lpc54Rtc { get; private set; } = null!;
    public Config<bool> Lpc54Sdmmc { get; private set; } = null!;
    public Config<bool> Lpc54Wwdt { get; private set; } = null!;

    internal Lpc54xxLPC54xxPeripheralSelectionMenu() : base("LPC54xx Peripheral Selection")
    {
        if (Symbols.Experimental.Value)
        {
            Lpc54Dma = this.Config<bool>("LPC54_DMA")
                .Prompt("DMA")
                .Default(false);
            if (Symbols.Lpc54Dma.Value)
            {
                Symbols.ArchDma.Value = true;
            }
        }

        FlexcommPeripherals = this.Add(new Lpc54xxFlexcommPeripheralsMenu());

        Lpc54Emc = this.Config<bool>("LPC54_EMC")
            .Prompt("External Memory Controller (EMC)")
            .Default(false);

        Lpc54Ohci = this.Config<bool>("LPC54_OHCI")
            .Prompt("USB0 OHCI")
            .Default(false);
        if (Symbols.Lpc54Ohci.Value)
        {
            Symbols.Usbhost.Value = true;
            Symbols.UsbhostHaveAsynch.Value = true;
        }

        Lpc54Ethernet = this.Config<bool>("LPC54_ETHERNET")
            .Prompt("Ethernet")
            .Default(false);
        if (Symbols.Lpc54Ethernet.Value)
        {
            Symbols.Netdevices.Value = true;
            Symbols.ArchHavePhy.Value = true;
        }

        if (Symbols.ArchLpc54HaveLcd.Value)
        {
            Lpc54Lcd = this.Config<bool>("LPC54_LCD")
                .Prompt("LCD controller")
                .Default(false);
        }

        Lpc54Rng = this.Config<bool>("LPC54_RNG")
            .Prompt("Random Number Generator (RNG)")
            .Default(false);
        if (Symbols.Lpc54Rng.Value)
        {
            Symbols.ArchHaveRng.Value = true;
        }

        Lpc54Rtc = this.Config<bool>("LPC54_RTC")
            .Prompt("Real Time Clock (RTC)")
            .Default(false);
        if (Symbols.Lpc54Rtc.Value)
        {
            Symbols.Rtc.Value = true;
        }

        if (Symbols.Experimental.Value)
        {
            Lpc54Sdmmc = this.Config<bool>("LPC54_SDMMC")
                .Prompt("SD/MMC")
                .Default(false);
            if (Symbols.Lpc54Sdmmc.Value)
            {
                Symbols.ArchHaveSdio.Value = true;
                Symbols.SdioBlocksetup.Value = true;
            }
        }

        if (Symbols.Experimental.Value)
        {
            Lpc54Wwdt = this.Config<bool>("LPC54_WWDT")
                .Prompt("Windowing Watchdog Timer (WWDT)")
                .Default(false);
        }
    }
}

internal sealed class Lpc54xxGpioInterruptConfigurationMenu : Menu
{
    public Config<bool> Lpc54Gpioirq { get; private set; } = null!;
    public Config<bool> Lpc54GpioirqGroups { get; private set; } = null!;

    internal Lpc54xxGpioInterruptConfigurationMenu() : base("GPIO Interrupt Configuration")
    {
        Lpc54Gpioirq = this.Config<bool>("LPC54_GPIOIRQ")
            .Prompt("Support GPIO Interrupts")
            .Default(false);

        if (Lpc54Gpioirq.Value && Symbols.Experimental.Value)
        {
            Lpc54GpioirqGroups = this.Config<bool>("LPC54_GPIOIRQ_GROUPS")
                .Prompt("Support GPIO Interrupt groups")
                .Default(false);
        }
    }
}

internal sealed class Lpc54xxEmcConfigurationMenu : Menu
{
    public Config<bool> Lpc54EmcStatic { get; private set; } = null!;
    public Config<bool> Lpc54EmcStaticCs0 { get; private set; } = null!;
    public Config<Hex> Lpc54EmcStaticCs0Offset { get; private set; } = null!;
    public Config<Hex> Lpc54EmcStaticCs0Size { get; private set; } = null!;
    public Config<bool> Lpc54EmcStaticCs1 { get; private set; } = null!;
    public Config<Hex> Lpc54EmcStaticCs1Offset { get; private set; } = null!;
    public Config<Hex> Lpc54EmcStaticCs1Size { get; private set; } = null!;
    public Config<bool> Lpc54EmcStaticCs2 { get; private set; } = null!;
    public Config<Hex> Lpc54EmcStaticCs2Offset { get; private set; } = null!;
    public Config<Hex> Lpc54EmcStaticCs2Size { get; private set; } = null!;
    public Config<bool> Lpc54EmcStaticCs3 { get; private set; } = null!;
    public Config<Hex> Lpc54EmcStaticCs3Offset { get; private set; } = null!;
    public Config<Hex> Lpc54EmcStaticCs3Size { get; private set; } = null!;
    public Config<bool> Lpc54EmcDynamic { get; private set; } = null!;
    public Config<bool> Lpc54EmcDynamicCs0 { get; private set; } = null!;
    public Config<Hex> Lpc54EmcDynamicCs0Offset { get; private set; } = null!;
    public Config<Hex> Lpc54EmcDynamicCs0Size { get; private set; } = null!;
    public Config<bool> Lpc54EmcDynamicCs1 { get; private set; } = null!;
    public Config<Hex> Lpc54EmcDynamicCs1Offset { get; private set; } = null!;
    public Config<Hex> Lpc54EmcDynamicCs1Size { get; private set; } = null!;
    public Config<bool> Lpc54EmcDynamicCs2 { get; private set; } = null!;
    public Config<Hex> Lpc54EmcDynamicCs2Offset { get; private set; } = null!;
    public Config<Hex> Lpc54EmcDynamicCs2Size { get; private set; } = null!;
    public Config<bool> Lpc54EmcDynamicCs3 { get; private set; } = null!;
    public Config<Hex> Lpc54EmcDynamicCs3Offset { get; private set; } = null!;
    public Config<Hex> Lpc54EmcDynamicCs3Size { get; private set; } = null!;

    internal Lpc54xxEmcConfigurationMenu() : base("EMC Configuration")
    {
        Lpc54EmcStatic = this.Config<bool>("LPC54_EMC_STATIC")
            .Prompt("EMC static memory support")
            .Default(false);

        if (Lpc54EmcStatic.Value)
        {
            Lpc54EmcStaticCs0 = this.Config<bool>("LPC54_EMC_STATIC_CS0")
                .Prompt("SRAM on CS0")
                .Default(false);

            if (Lpc54EmcStaticCs0.Value)
            {
                Lpc54EmcStaticCs0Offset = this.Config<Hex>("LPC54_EMC_STATIC_CS0_OFFSET")
                    .Prompt("Heap offset")
                    .Default(static () => RuleValue.From("0x0"))
                    .Help("May be used to reserve memory at the beginning of SRAM for other\nusage.");

                Lpc54EmcStaticCs0Size = this.Config<Hex>("LPC54_EMC_STATIC_CS0_SIZE")
                    .Prompt("SRAM size")
                    .Default(static () => RuleValue.From("0x0"))
                    .Help("Total amount of RAM (after the heap offset) that will be added to\nthe heap.  The may be zero, in which case none of the SRAM will be\nadded to heap, it may be less than the size of heap if memory of\nreserved at the beginning or end of the SRAM form other purpose, or\nit may be the full SRAM size to add the entire SRAM to the heap");
            }

            Lpc54EmcStaticCs1 = this.Config<bool>("LPC54_EMC_STATIC_CS1")
                .Prompt("SRAM on CS1")
                .Default(false);

            if (Lpc54EmcStaticCs1.Value)
            {
                Lpc54EmcStaticCs1Offset = this.Config<Hex>("LPC54_EMC_STATIC_CS1_OFFSET")
                    .Prompt("Heap offset")
                    .Default(static () => RuleValue.From("0x0"))
                    .Help("May be used to reserve memory at the beginning of SRAM for other\nusage.");

                Lpc54EmcStaticCs1Size = this.Config<Hex>("LPC54_EMC_STATIC_CS1_SIZE")
                    .Prompt("Heap size")
                    .Default(static () => RuleValue.From("0x0"))
                    .Help("Total amount of RAM (after the heap offset) that will be added to\nthe heap.  The may be zero, in which case none of the SRAM will be\nadded to heap, it may be less than the size of heap if memory of\nreserved at the beginning or end of the SRAM form other purpose, or\nit may be the full SRAM size to add the entire SRAM to the heap");
            }

            Lpc54EmcStaticCs2 = this.Config<bool>("LPC54_EMC_STATIC_CS2")
                .Prompt("SRAM on CS2")
                .Default(false);

            if (Lpc54EmcStaticCs2.Value)
            {
                Lpc54EmcStaticCs2Offset = this.Config<Hex>("LPC54_EMC_STATIC_CS2_OFFSET")
                    .Prompt("Heap offset")
                    .Default(static () => RuleValue.From("0x0"))
                    .Help("May be used to reserve memory at the beginning of SRAM for other\nusage.");

                Lpc54EmcStaticCs2Size = this.Config<Hex>("LPC54_EMC_STATIC_CS2_SIZE")
                    .Prompt("Heap size")
                    .Default(static () => RuleValue.From("0x0"))
                    .Help("Total amount of RAM (after the heap offset) that will be added to\nthe heap.  The may be zero, in which case none of the SRAM will be\nadded to heap, it may be less than the size of heap if memory of\nreserved at the beginning or end of the SRAM form other purpose, or\nit may be the full SRAM size to add the entire SRAM to the heap");
            }

            Lpc54EmcStaticCs3 = this.Config<bool>("LPC54_EMC_STATIC_CS3")
                .Prompt("SRAM on CS3")
                .Default(false);

            if (Lpc54EmcStaticCs3.Value)
            {
                Lpc54EmcStaticCs3Offset = this.Config<Hex>("LPC54_EMC_STATIC_CS3_OFFSET")
                    .Prompt("Heap offset")
                    .Default(static () => RuleValue.From("0x0"))
                    .Help("May be used to reserve memory at the beginning of SRAM for other\nusage.");

                Lpc54EmcStaticCs3Size = this.Config<Hex>("LPC54_EMC_STATIC_CS3_SIZE")
                    .Prompt("Heap size")
                    .Default(static () => RuleValue.From("0x0"))
                    .Help("Total amount of RAM (after the heap offset) that will be added to\nthe heap.  The may be zero, in which case none of the SRAM will be\nadded to heap, it may be less than the size of heap if memory of\nreserved at the beginning or end of the SRAM form other purpose, or\nit may be the full SRAM size to add the entire SRAM to the heap");
            }
        }

        Lpc54EmcDynamic = this.Config<bool>("LPC54_EMC_DYNAMIC")
            .Prompt("EMC dynamic memory support")
            .Default(true);

        if (Lpc54EmcDynamic.Value)
        {
            Lpc54EmcDynamicCs0 = this.Config<bool>("LPC54_EMC_DYNAMIC_CS0")
                .Prompt("SDRAM on CS0")
                .Default(false);

            if (Lpc54EmcDynamicCs0.Value)
            {
                Lpc54EmcDynamicCs0Offset = this.Config<Hex>("LPC54_EMC_DYNAMIC_CS0_OFFSET")
                    .Prompt("Heap offset")
                    .Default(static () => RuleValue.From("0x0"))
                    .Help("May be used to reserve memory at the beginning of SDRAM for other\nusage.");

                Lpc54EmcDynamicCs0Size = this.Config<Hex>("LPC54_EMC_DYNAMIC_CS0_SIZE")
                    .Prompt("Heap size")
                    .Default(static () => RuleValue.From("0x0"))
                    .Help("Total amount of RAM (after the heap offset) that will be added to\nthe heap.  The may be zero, in which case none of the SDRAM will be\nadded to heap, it may be less than the size of heap if memory of\nreserved at the beginning or end of the SDRAM form other purpose, or\nit may be the full SDRAM size to add the entire SDRAM to the heap");
            }

            Lpc54EmcDynamicCs1 = this.Config<bool>("LPC54_EMC_DYNAMIC_CS1")
                .Prompt("SDRAM on CS1")
                .Default(false);

            if (Lpc54EmcDynamicCs1.Value)
            {
                Lpc54EmcDynamicCs1Offset = this.Config<Hex>("LPC54_EMC_DYNAMIC_CS1_OFFSET")
                    .Prompt("Heap offset")
                    .Default(static () => RuleValue.From("0x0"))
                    .Help("May be used to reserve memory at the beginning of SDRAM for other\nusage.");

                Lpc54EmcDynamicCs1Size = this.Config<Hex>("LPC54_EMC_DYNAMIC_CS1_SIZE")
                    .Prompt("Heap size")
                    .Default(static () => RuleValue.From("0x0"))
                    .Help("Total amount of RAM (after the heap offset) that will be added to\nthe heap.  The may be zero, in which case none of the SDRAM will be\nadded to heap, it may be less than the size of heap if memory of\nreserved at the beginning or end of the SDRAM form other purpose, or\nit may be the full SDRAM size to add the entire SDRAM to the heap");
            }

            Lpc54EmcDynamicCs2 = this.Config<bool>("LPC54_EMC_DYNAMIC_CS2")
                .Prompt("SDRAM on CS2")
                .Default(false);

            if (Lpc54EmcDynamicCs2.Value)
            {
                Lpc54EmcDynamicCs2Offset = this.Config<Hex>("LPC54_EMC_DYNAMIC_CS2_OFFSET")
                    .Prompt("Heap offset")
                    .Default(static () => RuleValue.From("0x0"))
                    .Help("May be used to reserve memory at the beginning of SDRAM for other\nusage.");

                Lpc54EmcDynamicCs2Size = this.Config<Hex>("LPC54_EMC_DYNAMIC_CS2_SIZE")
                    .Prompt("Heap size")
                    .Default(static () => RuleValue.From("0x0"))
                    .Help("Total amount of RAM (after the heap offset) that will be added to\nthe heap.  The may be zero, in which case none of the SDRAM will be\nadded to heap, it may be less than the size of heap if memory of\nreserved at the beginning or end of the SDRAM form other purpose, or\nit may be the full SDRAM size to add the entire SDRAM to the heap");
            }

            Lpc54EmcDynamicCs3 = this.Config<bool>("LPC54_EMC_DYNAMIC_CS3")
                .Prompt("SDRAM on CS3")
                .Default(false);

            if (Lpc54EmcDynamicCs3.Value)
            {
                Lpc54EmcDynamicCs3Offset = this.Config<Hex>("LPC54_EMC_DYNAMIC_CS3_OFFSET")
                    .Prompt("Heap offset")
                    .Default(static () => RuleValue.From("0x0"))
                    .Help("May be used to reserve memory at the beginning of SDRAM for other\nusage.");

                Lpc54EmcDynamicCs3Size = this.Config<Hex>("LPC54_EMC_DYNAMIC_CS3_SIZE")
                    .Prompt("Heap size")
                    .Default(static () => RuleValue.From("0x0"))
                    .Help("Total amount of RAM (after the heap offset) that will be added to\nthe heap.  The may be zero, in which case none of the SDRAM will be\nadded to heap, it may be less than the size of heap if memory of\nreserved at the beginning or end of the SDRAM form other purpose, or\nit may be the full SDRAM size to add the entire SDRAM to the heap");
            }
        }
    }
}

internal sealed class Lpc54xxSpiMasterConfigurationMenu : Menu
{
    public Config<bool> Lpc54SpiWidedata { get; private set; } = null!;

    internal Lpc54xxSpiMasterConfigurationMenu() : base("SPI Master configuration")
    {
        Lpc54SpiWidedata = this.Config<bool>("LPC54_SPI_WIDEDATA")
            .Prompt("Enable wide data")
            .Default(false)
            .Help("The LPC54xxx SPI supports data widths from 4 through 16 bits.  For\ndata from 4 through 8 bits; the receive and transmit data is\nrepresented with a uint8_t type.  For the wider data, data is\nrepresented with a uint16_t.  There is duplication of logic for this\ndifferent widths.  By default, SPI wide data is disabled since that\nis the less frequently used data type and disabling wide data can\nresult in some size reduction.  Select this option if you need wide\nSPI data.");
    }
}

internal sealed class Lpc54xxUsb0OhciOptionsMenu : Menu
{
    public Config<int> Lpc54OhciNeds { get; private set; } = null!;
    public Config<int> Lpc54OhciNtds { get; private set; } = null!;
    public Config<int> Lpc54OhciTdbuffers { get; private set; } = null!;
    public Config<int> Lpc54OhciTdbufsize { get; private set; } = null!;
    public Config<int> Lpc54OhciIobufsize { get; private set; } = null!;
    public Config<int> Lpc54OhciNiobuffers { get; private set; } = null!;
    public Config<int> Lpc54OhciNprealloc { get; private set; } = null!;
    public Config<bool> Lpc54OhciRegdebug { get; private set; } = null!;

    internal Lpc54xxUsb0OhciOptionsMenu() : base("USB0 OHCI Options")
    {
        Lpc54OhciNeds = this.Config<int>("LPC54_OHCI_NEDS")
            .Prompt("Number of Endpoint Descriptors")
            .Default(2)
            .Help("Number of endpoint descriptors.  Default: 2");

        Lpc54OhciNtds = this.Config<int>("LPC54_OHCI_NTDS")
            .Prompt("Number of transfer descriptors")
            .Default(3)
            .Help("Number of transfer descriptors. Default: 3");

        Lpc54OhciTdbuffers = this.Config<int>("LPC54_OHCI_TDBUFFERS")
            .Prompt("Number of descriptor buffers")
            .Default(2)
            .Help("Number of transfer descriptor buffers.  Default: 2");

        Lpc54OhciTdbufsize = this.Config<int>("LPC54_OHCI_TDBUFSIZE")
            .Prompt("Descriptor buffer size")
            .Default(128)
            .Help("Size of one transfer descriptor buffer.  Default 128");

        Lpc54OhciIobufsize = this.Config<int>("LPC54_OHCI_IOBUFSIZE")
            .Prompt("I/O buffer size")
            .Default(512)
            .Help("Size of one end-user I/O buffer.");

        Lpc54OhciNiobuffers = this.Config<int>("LPC54_OHCI_NIOBUFFERS")
            .Prompt("Number of I/O buffer")
            .Default(8, when: static () => Symbols.UsbhostHub.Value)
            .Default(4, when: static () => !Symbols.UsbhostHub.Value)
            .Help("Size of one end-user I/O buffer.");

        Lpc54OhciNprealloc = this.Config<int>("LPC54_OHCI_NPREALLOC")
            .Prompt("Max concurrent transfers")
            .Default(8, when: static () => Symbols.UsbhostHub.Value)
            .Default(4, when: static () => !Symbols.UsbhostHub.Value)
            .Help("This number represents a number of pre-allocated structures to support\nconcurrent data transfers.  This number limits that number of concurrent\nasynchronous IN endpoint transfer that can be supported.");

        if (Symbols.DebugUsbInfo.Value)
        {
            Lpc54OhciRegdebug = this.Config<bool>("LPC54_OHCI_REGDEBUG")
                .Prompt("Register level debug")
                .Default(false)
                .Help("Output detailed register-level USB host debug information.  Requires\nalso CONFIG_DEBUG_USB_INFO.");
        }
    }
}

internal sealed class Lpc54xxEthernetConfigurationMenu : Menu
{
    public Config<int> Lpc54EthPhyaddr { get; private set; } = null!;
    public Config<bool> Lpc54EthMii { get; private set; } = null!;
    public Config<bool> Lpc54EthMultiqueue { get; private set; } = null!;
    public Config<int> Lpc54EthBurstlen { get; private set; } = null!;
    public Config<bool> Lpc54EthTxrr { get; private set; } = null!;
    public Config<bool> Lpc54EthRxrr { get; private set; } = null!;
    public Config<bool> Lpc54EthDynamicmap { get; private set; } = null!;
    public Config<int> Lpc54EthRxq0weight { get; private set; } = null!;
    public Config<int> Lpc54EthRxq1weight { get; private set; } = null!;
    public Config<int> Lpc54EthTxq0weight { get; private set; } = null!;
    public Config<int> Lpc54EthTxq1weight { get; private set; } = null!;
    public Config<bool> Lpc54EthTxStrfwd { get; private set; } = null!;
    public Config<bool> Lpc54EthRxStrfwd { get; private set; } = null!;
    public Config<bool> Lpc54EthRxPromiscuous { get; private set; } = null!;
    public Config<bool> Lpc54EthRxBroadcast { get; private set; } = null!;
    public Config<bool> Lpc54EthRxAllmulticast { get; private set; } = null!;
    public Config<bool> Lpc54EthFlowcontrol { get; private set; } = null!;
    public Config<int> Lpc54EthTxPausetime { get; private set; } = null!;
    public Config<bool> Lpc54Eth8023as2k { get; private set; } = null!;
    public Config<int> Lpc54EthNrxdesc0 { get; private set; } = null!;
    public Config<int> Lpc54EthNrxdesc1 { get; private set; } = null!;
    public Config<int> Lpc54EthNtxdesc0 { get; private set; } = null!;
    public Config<int> Lpc54EthNtxdesc1 { get; private set; } = null!;
    public Config<bool> Lpc54EthRegdebug { get; private set; } = null!;

    internal Lpc54xxEthernetConfigurationMenu() : base("Ethernet configuration")
    {
        Lpc54EthPhyaddr = this.Config<int>("LPC54_ETH_PHYADDR")
            .Prompt("PHY address")
            .Default(1)
            .Help("The 5-bit address of the PHY on the board.  Default: 1");

        Lpc54EthMii = this.Config<bool>("LPC54_ETH_MII")
            .Prompt("Use MII interface")
            .Default(false)
            .Help("Support Ethernet MII interface.  Default:  Use RMII interface.");

        if (Symbols.Experimental.Value)
        {
            Lpc54EthMultiqueue = this.Config<bool>("LPC54_ETH_MULTIQUEUE")
                .Prompt("IEEE 802.1q VLAN AVBTP support")
                .Default(false)
                .Help("Enables software drivers for the special hardware support of\nIEEE 802.1q VLAN Audio/Visual Bridge Types (AVBTP).  In this\nconfiguration two queues are available:  One for normal traffic\nand one dedicated to the AVBTP traffic.");
        }

        if (Lpc54EthMultiqueue.Value)
        {
            Lpc54EthBurstlen = this.Config<int>("LPC54_ETH_BURSTLEN")
                .Prompt("DMA Tx burst length")
                .Default(1)
                .Range(static () => RuleValue.From("1"), static () => RuleValue.From("256"))
                .Help("Transmit programmable burst length.  These bits indicate the maximum\nnumber of beats to be transferred in one DMA data transfer. This is\nthe maximum value that is used in a single block read or write. The\nDMA always attempts to burst as specified in PBL each time it starts\na burst transfer on the application bus. You can program PBL with\nany of the following values: 1, 2, 4, 8, 16, 32, 64, 128, or 256.\nAny other value results in undefined behavior.");

            Lpc54EthTxrr = this.Config<bool>("LPC54_ETH_TXRR")
                .Prompt("Tx round robin")
                .Default(true)
                .Help("Selects round-robin Tx scheduling.  The alternative is strict\npriority scheduling.");

            Lpc54EthRxrr = this.Config<bool>("LPC54_ETH_RXRR")
                .Prompt("Rx round robin")
                .Default(true)
                .Help("Selects round-robin Rx scheduling.  The alternative is strict\npriority scheduling.");

            Lpc54EthDynamicmap = this.Config<bool>("LPC54_ETH_DYNAMICMAP")
                .Prompt("Dynamic Rx queue mapping")
                .Default(false)
                .Help("If selected, the received frame in in Rx Qn, n=0..1, maps to the DMA\nchannel m, m=0..1 related with the same MAC.  Otherwise, static\nmapping is used:  The received fame in Rx Qn, n=0..1 maps directly\nto DMA channel n.");

            Lpc54EthRxq0weight = this.Config<int>("LPC54_ETH_RXQ0WEIGHT")
                .Prompt("Rx queue 0 weight")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("7"));

            Lpc54EthRxq1weight = this.Config<int>("LPC54_ETH_RXQ1WEIGHT")
                .Prompt("Rx queue 1 weight")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("7"));

            Lpc54EthTxq0weight = this.Config<int>("LPC54_ETH_TXQ0WEIGHT")
                .Prompt("Tx queue 0 weight")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("2097151"));

            Lpc54EthTxq1weight = this.Config<int>("LPC54_ETH_TXQ1WEIGHT")
                .Prompt("Tx queue 1 weight")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("2097151"));
        }

        Lpc54EthTxStrfwd = this.Config<bool>("LPC54_ETH_TX_STRFWD")
            .Prompt("Tx store and forward")
            .Default(false)
            .Help("Transmission starts when a full packet resides in the MTL Tx Queue.\nThis disables the default Tx threshold controls.");

        Lpc54EthRxStrfwd = this.Config<bool>("LPC54_ETH_RX_STRFWD")
            .Prompt("Rx store and forward")
            .Default(false)
            .Help("Read packets from the Rx Queue only after the complete packet has\nbeen written to it. By default, the Rx Queue operates in the\nthreshold (cut-through) mode.");

        Lpc54EthRxPromiscuous = this.Config<bool>("LPC54_ETH_RX_PROMISCUOUS")
            .Prompt("Enable Rx promiscuous mode")
            .Default(false)
            .Help("If selected, the address filter module accepts all incoming frames\nregardless of its destination or source address.");

        Lpc54EthRxBroadcast = this.Config<bool>("LPC54_ETH_RX_BROADCAST")
            .Prompt("Enable Rx broadcast")
            .Default(true)
            .Help("If selected, all received frames with a broadcast destination\naddress are accepted.");

        Lpc54EthRxAllmulticast = this.Config<bool>("LPC54_ETH_RX_ALLMULTICAST")
            .Prompt("Accept all multicast packets")
            .Default(static () => Symbols.NetBroadcast.Value)
            .Help("If selected, all received frames with a multicast destination\naddress (first bit in the destination address field is '1') are\naccepted.\n\nThis feature will will be selected automatically if ICMPv6 or\nIGMP are enabled.  Unlike other Ethernet hardware, the LPC54xx\ndoes not seem to support explicit Multicast address filtering\nas needed for ICMPv6 and for IGMP.  In these cases, I am simpl\naccepting all multicast packets.");

        Lpc54EthFlowcontrol = this.Config<bool>("LPC54_ETH_FLOWCONTROL")
            .Prompt("Enable flow control")
            .Default(false)
            .Help("Enable TX and RX flow control.");

        if (Lpc54EthFlowcontrol.Value)
        {
            Lpc54EthTxPausetime = this.Config<int>("LPC54_ETH_TX_PAUSETIME")
                .Prompt("Tx pause time")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("65535"))
                .Help("Value to be used in the pause time field in the transmit control\nframe.");
        }

        Lpc54Eth8023as2k = this.Config<bool>("LPC54_ETH_8023AS2K")
            .Prompt("Enable 8023as support for 2K packets")
            .Default(false);

        Lpc54EthNrxdesc0 = this.Config<int>("LPC54_ETH_NRXDESC0")
            .Prompt("Number of Rx DMA descriptors (ch0)")
            .Default(8)
            .Range(static () => RuleValue.From("4"), static () => RuleValue.From("1024"))
            .Help("The number of Rx DMA descriptors to configure for Rx Channel 0.  The\nminimum is 4; the upper limit is 1024.\n\nNOTE:  Each Rx descriptor will require a receive buffer at the size\nof the configured MTU.");

        if (Lpc54EthMultiqueue.Value)
        {
            Lpc54EthNrxdesc1 = this.Config<int>("LPC54_ETH_NRXDESC1")
                .Prompt("Number of Rx DMA descriptors (ch1)")
                .Default(8)
                .Range(static () => RuleValue.From("4"), static () => RuleValue.From("1024"))
                .Help("The number of Rx DMA descriptors to configure for Rx Channel 1.  The\nminimum is 4; the upper limit is 1024.\n\nNOTE:  Each Rx descriptor will require a receive buffer at the size\nof the configured MTU.");
        }

        Lpc54EthNtxdesc0 = this.Config<int>("LPC54_ETH_NTXDESC0")
            .Prompt("Number of Tx DMA descriptors (ch0)")
            .Default(8)
            .Range(static () => RuleValue.From("4"), static () => RuleValue.From("1024"))
            .Help("The number of Tx DMA descriptors to configure for Rx Channel 0.  The\nminimum is 4; the upper limit is 1024.\n\nNOTE:  Each Rx descriptor will require a transmit buffer at the size\nof the configured MTU.");

        if (Lpc54EthMultiqueue.Value)
        {
            Lpc54EthNtxdesc1 = this.Config<int>("LPC54_ETH_NTXDESC1")
                .Prompt("Number of Tx DMA descriptors (ch1)")
                .Default(8)
                .Range(static () => RuleValue.From("4"), static () => RuleValue.From("1024"))
                .Help("The number of Tx DMA descriptors to configure for Rx Channel 1.  The\nminimum is 4; the upper limit is 1024.\n\nNOTE:  Each Rx descriptor will require a transmit buffer at the size\nof the configured MTU.");
        }

        if (Symbols.DebugNetInfo.Value)
        {
            Lpc54EthRegdebug = this.Config<bool>("LPC54_ETH_REGDEBUG")
                .Prompt("Register level debug")
                .Default(false)
                .Help("Output detailed register-level Ethernet debug information.");
        }
    }
}

internal sealed class Lpc54xxSdMmcConfigurationMenu : Menu
{
    public Config<bool> Lpc54SdmmcPwrctrl { get; private set; } = null!;
    public Config<bool> Lpc54SdmmcDma { get; private set; } = null!;
    public Config<bool> Lpc54SdmmcRegdebug { get; private set; } = null!;

    internal Lpc54xxSdMmcConfigurationMenu() : base("SD/MMC Configuration")
    {
        Lpc54SdmmcPwrctrl = this.Config<bool>("LPC54_SDMMC_PWRCTRL")
            .Prompt("Power-enable pin")
            .Default(false)
            .Help("Select if the board supports a power-enable pin that must be selected\nto provide power to the SD card.");

        Lpc54SdmmcDma = this.Config<bool>("LPC54_SDMMC_DMA")
            .Prompt("Support DMA data transfers")
            .Default(true)
            .Help("Support DMA data transfers.");
        if (Symbols.Lpc54SdmmcDma.Value)
        {
            Symbols.SdioDma.Value = true;
        }

        if (Symbols.DebugMemcardInfo.Value)
        {
            Lpc54SdmmcRegdebug = this.Config<bool>("LPC54_SDMMC_REGDEBUG")
                .Prompt("Register level debug")
                .Default(false)
                .Help("Output detailed register-level SD/MMC debug information.");
        }
    }
}

internal sealed class Lpc54xxLcdConfigurationMenu : Menu
{
    public enum BitsPerPixel { Bpp1, Bpp2, Bpp4, Bpp8, Bpp12444, Bpp16, Bpp16565, Bpp24 }
    public Config<Hex> Lpc54LcdVrambase { get; private set; } = null!;
    public Config<bool> Lpc54LcdUseClkin { get; private set; } = null!;
    public Config<int> Lpc54LcdClkinFrequency { get; private set; } = null!;
    public Config<int> Lpc54LcdRefreshFreq { get; private set; } = null!;
    public Config<bool> Lpc54LcdBacklight { get; private set; } = null!;
    public Config<bool> Lpc54LcdTftpanel { get; private set; } = null!;
    public Config<bool> Lpc54LcdMonochrome { get; private set; } = null!;
    public Choice<BitsPerPixel> SelectedBitsPerPixel { get; private set; } = null!;
    public Config<bool> Lpc54LcdBgr { get; private set; } = null!;
    public Config<Hex> Lpc54LcdBackcolor { get; private set; } = null!;
    public Config<int> Lpc54LcdHwidth { get; private set; } = null!;
    public Config<int> Lpc54LcdHpulse { get; private set; } = null!;
    public Config<int> Lpc54LcdHfrontporch { get; private set; } = null!;
    public Config<int> Lpc54LcdHbackporch { get; private set; } = null!;
    public Config<int> Lpc54LcdVheight { get; private set; } = null!;
    public Config<int> Lpc54LcdVpulse { get; private set; } = null!;
    public Config<int> Lpc54LcdVfrontporch { get; private set; } = null!;
    public Config<int> Lpc54LcdVbackporch { get; private set; } = null!;

    internal Lpc54xxLcdConfigurationMenu() : base("LCD Configuration")
    {
        Lpc54LcdVrambase = this.Config<Hex>("LPC54_LCD_VRAMBASE")
            .Prompt("Video RAM base address")
            .Default(static () => RuleValue.From("0xa0010000"))
            .Help("Base address of the video RAM frame buffer.  The default is\n(LPC54_EXTDRAM_CS0 + 0x00010000)");

        Lpc54LcdUseClkin = this.Config<bool>("LPC54_LCD_USE_CLKIN")
            .Prompt("Use optional input clock")
            .Default(false);

        if (Lpc54LcdUseClkin.Value)
        {
            Lpc54LcdClkinFrequency = this.Config<int>("LPC54_LCD_CLKIN_FREQUENCY")
                .Prompt("Input clock frequency")
                .Default(0);
        }

        Lpc54LcdRefreshFreq = this.Config<int>("LPC54_LCD_REFRESH_FREQ")
            .Prompt("LCD refresh rate (Hz)")
            .Default(50)
            .Help("LCD refresh rate (Hz)");

        Lpc54LcdBacklight = this.Config<bool>("LPC54_LCD_BACKLIGHT")
            .Prompt("Enable backlight")
            .Default(true)
            .Help("Enable backlight support.  If LPC54_LCD_BACKLIGHT is selected, then\nthe board-specific logic must provide this lpc54_backlight()\ninterface so that the LCD driver can turn the backlight on and off\nas necessary.  You should select this option and implement\nlpc54_backlight() if your board provides GPIO control over the\nbacklight.  This interface provides only ON/OFF control of the\nbacklight.  If you want finer control over the backlight level (for\nexample, using PWM), then this interface would need to be extended.");

        Lpc54LcdTftpanel = this.Config<bool>("LPC54_LCD_TFTPANEL")
            .Prompt("TFT Panel")
            .Default(true)
            .Help("TFT Panel vs. STN display.  STN display panels require algorithmic\npixel pattern generation to provide pseudo gray scaling on\nmonochrome displays, or color creation on color displays.  TFT\ndisplay panels require the digital color value of each pixel to be\napplied to the display data inputs.");

        if (!Lpc54LcdTftpanel.Value)
        {
            Lpc54LcdMonochrome = this.Config<bool>("LPC54_LCD_MONOCHROME")
                .Prompt("Monochrome LCD")
                .Default(false)
                .Help("STN LCD monochrome/color selection.  Selects monochrome LCD.  This\nselection has no meaning for a TFT panel.");
        }

        SelectedBitsPerPixel = this.Choice<BitsPerPixel>(choice =>
        {
            choice.Prompt("Bits per pixel");
            choice.Default(BitsPerPixel.Bpp24, when: () => Lpc54LcdTftpanel.Value);
            choice.Default(BitsPerPixel.Bpp16565, when: () => !Lpc54LcdTftpanel.Value);

            if (Lpc54LcdMonochrome.Value)
            {
                choice.Option(BitsPerPixel.Bpp1, "LPC54_LCD_BPP1", "1 BPP");
            }

            if (Lpc54LcdMonochrome.Value)
            {
                choice.Option(BitsPerPixel.Bpp2, "LPC54_LCD_BPP2", "2 BPP");
            }

            if (Lpc54LcdMonochrome.Value)
            {
                choice.Option(BitsPerPixel.Bpp4, "LPC54_LCD_BPP4", "4 BPP");
            }

            if (Lpc54LcdMonochrome.Value)
            {
                choice.Option(BitsPerPixel.Bpp8, "LPC54_LCD_BPP8", "8 BPP");
            }

            if (!Lpc54LcdMonochrome.Value)
            {
                choice.Option(BitsPerPixel.Bpp12444, "LPC54_LCD_BPP12_444", "12 bpp, 4:4:4 mode");
            }

            if (Lpc54LcdMonochrome.Value)
            {
                choice.Option(BitsPerPixel.Bpp16, "LPC54_LCD_BPP16", "16 BPP");
            }

            if (!Lpc54LcdMonochrome.Value)
            {
                choice.Option(BitsPerPixel.Bpp16565, "LPC54_LCD_BPP16_565", "16 BPP, 5:6:5 mode");
            }

            if (Lpc54LcdTftpanel.Value)
            {
                choice.Option(BitsPerPixel.Bpp24, "LPC54_LCD_BPP24", "24 BPP, 8:8:8 mode");
            }
        });

        if (!Lpc54LcdMonochrome.Value)
        {
            Lpc54LcdBgr = this.Config<bool>("LPC54_LCD_BGR")
                .Prompt("Blue-Green-Red color order")
                .Default(false)
                .Help("This option selects BGR color order vs. default RGB");
        }

        Lpc54LcdBackcolor = this.Config<Hex>("LPC54_LCD_BACKCOLOR")
            .Prompt("Initial background color")
            .Default(static () => RuleValue.From("0x0"))
            .Help("Initial background color");

        Lpc54LcdHwidth = this.Config<int>("LPC54_LCD_HWIDTH")
            .Prompt("Display width (pixels)")
            .Default(480)
            .Help("Horizontal width the display in pixels");

        Lpc54LcdHpulse = this.Config<int>("LPC54_LCD_HPULSE")
            .Prompt("Horizontal pulse")
            .Default(2);

        Lpc54LcdHfrontporch = this.Config<int>("LPC54_LCD_HFRONTPORCH")
            .Prompt("Horizontal front porch")
            .Default(5);

        Lpc54LcdHbackporch = this.Config<int>("LPC54_LCD_HBACKPORCH")
            .Prompt("Horizontal back porch")
            .Default(40);

        Lpc54LcdVheight = this.Config<int>("LPC54_LCD_VHEIGHT")
            .Prompt("Display height (rows)")
            .Default(272)
            .Help("Vertical height of the display in rows");

        Lpc54LcdVpulse = this.Config<int>("LPC54_LCD_VPULSE")
            .Prompt("Vertical pulse")
            .Default(2);

        Lpc54LcdVfrontporch = this.Config<int>("LPC54_LCD_VFRONTPORCH")
            .Prompt("Vertical front porch")
            .Default(8);

        Lpc54LcdVbackporch = this.Config<int>("LPC54_LCD_VBACKPORCH")
            .Prompt("Vertical back porch")
            .Default(8);
    }
}

internal sealed class Lpc54xxFlexcommPeripheralsMenu : Menu
{
    public Config<bool> Lpc54I2c0Master { get; private set; } = null!;
    public Config<bool> Lpc54I2c1Master { get; private set; } = null!;
    public Config<bool> Lpc54I2c2Master { get; private set; } = null!;
    public Config<bool> Lpc54I2c3Master { get; private set; } = null!;
    public Config<bool> Lpc54I2c4Master { get; private set; } = null!;
    public Config<bool> Lpc54I2c5Master { get; private set; } = null!;
    public Config<bool> Lpc54I2c6Master { get; private set; } = null!;
    public Config<bool> Lpc54I2c7Master { get; private set; } = null!;
    public Config<bool> Lpc54I2c8Master { get; private set; } = null!;
    public Config<bool> Lpc54I2c9Master { get; private set; } = null!;
    public Config<bool> Lpc54Spi0Master { get; private set; } = null!;
    public Config<bool> Lpc54Spi1Master { get; private set; } = null!;
    public Config<bool> Lpc54Spi2Master { get; private set; } = null!;
    public Config<bool> Lpc54Spi3Master { get; private set; } = null!;
    public Config<bool> Lpc54Spi4Master { get; private set; } = null!;
    public Config<bool> Lpc54Spi5Master { get; private set; } = null!;
    public Config<bool> Lpc54Spi6Master { get; private set; } = null!;
    public Config<bool> Lpc54Spi7Master { get; private set; } = null!;
    public Config<bool> Lpc54Spi8Master { get; private set; } = null!;
    public Config<bool> Lpc54Spi9Master { get; private set; } = null!;
    public Config<bool> Lpc54Usart0 { get; private set; } = null!;
    public Config<bool> Lpc54Usart1 { get; private set; } = null!;
    public Config<bool> Lpc54Usart2 { get; private set; } = null!;
    public Config<bool> Lpc54Usart3 { get; private set; } = null!;
    public Config<bool> Lpc54Usart4 { get; private set; } = null!;
    public Config<bool> Lpc54Usart5 { get; private set; } = null!;
    public Config<bool> Lpc54Usart6 { get; private set; } = null!;
    public Config<bool> Lpc54Usart7 { get; private set; } = null!;
    public Config<bool> Lpc54Usart8 { get; private set; } = null!;
    public Config<bool> Lpc54Usart9 { get; private set; } = null!;

    internal Lpc54xxFlexcommPeripheralsMenu() : base("Flexcomm Peripherals")
    {
        Lpc54I2c0Master = this.Config<bool>("LPC54_I2C0_MASTER")
            .Prompt("I2C0 Master")
            .Default(false);
        if (Symbols.Lpc54I2c0Master.Value)
        {
            Symbols.Lpc54Flexcomm0.Value = true;
            Symbols.Lpc54HaveI2cMaster.Value = true;
        }

        Lpc54I2c1Master = this.Config<bool>("LPC54_I2C1_MASTER")
            .Prompt("I2C1 Master")
            .Default(false);
        if (Symbols.Lpc54I2c1Master.Value)
        {
            Symbols.Lpc54Flexcomm1.Value = true;
            Symbols.Lpc54HaveI2cMaster.Value = true;
        }

        Lpc54I2c2Master = this.Config<bool>("LPC54_I2C2_MASTER")
            .Prompt("I2C2 Master")
            .Default(false);
        if (Symbols.Lpc54I2c2Master.Value)
        {
            Symbols.Lpc54Flexcomm2.Value = true;
            Symbols.Lpc54HaveI2cMaster.Value = true;
        }

        Lpc54I2c3Master = this.Config<bool>("LPC54_I2C3_MASTER")
            .Prompt("I2C3 Master")
            .Default(false);
        if (Symbols.Lpc54I2c3Master.Value)
        {
            Symbols.Lpc54Flexcomm3.Value = true;
            Symbols.Lpc54HaveI2cMaster.Value = true;
        }

        Lpc54I2c4Master = this.Config<bool>("LPC54_I2C4_MASTER")
            .Prompt("I2C4 Master")
            .Default(false);
        if (Symbols.Lpc54I2c4Master.Value)
        {
            Symbols.Lpc54Flexcomm4.Value = true;
            Symbols.Lpc54HaveI2cMaster.Value = true;
        }

        Lpc54I2c5Master = this.Config<bool>("LPC54_I2C5_MASTER")
            .Prompt("I2C5 Master")
            .Default(false);
        if (Symbols.Lpc54I2c5Master.Value)
        {
            Symbols.Lpc54Flexcomm5.Value = true;
            Symbols.Lpc54HaveI2cMaster.Value = true;
        }

        Lpc54I2c6Master = this.Config<bool>("LPC54_I2C6_MASTER")
            .Prompt("I2C6 Master")
            .Default(false);
        if (Symbols.Lpc54I2c6Master.Value)
        {
            Symbols.Lpc54Flexcomm6.Value = true;
            Symbols.Lpc54HaveI2cMaster.Value = true;
        }

        Lpc54I2c7Master = this.Config<bool>("LPC54_I2C7_MASTER")
            .Prompt("I2C7 Master")
            .Default(false);
        if (Symbols.Lpc54I2c7Master.Value)
        {
            Symbols.Lpc54Flexcomm7.Value = true;
            Symbols.Lpc54HaveI2cMaster.Value = true;
        }

        Lpc54I2c8Master = this.Config<bool>("LPC54_I2C8_MASTER")
            .Prompt("I2C8 Master")
            .Default(false);
        if (Symbols.Lpc54I2c8Master.Value)
        {
            Symbols.Lpc54Flexcomm8.Value = true;
            Symbols.Lpc54HaveI2cMaster.Value = true;
        }

        Lpc54I2c9Master = this.Config<bool>("LPC54_I2C9_MASTER")
            .Prompt("I2C9 Master")
            .Default(false);
        if (Symbols.Lpc54I2c9Master.Value)
        {
            Symbols.Lpc54Flexcomm9.Value = true;
            Symbols.Lpc54HaveI2cMaster.Value = true;
        }

        if (!Lpc54I2c0Master.Value && Symbols.Experimental.Value)
        {
            Lpc54Spi0Master = this.Config<bool>("LPC54_SPI0_MASTER")
                .Prompt("SPI0 Master")
                .Default(false);
            if (Symbols.Lpc54Spi0Master.Value)
            {
                Symbols.Lpc54Flexcomm0.Value = true;
                Symbols.Lpc54HaveSpiMaster.Value = true;
            }
        }

        if (!Lpc54I2c1Master.Value && Symbols.Experimental.Value)
        {
            Lpc54Spi1Master = this.Config<bool>("LPC54_SPI1_MASTER")
                .Prompt("SPI1 Master")
                .Default(false);
            if (Symbols.Lpc54Spi1Master.Value)
            {
                Symbols.Lpc54Flexcomm1.Value = true;
                Symbols.Lpc54HaveSpiMaster.Value = true;
            }
        }

        if (!Lpc54I2c2Master.Value && Symbols.Experimental.Value)
        {
            Lpc54Spi2Master = this.Config<bool>("LPC54_SPI2_MASTER")
                .Prompt("SPI2 Master")
                .Default(false);
            if (Symbols.Lpc54Spi2Master.Value)
            {
                Symbols.Lpc54Flexcomm2.Value = true;
                Symbols.Lpc54HaveSpiMaster.Value = true;
            }
        }

        if (!Lpc54I2c3Master.Value && Symbols.Experimental.Value)
        {
            Lpc54Spi3Master = this.Config<bool>("LPC54_SPI3_MASTER")
                .Prompt("SPI3 Master")
                .Default(false);
            if (Symbols.Lpc54Spi3Master.Value)
            {
                Symbols.Lpc54Flexcomm3.Value = true;
                Symbols.Lpc54HaveSpiMaster.Value = true;
            }
        }

        if (!Lpc54I2c4Master.Value && Symbols.Experimental.Value)
        {
            Lpc54Spi4Master = this.Config<bool>("LPC54_SPI4_MASTER")
                .Prompt("SPI4 Master")
                .Default(false);
            if (Symbols.Lpc54Spi4Master.Value)
            {
                Symbols.Lpc54Flexcomm4.Value = true;
                Symbols.Lpc54HaveSpiMaster.Value = true;
            }
        }

        if (!Lpc54I2c5Master.Value && Symbols.Experimental.Value)
        {
            Lpc54Spi5Master = this.Config<bool>("LPC54_SPI5_MASTER")
                .Prompt("SPI5 Master")
                .Default(false);
            if (Symbols.Lpc54Spi5Master.Value)
            {
                Symbols.Lpc54Flexcomm5.Value = true;
                Symbols.Lpc54HaveSpiMaster.Value = true;
            }
        }

        if (!Lpc54I2c6Master.Value && Symbols.Experimental.Value)
        {
            Lpc54Spi6Master = this.Config<bool>("LPC54_SPI6_MASTER")
                .Prompt("SPI6 Master")
                .Default(false);
            if (Symbols.Lpc54Spi6Master.Value)
            {
                Symbols.Lpc54Flexcomm6.Value = true;
                Symbols.Lpc54HaveSpiMaster.Value = true;
            }
        }

        if (!Lpc54I2c7Master.Value && Symbols.Experimental.Value)
        {
            Lpc54Spi7Master = this.Config<bool>("LPC54_SPI7_MASTER")
                .Prompt("SPI7 Master")
                .Default(false);
            if (Symbols.Lpc54Spi7Master.Value)
            {
                Symbols.Lpc54Flexcomm7.Value = true;
                Symbols.Lpc54HaveSpiMaster.Value = true;
            }
        }

        if (!Lpc54I2c8Master.Value && Symbols.Experimental.Value)
        {
            Lpc54Spi8Master = this.Config<bool>("LPC54_SPI8_MASTER")
                .Prompt("SPI8 Master")
                .Default(false);
            if (Symbols.Lpc54Spi8Master.Value)
            {
                Symbols.Lpc54Flexcomm8.Value = true;
                Symbols.Lpc54HaveSpiMaster.Value = true;
            }
        }

        if (!Lpc54I2c9Master.Value && Symbols.Experimental.Value)
        {
            Lpc54Spi9Master = this.Config<bool>("LPC54_SPI9_MASTER")
                .Prompt("SPI9 Master")
                .Default(false);
            if (Symbols.Lpc54Spi9Master.Value)
            {
                Symbols.Lpc54Flexcomm9.Value = true;
                Symbols.Lpc54HaveSpiMaster.Value = true;
            }
        }

        if (!Lpc54I2c0Master.Value && !Lpc54Spi0Master.Value)
        {
            Lpc54Usart0 = this.Config<bool>("LPC54_USART0")
                .Prompt("USART0")
                .Default(false);
            if (Symbols.Lpc54Usart0.Value)
            {
                Symbols.Lpc54Flexcomm0.Value = true;
                Symbols.Usart0Serialdriver.Value = true;
                Symbols.Lpc54HaveUsart.Value = true;
            }
        }

        if (!Lpc54I2c1Master.Value && !Lpc54Spi1Master.Value)
        {
            Lpc54Usart1 = this.Config<bool>("LPC54_USART1")
                .Prompt("USART1")
                .Default(false);
            if (Symbols.Lpc54Usart1.Value)
            {
                Symbols.Lpc54Flexcomm1.Value = true;
                Symbols.Usart1Serialdriver.Value = true;
                Symbols.Lpc54HaveUsart.Value = true;
            }
        }

        if (!Lpc54I2c2Master.Value && !Lpc54Spi2Master.Value)
        {
            Lpc54Usart2 = this.Config<bool>("LPC54_USART2")
                .Prompt("USART2")
                .Default(false);
            if (Symbols.Lpc54Usart2.Value)
            {
                Symbols.Lpc54Flexcomm2.Value = true;
                Symbols.Usart2Serialdriver.Value = true;
                Symbols.Lpc54HaveUsart.Value = true;
            }
        }

        if (!Lpc54I2c3Master.Value && !Lpc54Spi3Master.Value)
        {
            Lpc54Usart3 = this.Config<bool>("LPC54_USART3")
                .Prompt("USART3")
                .Default(false);
            if (Symbols.Lpc54Usart3.Value)
            {
                Symbols.Lpc54Flexcomm3.Value = true;
                Symbols.Usart3Serialdriver.Value = true;
                Symbols.Lpc54HaveUsart.Value = true;
            }
        }

        if (!Lpc54I2c4Master.Value && !Lpc54Spi4Master.Value)
        {
            Lpc54Usart4 = this.Config<bool>("LPC54_USART4")
                .Prompt("USART4")
                .Default(false);
            if (Symbols.Lpc54Usart4.Value)
            {
                Symbols.Lpc54Flexcomm4.Value = true;
                Symbols.Usart4Serialdriver.Value = true;
                Symbols.Lpc54HaveUsart.Value = true;
            }
        }

        if (!Lpc54I2c5Master.Value && !Lpc54Spi5Master.Value)
        {
            Lpc54Usart5 = this.Config<bool>("LPC54_USART5")
                .Prompt("USART5")
                .Default(false);
            if (Symbols.Lpc54Usart5.Value)
            {
                Symbols.Lpc54Flexcomm5.Value = true;
                Symbols.Usart5Serialdriver.Value = true;
                Symbols.Lpc54HaveUsart.Value = true;
            }
        }

        if (!Lpc54I2c6Master.Value && !Lpc54Spi6Master.Value)
        {
            Lpc54Usart6 = this.Config<bool>("LPC54_USART6")
                .Prompt("USART6")
                .Default(false);
            if (Symbols.Lpc54Usart6.Value)
            {
                Symbols.Lpc54Flexcomm6.Value = true;
                Symbols.Usart6Serialdriver.Value = true;
                Symbols.Lpc54HaveUsart.Value = true;
            }
        }

        if (!Lpc54I2c7Master.Value && !Lpc54Spi7Master.Value)
        {
            Lpc54Usart7 = this.Config<bool>("LPC54_USART7")
                .Prompt("USART7")
                .Default(false);
            if (Symbols.Lpc54Usart7.Value)
            {
                Symbols.Lpc54Flexcomm7.Value = true;
                Symbols.Usart7Serialdriver.Value = true;
                Symbols.Lpc54HaveUsart.Value = true;
            }
        }

        if (!Lpc54I2c8Master.Value && !Lpc54Spi8Master.Value)
        {
            Lpc54Usart8 = this.Config<bool>("LPC54_USART8")
                .Prompt("USART8")
                .Default(false);
            if (Symbols.Lpc54Usart8.Value)
            {
                Symbols.Lpc54Flexcomm8.Value = true;
                Symbols.Usart8Serialdriver.Value = true;
                Symbols.Lpc54HaveUsart.Value = true;
            }
        }

        if (!Lpc54I2c9Master.Value && !Lpc54Spi9Master.Value)
        {
            Lpc54Usart9 = this.Config<bool>("LPC54_USART9")
                .Prompt("USART9")
                .Default(false);
            if (Symbols.Lpc54Usart9.Value)
            {
                Symbols.Lpc54Flexcomm9.Value = true;
                Symbols.Usart9Serialdriver.Value = true;
                Symbols.Lpc54HaveUsart.Value = true;
            }
        }
    }
}
