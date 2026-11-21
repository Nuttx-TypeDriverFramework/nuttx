using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Arch.Arm.Src.Lpc31xx;

internal sealed class Lpc31xxMenu : Menu
{
    public enum Lpc31ChipSelection { Lpc3130, Lpc3131, Lpc3152, Lpc3154 }
    public Choice<Lpc31ChipSelection> SelectedLpc31ChipSelection { get; private set; } = null!;
    public Config<int> Lpc31Sdramhclk { get; private set; } = null!;
    public Lpc31xxLPC31xxPeripheralSupportMenu LPC31xxPeripheralSupport { get; private set; } = null!;
    public Lpc31xxExternalMemoryConfigurationMenu ExternalMemoryConfiguration { get; private set; } = null!;
    public Lpc31xxLPC31xxUartConfigurationMenu LPC31xxUartConfiguration { get; private set; } = null!;
    public Lpc31xxUsbDeviceControllerDriverDcdOptionsMenu UsbDeviceControllerDriverDcdOptions { get; private set; } = null!;
    public Lpc31xxUsbHostControllerDriverHcdOptionsMenu UsbHostControllerDriverHcdOptions { get; private set; } = null!;
    public Lpc31xxSpiDeviceDriverOptionsMenu SpiDeviceDriverOptions { get; private set; } = null!;

    internal Lpc31xxMenu()
    {
        this.Comment("LPC31xx Configuration Options");

        if (Symbols.ArchChipLpc31xx.Value)
        {
            SelectedLpc31ChipSelection = this.Choice<Lpc31ChipSelection>(choice =>
            {
                choice.Prompt("LPC31 Chip Selection");
                choice.Default(Lpc31ChipSelection.Lpc3131);

                choice.Option(Lpc31ChipSelection.Lpc3130, "ARCH_CHIP_LPC3130", "LPC3130");
                if (choice.Is(Lpc31ChipSelection.Lpc3130))
                {
                    Symbols.Lpc31HaveExtnand.Value = true;
                    Symbols.Lpc31HaveExtsram0.Value = true;
                    Symbols.Lpc31HaveExtsram1.Value = true;
                    Symbols.Lpc31HaveExtdram.Value = true;
                }

                choice.Option(Lpc31ChipSelection.Lpc3131, "ARCH_CHIP_LPC3131", "LPC3131");
                if (choice.Is(Lpc31ChipSelection.Lpc3131))
                {
                    Symbols.Lpc31HaveExtnand.Value = true;
                    Symbols.Lpc31HaveExtsram0.Value = true;
                    Symbols.Lpc31HaveExtsram1.Value = true;
                    Symbols.Lpc31HaveExtdram.Value = true;
                }

                choice.Option(Lpc31ChipSelection.Lpc3152, "ARCH_CHIP_LPC3152", "LPC3152");
                if (choice.Is(Lpc31ChipSelection.Lpc3152))
                {
                    Symbols.Lpc31HaveExtnand.Value = true;
                    Symbols.Lpc31HaveExtsram0.Value = true;
                    Symbols.Lpc31HaveExtsram1.Value = true;
                    Symbols.Lpc31HaveExtdram.Value = true;
                }

                choice.Option(Lpc31ChipSelection.Lpc3154, "ARCH_CHIP_LPC3154", "LPC3154");
                if (choice.Is(Lpc31ChipSelection.Lpc3154))
                {
                    Symbols.Lpc31HaveExtnand.Value = true;
                    Symbols.Lpc31HaveExtsram0.Value = true;
                    Symbols.Lpc31HaveExtsram1.Value = true;
                    Symbols.Lpc31HaveExtdram.Value = true;
                }
            });
        }

        if (Symbols.Lpc31Extsdram.Raw)
        {
            Lpc31Sdramhclk = this.Config<int>("LPC31_SDRAMHCLK")
                .Prompt("External SDRAM HCLK")
                .Help("The SDRAM HCLK may be specified here (if not, it will be calculated).");
        }

        LPC31xxPeripheralSupport = this.Add(new Lpc31xxLPC31xxPeripheralSupportMenu());

        ExternalMemoryConfiguration = this.Add(new Lpc31xxExternalMemoryConfigurationMenu());

        if (Symbols.Lpc31Uart.Value)
        {
            LPC31xxUartConfiguration = this.Add(new Lpc31xxLPC31xxUartConfigurationMenu());
        }

        if (Symbols.Lpc31Usbotg.Value && Symbols.Usbdev.Value)
        {
            UsbDeviceControllerDriverDcdOptions = this.Add(new Lpc31xxUsbDeviceControllerDriverDcdOptionsMenu());
        }

        if (Symbols.Lpc31Usbotg.Value && Symbols.Usbhost.Value)
        {
            UsbHostControllerDriverHcdOptions = this.Add(new Lpc31xxUsbHostControllerDriverHcdOptionsMenu());
        }

        SpiDeviceDriverOptions = this.Add(new Lpc31xxSpiDeviceDriverOptionsMenu());
    }
}

internal sealed class Lpc31xxLPC31xxPeripheralSupportMenu : Menu
{
    public Config<bool> Lpc31Uart { get; private set; } = null!;
    public Config<bool> Lpc31Spi { get; private set; } = null!;
    public Config<bool> Lpc31Usbotg { get; private set; } = null!;
    public Config<bool> Lpc31Mci { get; private set; } = null!;

    internal Lpc31xxLPC31xxPeripheralSupportMenu() : base("LPC31xx Peripheral Support")
    {
        Lpc31Uart = this.Config<bool>("LPC31_UART")
            .Prompt("UART")
            .Default(false);
        if (Symbols.Lpc31Uart.Value)
        {
            Symbols.UartSerialdriver.Value = true;
        }

        Lpc31Spi = this.Config<bool>("LPC31_SPI")
            .Prompt("SPI")
            .Default(false);

        Lpc31Usbotg = this.Config<bool>("LPC31_USBOTG")
            .Prompt("USB OTG")
            .Default(false);
        if (Symbols.Lpc31Usbotg.Value)
        {
            if (Symbols.Usbhost.Value)
            {
                Symbols.UsbhostHaveAsynch.Value = true;
            }
        }

        Lpc31Mci = this.Config<bool>("LPC31_MCI")
            .Prompt("MCI")
            .Default(false);
        if (Symbols.Lpc31Mci.Value)
        {
            Symbols.ArchHaveSdio.Value = true;
        }
    }
}

internal sealed class Lpc31xxExternalMemoryConfigurationMenu : Menu
{
    public enum SdramWidthSelection { Value8bit, Value16bit, Value32bit }
    public Config<bool> Lpc31HaveExtnand { get; private set; } = null!;
    public Config<bool> Lpc31HaveExtdram { get; private set; } = null!;
    public Config<bool> Lpc31HaveExtsram0 { get; private set; } = null!;
    public Config<bool> Lpc31HaveExtsram1 { get; private set; } = null!;
    public Config<bool> Lpc31Extnand { get; private set; } = null!;
    public Config<int> Lpc31Extnandsize { get; private set; } = null!;
    public Config<bool> Lpc31Extdram { get; private set; } = null!;
    public Config<int> Lpc31Extdramsize { get; private set; } = null!;
    public Choice<SdramWidthSelection> SelectedSdramWidthSelection { get; private set; } = null!;
    public Config<bool> Lpc31Extdramheap { get; private set; } = null!;
    public Config<bool> Lpc31Extsram0 { get; private set; } = null!;
    public Config<int> Lpc31Extsram0size { get; private set; } = null!;
    public Config<bool> Lpc31Extsram0heap { get; private set; } = null!;
    public Config<bool> Lpc31Extsram1 { get; private set; } = null!;
    public Config<int> Lpc31Extsram1size { get; private set; } = null!;
    public Config<bool> Lpc31Extsram1heap { get; private set; } = null!;

    internal Lpc31xxExternalMemoryConfigurationMenu() : base("External Memory Configuration")
    {
        Lpc31HaveExtnand = this.Config<bool>("LPC31_HAVE_EXTNAND");

        Lpc31HaveExtdram = this.Config<bool>("LPC31_HAVE_EXTDRAM");

        Lpc31HaveExtsram0 = this.Config<bool>("LPC31_HAVE_EXTSRAM0");

        Lpc31HaveExtsram1 = this.Config<bool>("LPC31_HAVE_EXTSRAM1");

        if (Lpc31HaveExtnand.Value)
        {
            Lpc31Extnand = this.Config<bool>("LPC31_EXTNAND")
                .Prompt("Configure external NAND")
                .Default(false)
                .Help("Configure external NAND memory and, if applicable, map then external\nNAND into the memory map.");
        }

        if (Lpc31Extnand.Value)
        {
            Lpc31Extnandsize = this.Config<int>("LPC31_EXTNANDSIZE")
                .Prompt("External NAND size")
                .Default(0)
                .Help("Size of the external NAND in bytes.");
        }

        if (Lpc31HaveExtdram.Value)
        {
            Lpc31Extdram = this.Config<bool>("LPC31_EXTDRAM")
                .Prompt("Configure external DRAM")
                .Default(false)
                .Help("Configure external DRAM memory and, if applicable, map then external\nDRAM into the memory map.");
            if (Symbols.Lpc31Extdram.Value)
            {
                Symbols.ArchHaveSdram.Value = true;
            }
        }

        if (Lpc31Extdram.Value)
        {
            Lpc31Extdramsize = this.Config<int>("LPC31_EXTDRAMSIZE")
                .Prompt("External SDRAM size")
                .Default(0)
                .Help("Size of the external SDRAM in bytes.");

            SelectedSdramWidthSelection = this.Choice<SdramWidthSelection>(choice =>
            {
                choice.Prompt("SDRAM Width Selection");
                choice.Default(SdramWidthSelection.Value16bit);

                choice.Option(SdramWidthSelection.Value8bit, "LPC31_SDRAM_8BIT", "8-bit");

                choice.Option(SdramWidthSelection.Value16bit, "LPC31_SDRAM_16BIT", "16-bit");

                choice.Option(SdramWidthSelection.Value32bit, "LPC31_SDRAM_32BIT", "32-bit");
            });

            Lpc31Extdramheap = this.Config<bool>("LPC31_EXTDRAMHEAP")
                .Prompt("Add external SDRAM to the heap")
                .Default(true)
                .Help("Add the external SDRAM into the heap.");
        }

        if (Lpc31HaveExtsram0.Value)
        {
            Lpc31Extsram0 = this.Config<bool>("LPC31_EXTSRAM0")
                .Prompt("Configure external SRAM (Bank 0)")
                .Default(false)
                .Help("Configure external SRAM Bank 0 memory and, if applicable, map then\nexternal SRAM Bank 0 into the memory map.");
        }

        if (Lpc31Extsram0.Value)
        {
            Lpc31Extsram0size = this.Config<int>("LPC31_EXTSRAM0SIZE")
                .Prompt("External SRAM size")
                .Default(0)
                .Help("Size of the external SRAM Bank 0 in bytes.");

            Lpc31Extsram0heap = this.Config<bool>("LPC31_EXTSRAM0HEAP")
                .Prompt("Add external SRAM (Bank 0) to the heap")
                .Default(true)
                .Help("Add external SRAM Bank 0 into the heap.");
        }

        if (Lpc31HaveExtsram1.Value)
        {
            Lpc31Extsram1 = this.Config<bool>("LPC31_EXTSRAM1")
                .Prompt("Configure external SRAM (Bank 1)")
                .Default(false)
                .Help("Configure external SRAM Bank 1 memory and, if applicable, map then\nexternal SRAM Bank 1 into the memory map.");
        }

        if (Lpc31Extsram1.Value)
        {
            Lpc31Extsram1size = this.Config<int>("LPC31_EXTSRAM1SIZE")
                .Prompt("External SRAM1 size")
                .Default(0)
                .Help("Size of the external SRAM Bank 1 in bytes.");

            Lpc31Extsram1heap = this.Config<bool>("LPC31_EXTSRAM1HEAP")
                .Prompt("Add external SRAM (Bank 1) to the heap")
                .Default(true)
                .Help("Add external SRAM Bank 1 into the heap.");
        }
    }
}

internal sealed class Lpc31xxLPC31xxUartConfigurationMenu : Menu
{
    public Config<bool> Lpc31UartPrecalculated { get; private set; } = null!;
    public Config<int> Lpc31UartDivaddval { get; private set; } = null!;
    public Config<int> Lpc31UartDivisor { get; private set; } = null!;
    public Config<int> Lpc31UartMulval { get; private set; } = null!;

    internal Lpc31xxLPC31xxUartConfigurationMenu() : base("LPC31xx UART Configuration")
    {
        Lpc31UartPrecalculated = this.Config<bool>("LPC31_UART_PRECALCULATED")
            .Prompt("Use pre-calculated BAD configuration")
            .Default(false);

        if (Lpc31UartPrecalculated.Value)
        {
            Lpc31UartDivaddval = this.Config<int>("LPC31_UART_DIVADDVAL")
                .Prompt("BAUD pre-scaler divisor")
                .Help("BAUD pre-scaler divisor");

            Lpc31UartDivisor = this.Config<int>("LPC31_UART_DIVISOR")
                .Prompt("BAUD divisor")
                .Help("BAUD divisor");

            Lpc31UartMulval = this.Config<int>("LPC31_UART_MULVAL")
                .Prompt("BAUD multiplier")
                .Help("BAUD multiplier");
        }
    }
}

internal sealed class Lpc31xxUsbDeviceControllerDriverDcdOptionsMenu : Menu
{
    public Config<int> Lpc31UsbdevEp0Maxsize { get; private set; } = null!;
    public Config<bool> Lpc31UsbdevFrameInterrupt { get; private set; } = null!;
    public Config<bool> Lpc31UsbdevDma { get; private set; } = null!;
    public Config<bool> Lpc31UsbdevRegdebug { get; private set; } = null!;

    internal Lpc31xxUsbDeviceControllerDriverDcdOptionsMenu() : base("USB device controller driver (DCD) options")
    {
        Lpc31UsbdevEp0Maxsize = this.Config<int>("LPC31_USBDEV_EP0_MAXSIZE")
            .Prompt("EP0 Max packet size")
            .Default(64)
            .Help("Endpoint 0 maximum packet size.  Default: 64");

        Lpc31UsbdevFrameInterrupt = this.Config<bool>("LPC31_USBDEV_FRAME_INTERRUPT")
            .Prompt("USB frame interrupt")
            .Default(false)
            .Help("Handle USB Start-Of-Frame events.  Enable reading SOF from interrupt\nhandler vs. simply reading on demand. Probably a bad idea... Unless\nthere is some issue with sampling the SOF from hardware asynchronously.");

        Lpc31UsbdevDma = this.Config<bool>("LPC31_USBDEV_DMA")
            .Prompt("Enable USB device DMA")
            .Default(false)
            .Help("Enable lpc31xx-specific DMA support");

        if (Symbols.DebugUsbInfo.Value)
        {
            Lpc31UsbdevRegdebug = this.Config<bool>("LPC31_USBDEV_REGDEBUG")
                .Prompt("Register level debug")
                .Default(false)
                .Help("Output detailed register-level USB device debug information.  Requires\nalso CONFIG_DEBUG_USB_INFO.");
        }
    }
}

internal sealed class Lpc31xxUsbHostControllerDriverHcdOptionsMenu : Menu
{
    public Config<bool> Lpc31EhciSdis { get; private set; } = null!;
    public Config<int> Lpc31EhciNqhs { get; private set; } = null!;
    public Config<int> Lpc31EhciNqtds { get; private set; } = null!;
    public Config<int> Lpc31EhciBufsize { get; private set; } = null!;
    public Config<bool> Lpc31EhciPreallocate { get; private set; } = null!;
    public Config<bool> Lpc31EhciRegdebug { get; private set; } = null!;

    internal Lpc31xxUsbHostControllerDriverHcdOptionsMenu() : base("USB host controller driver (HCD) options")
    {
        Lpc31EhciSdis = this.Config<bool>("LPC31_EHCI_SDIS")
            .Prompt("Stream disable")
            .Default(false)
            .Help("Selecting this option ensures that overruns/underruns of the latency\nFIFO are eliminated for low bandwidth systems where the RX and TX\nbuffers are sufficient to contain the entire packet. Enabling stream\ndisable also has the effect of ensuring the TX latency is filled\nto capacity before the packet is launched onto the USB.\n\nNote: Time duration to pre-fill the FIFO becomes significant when stream disable is active.");

        Lpc31EhciNqhs = this.Config<int>("LPC31_EHCI_NQHS")
            .Prompt("Number of Queue Head (QH) structures")
            .Default(4)
            .Help("Configurable number of Queue Head (QH) structures.  The default is\none per Root hub port plus one for EP0 (4).");

        Lpc31EhciNqtds = this.Config<int>("LPC31_EHCI_NQTDS")
            .Prompt("Number of Queue Element Transfer Descriptor (qTDs)")
            .Default(6)
            .Help("Configurable number of Queue Element Transfer Descriptor (qTDs).\nThe default is one per root hub plus three from EP0 (6).");

        Lpc31EhciBufsize = this.Config<int>("LPC31_EHCI_BUFSIZE")
            .Prompt("Size of one request/descriptor buffer")
            .Default(128)
            .Help("The size of one request/descriptor buffer in bytes.  The TD buffe\nsize must be an even number of 32-bit words and must be large enough\nto hangle the largest transfer via a SETUP request.");

        Lpc31EhciPreallocate = this.Config<bool>("LPC31_EHCI_PREALLOCATE")
            .Prompt("Preallocate descriptor pool")
            .Default(true)
            .Help("Select this option to pre-allocate EHCI queue and descriptor\nstructure pools in .bss.  Otherwise, these pools will be\ndynamically allocated using kmm_memalign().");

        if (Symbols.DebugUsbInfo.Value)
        {
            Lpc31EhciRegdebug = this.Config<bool>("LPC31_EHCI_REGDEBUG")
                .Prompt("Enable low-level EHCI register debug")
                .Default(false);
        }
    }
}

internal sealed class Lpc31xxSpiDeviceDriverOptionsMenu : Menu
{
    public Config<bool> Lpc31SpiRegdebug { get; private set; } = null!;

    internal Lpc31xxSpiDeviceDriverOptionsMenu() : base("SPI device driver options")
    {
        if (Symbols.Lpc31Spi.Value && Symbols.DebugSpiInfo.Value)
        {
            Lpc31SpiRegdebug = this.Config<bool>("LPC31_SPI_REGDEBUG")
                .Prompt("SPI Register level debug")
                .Default(false)
                .Help("Output detailed register-level SPI device debug information.  Requires also CONFIG_DEBUG_SPI_INFO.");
        }
    }
}
