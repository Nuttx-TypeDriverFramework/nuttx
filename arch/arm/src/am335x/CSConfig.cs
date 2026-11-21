using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Arch.Arm.Src.Am335x;

internal sealed class Am335xMenu : Menu
{
    public enum TiAm335xChipSelection { Am3358 }
    public enum BootDevice { Nand, Spinor, Sdcard, Usb }
    public Choice<TiAm335xChipSelection> SelectedTiAm335xChipSelection { get; private set; } = null!;
    public Am335xTiAm335xPeripheralSupportMenu TiAm335xPeripheralSupport { get; private set; } = null!;
    public Config<bool> Am335xGpioIrq { get; private set; } = null!;
    public Choice<BootDevice> SelectedBootDevice { get; private set; } = null!;
    public Config<int> Am335xDdrMapoffset { get; private set; } = null!;
    public Config<int> Am335xDdrMapsize { get; private set; } = null!;
    public Am335xLcdConfigurationMenu LcdConfiguration { get; private set; } = null!;

    internal Am335xMenu()
    {
        if (Symbols.ArchChipAm335x.Value)
        {
            this.Comment("AM335x Configuration Options");

            SelectedTiAm335xChipSelection = this.Choice<TiAm335xChipSelection>(choice =>
            {
                choice.Prompt("TI AM335X Chip Selection");
                choice.Default(TiAm335xChipSelection.Am3358);

                choice.Option(TiAm335xChipSelection.Am3358, "ARCH_CHIP_AM3358", "AM3358");
            });

            TiAm335xPeripheralSupport = this.Add(new Am335xTiAm335xPeripheralSupportMenu());

            Am335xGpioIrq = this.Config<bool>("AM335X_GPIO_IRQ")
                .Prompt("GPIO interrupts")
                .Default(false)
                .Help("Select to enable support for GPIO interrupts.  These will\nbe handled through a second level of interrupt decoding and will\notherwise appear as any other interrupt.");

            SelectedBootDevice = this.Choice<BootDevice>(choice =>
            {
                choice.Prompt("Boot device");
                choice.Default(BootDevice.Sdcard);

                choice.Option(BootDevice.Nand, "AM335X_BOOT_NAND", "NAND FLASH");

                choice.Option(BootDevice.Spinor, "AM335X_BOOT_SPINOR", "SPI NOR FLASH");

                choice.Option(BootDevice.Sdcard, "AM335X_BOOT_SDCARD", "SD card");

                choice.Option(BootDevice.Usb, "AM335X_BOOT_USB", "USB");
            });

            Am335xDdrMapoffset = this.Config<int>("AM335X_DDR_MAPOFFSET")
                .Prompt("Installed SDRAM offset")
                .Default(0)
                .Help("The size of the installed SRAM memory is required in order to\nproperly configure memory mapping.  The mapping will begin at the\nstart of SDRAM plus AM335X_DDR_MAPOFFSET and extend for DDR_MAPSIZE\nbytes.  NOTE typically AM335X_MAP_OFFSET is zero and AM335X_DDR_MAPSIZE is\nthe full, installed size of the DRAM.  But these values can be\nmodified to set aside memory at the beginning or end of SRAM that is\nunmapped (or mapped differently).  NOTE also that this value relates\nclosely to other settings:\n\n        RAM_START and RAM_VSTART give this physical and virtual addresses\n        of the start of usable memory (beginning with .text).  NOTE that\n        this may not necessarily be the actual start of the mapped SDRAM\n        region.  It will be larger if NuttX begins at an offset from\n        beginning of mapped SDRAM (which is the normal case).\n\n        RAM_SIZE gives the size of the .text, .data, and .bss sections\n        plus the size of the available heap.  NOTE that RAM_SIZE may not\n        include all of SDRAM up to the end of mapped region.");

            Am335xDdrMapsize = this.Config<int>("AM335X_DDR_MAPSIZE")
                .Prompt("Installed SDRAM size")
                .Default(536870912)
                .Help("The size of the installed SRAM memory is required in order to\nproperly configure memory mapping.  The mapping will begin at the\nstart of SDRAM plus AM335X_DDR_MAPOFFSET and extend for DDR_MAPSIZE\nbytes.  NOTE typically AM335X_MAP_OFFSET is zero and AM335X_DDR_MAPSIZE is\nthe full, installed size of the DRAM.  But these values can be\nmodified to set aside memory at the beginning or end of SRAM that is\nunmapped (or mapped differently).  NOTE also that this value relates\nclosely to other settings:\n\n        RAM_START and RAM_VSTART give this physical and virtual addresses\n        of the start of usable memory (beginning with .text).  NOTE that\n        this may not necessarily be the actual start of the mapped SDRAM\n        region.  It will be larger if NuttX begins at an offset from\n        beginning of mapped SDRAM (which is the normal case).\n\n        RAM_SIZE gives the size of the .text, .data, and .bss sections\n        plus the size of the available heap.  NOTE that RAM_SIZE may not\n        include all of SDRAM up to the end of mapped region.");

            if (Symbols.Am335xLcdc.Value)
            {
                LcdConfiguration = this.Add(new Am335xLcdConfigurationMenu());
            }
        }
    }
}

internal sealed class Am335xTiAm335xPeripheralSupportMenu : Menu
{
    public Config<bool> Am335xUart0 { get; private set; } = null!;
    public Config<bool> Am335xUart1 { get; private set; } = null!;
    public Config<bool> Am335xUart2 { get; private set; } = null!;
    public Config<bool> Am335xUart3 { get; private set; } = null!;
    public Config<bool> Am335xUart4 { get; private set; } = null!;
    public Config<bool> Am335xUart5 { get; private set; } = null!;
    public Config<bool> Am335xTimer0 { get; private set; } = null!;
    public Config<bool> Am335xTimer2 { get; private set; } = null!;
    public Config<bool> Am335xTimer3 { get; private set; } = null!;
    public Config<bool> Am335xTimer4 { get; private set; } = null!;
    public Config<bool> Am335xTimer5 { get; private set; } = null!;
    public Config<bool> Am335xTimer6 { get; private set; } = null!;
    public Config<bool> Am335xTimer7 { get; private set; } = null!;
    public Config<bool> Am335xIrqWd { get; private set; } = null!;
    public Config<bool> Am335xDma { get; private set; } = null!;
    public Config<bool> Am335xGpio { get; private set; } = null!;
    public Config<bool> Am335xLcdc { get; private set; } = null!;
    public Config<bool> Am335xTsc { get; private set; } = null!;
    public Config<bool> Am335xCpsw { get; private set; } = null!;
    public Config<bool> Am335xPwmss { get; private set; } = null!;
    public Config<bool> Am335xUsb0 { get; private set; } = null!;
    public Config<bool> Am335xUsb1 { get; private set; } = null!;
    public Config<bool> Am335xMmc0 { get; private set; } = null!;
    public Config<bool> Am335xMmc1 { get; private set; } = null!;
    public Config<bool> Am335xMmc2 { get; private set; } = null!;
    public Config<bool> Am335xI2c0 { get; private set; } = null!;
    public Config<bool> Am335xI2c1 { get; private set; } = null!;
    public Config<bool> Am335xI2c2 { get; private set; } = null!;
    public Config<bool> Am335xMcasp0 { get; private set; } = null!;
    public Config<bool> Am335xMcasp1 { get; private set; } = null!;
    public Config<bool> Am335xCan0 { get; private set; } = null!;
    public Config<bool> Am335xCan1 { get; private set; } = null!;
    public Config<bool> Am335xSpi0 { get; private set; } = null!;
    public Config<bool> Am335xSpi1 { get; private set; } = null!;
    public Config<bool> Am335xIrqPerfmu { get; private set; } = null!;
    public Config<bool> Am335xSgx { get; private set; } = null!;

    internal Am335xTiAm335xPeripheralSupportMenu() : base("TI AM335X Peripheral Support")
    {
        Am335xUart0 = this.Config<bool>("AM335X_UART0")
            .Prompt("UART 0")
            .Default(false);
        if (Symbols.Am335xUart0.Value)
        {
            Symbols.Uart0Serialdriver.Value = true;
            Symbols.ArchHaveSerialTermios.Value = true;
        }

        Am335xUart1 = this.Config<bool>("AM335X_UART1")
            .Prompt("UART 1")
            .Default(false);
        if (Symbols.Am335xUart1.Value)
        {
            Symbols.Uart1Serialdriver.Value = true;
            Symbols.ArchHaveSerialTermios.Value = true;
        }

        Am335xUart2 = this.Config<bool>("AM335X_UART2")
            .Prompt("UART 2")
            .Default(false);
        if (Symbols.Am335xUart2.Value)
        {
            Symbols.Uart2Serialdriver.Value = true;
            Symbols.ArchHaveSerialTermios.Value = true;
        }

        Am335xUart3 = this.Config<bool>("AM335X_UART3")
            .Prompt("UART 3")
            .Default(false);
        if (Symbols.Am335xUart3.Value)
        {
            Symbols.Uart3Serialdriver.Value = true;
            Symbols.ArchHaveSerialTermios.Value = true;
        }

        Am335xUart4 = this.Config<bool>("AM335X_UART4")
            .Prompt("UART 4")
            .Default(false);
        if (Symbols.Am335xUart4.Value)
        {
            Symbols.Uart4Serialdriver.Value = true;
            Symbols.ArchHaveSerialTermios.Value = true;
        }

        Am335xUart5 = this.Config<bool>("AM335X_UART5")
            .Prompt("UART 5")
            .Default(false);
        if (Symbols.Am335xUart5.Value)
        {
            Symbols.Uart5Serialdriver.Value = true;
            Symbols.ArchHaveSerialTermios.Value = true;
        }

        Am335xTimer0 = this.Config<bool>("AM335X_TIMER0")
            .Prompt("Timer 0")
            .Default(false);

        Am335xTimer2 = this.Config<bool>("AM335X_TIMER2")
            .Prompt("Timer 2")
            .Default(false);

        Am335xTimer3 = this.Config<bool>("AM335X_TIMER3")
            .Prompt("Timer 3")
            .Default(false);

        Am335xTimer4 = this.Config<bool>("AM335X_TIMER4")
            .Prompt("Timer 4")
            .Default(false);

        Am335xTimer5 = this.Config<bool>("AM335X_TIMER5")
            .Prompt("Timer 5")
            .Default(false);

        Am335xTimer6 = this.Config<bool>("AM335X_TIMER6")
            .Prompt("Timer 6")
            .Default(false);

        Am335xTimer7 = this.Config<bool>("AM335X_TIMER7")
            .Prompt("Timer 7")
            .Default(false);

        Am335xIrqWd = this.Config<bool>("AM335X_IRQ_WD")
            .Prompt("Watchdog")
            .Default(false);

        Am335xDma = this.Config<bool>("AM335X_DMA")
            .Prompt("Enhanced Direct Memory Access")
            .Default(false);

        Am335xGpio = this.Config<bool>("AM335X_GPIO")
            .Prompt("GPIO")
            .Default(false);

        if (Symbols.Video.Value && Symbols.Experimental.Value)
        {
            Am335xLcdc = this.Config<bool>("AM335X_LCDC")
                .Prompt("LCD controller")
                .Default(false);
            if (Symbols.Am335xLcdc.Value)
            {
                Symbols.Lcd.Value = true;
                Symbols.VideoEdid.Value = true;
            }
        }

        Am335xTsc = this.Config<bool>("AM335X_TSC")
            .Prompt("Touchscreen Controller")
            .Default(false);

        Am335xCpsw = this.Config<bool>("AM335X_CPSW")
            .Prompt("Ethernet subsystem")
            .Default(false);

        Am335xPwmss = this.Config<bool>("AM335X_PWMSS")
            .Prompt("Pulse-Width Modulation Subsystem")
            .Default(false);

        Am335xUsb0 = this.Config<bool>("AM335X_USB0")
            .Prompt("USB 0")
            .Default(false);

        Am335xUsb1 = this.Config<bool>("AM335X_USB1")
            .Prompt("USB 1")
            .Default(false);

        Am335xMmc0 = this.Config<bool>("AM335X_MMC0")
            .Prompt("MMC/SD/SDIO0 High Speed Host Controller 0")
            .Default(false);

        Am335xMmc1 = this.Config<bool>("AM335X_MMC1")
            .Prompt("MMC/SD/SDIO0 High Speed Host Controller 1")
            .Default(false);

        Am335xMmc2 = this.Config<bool>("AM335X_MMC2")
            .Prompt("MMC/SD/SDIO0 High Speed Host Controller 2")
            .Default(false);

        Am335xI2c0 = this.Config<bool>("AM335X_I2C0")
            .Prompt("Multi-master I2C Controller 0")
            .Default(false);

        Am335xI2c1 = this.Config<bool>("AM335X_I2C1")
            .Prompt("Multi-master I2C Controller 1")
            .Default(false);

        Am335xI2c2 = this.Config<bool>("AM335X_I2C2")
            .Prompt("Multi-master I2C Controller 2")
            .Default(false);

        Am335xMcasp0 = this.Config<bool>("AM335X_MCASP0")
            .Prompt("Multichannel Audio Serial Port 0")
            .Default(false);

        Am335xMcasp1 = this.Config<bool>("AM335X_MCASP1")
            .Prompt("Multichannel Audio Serial Port 1")
            .Default(false);

        Am335xCan0 = this.Config<bool>("AM335X_CAN0")
            .Prompt("DCAN Bus 0 Controller")
            .Default(false);

        Am335xCan1 = this.Config<bool>("AM335X_CAN1")
            .Prompt("DCAN Bus 1 Controller")
            .Default(false);

        Am335xSpi0 = this.Config<bool>("AM335X_SPI0")
            .Prompt("Multichannel Serial Port Interface 0")
            .Default(false);

        Am335xSpi1 = this.Config<bool>("AM335X_SPI1")
            .Prompt("Multichannel Serial Port Interface 1")
            .Default(false);

        Am335xIrqPerfmu = this.Config<bool>("AM335X_IRQ_PERFMU")
            .Prompt("Performance monitor")
            .Default(false);

        Am335xSgx = this.Config<bool>("AM335X_SGX")
            .Prompt("Graphics Accelerator")
            .Default(false);
    }
}

internal sealed class Am335xLcdConfigurationMenu : Menu
{
    public enum BitsPerPixel { Bpp1, Bpp2, Bpp4, Bpp8, Bpp12444, Bpp16565, Bpp24, Bpp32 }
    public enum DmaBurstSize { Burst1, Burst2, Burst4, Burst8, Burst16 }
    public Config<Hex> Am335xLcdcFbVbase { get; private set; } = null!;
    public Config<Hex> Am335xLcdcFbPbase { get; private set; } = null!;
    public Config<Hex> Am335xLcdcFbSize { get; private set; } = null!;
    public Choice<BitsPerPixel> SelectedBitsPerPixel { get; private set; } = null!;
    public Config<Hex> Am335xLcdcBackcolor { get; private set; } = null!;
    public Config<int> Am335xLcdcAcbias { get; private set; } = null!;
    public Config<int> Am335xLcdcAcbiasPint { get; private set; } = null!;
    public Choice<DmaBurstSize> SelectedDmaBurstSize { get; private set; } = null!;
    public Config<int> Am335xLcdcFdd { get; private set; } = null!;
    public Config<bool> Am335xLcdcSyncEdge { get; private set; } = null!;
    public Config<bool> Am335xLcdcSyncCtrl { get; private set; } = null!;
    public Config<bool> Am335xLcdcPixclkInvert { get; private set; } = null!;

    internal Am335xLcdConfigurationMenu() : base("LCD Configuration")
    {
        Am335xLcdcFbVbase = this.Config<Hex>("AM335X_LCDC_FB_VBASE")
            .Prompt("Video RAM base address (virtual)")
            .Default(static () => RuleValue.From("0x80000000"))
            .Help("Base address of the video RAM frame buffer.  The default of 0x80000000\nassumes that the framebuffer lies at the beginning of DRAM and that\na 1-to-1 virtual-to-physical address mapping is used.");

        Am335xLcdcFbPbase = this.Config<Hex>("AM335X_LCDC_FB_PBASE")
            .Prompt("Video RAM base address (physical)")
            .Default(static () => RuleValue.From("0x80000000"))
            .Help("Base address of the video RAM frame buffer.  The default of 0x80000000\nassumes that the framebuffer lies at the beginning of DRAM.");

        Am335xLcdcFbSize = this.Config<Hex>("AM335X_LCDC_FB_SIZE")
            .Prompt("Video RAM base size")
            .Default(static () => RuleValue.From("0x00100000"))
            .Help("Size of the video RAM frame buffer.  Default:  1Mb.");

        SelectedBitsPerPixel = this.Choice<BitsPerPixel>(choice =>
        {
            choice.Prompt("Bits per pixel");
            choice.Default(BitsPerPixel.Bpp16565);

            choice.Option(BitsPerPixel.Bpp1, "AM335X_LCDC_BPP1", "1 BPP");

            choice.Option(BitsPerPixel.Bpp2, "AM335X_LCDC_BPP2", "2 BPP");

            choice.Option(BitsPerPixel.Bpp4, "AM335X_LCDC_BPP4", "4 BPP");

            choice.Option(BitsPerPixel.Bpp8, "AM335X_LCDC_BPP8", "8 BPP");

            choice.Option(BitsPerPixel.Bpp12444, "AM335X_LCDC_BPP12_444", "12 bpp, 4:4:4 mode");

            choice.Option(BitsPerPixel.Bpp16565, "AM335X_LCDC_BPP16_565", "16 BPP, 5:6:5 mode");

            choice.Option(BitsPerPixel.Bpp24, "AM335X_LCDC_BPP24", "24 BPP, 8:8:8 mode (packed)");

            choice.Option(BitsPerPixel.Bpp32, "AM335X_LCDC_BPP32", "32 BPP, 8:8:8 mode (unpacked)");
        });

        Am335xLcdcBackcolor = this.Config<Hex>("AM335X_LCDC_BACKCOLOR")
            .Prompt("Initial background color")
            .Default(static () => RuleValue.From("0x0"))
            .Help("Initial background color");

        Am335xLcdcAcbias = this.Config<int>("AM335X_LCDC_ACBIAS")
            .Prompt("AC bias pin frequency")
            .Default(255)
            .Range(static () => RuleValue.From("0"), static () => RuleValue.From("255"));

        Am335xLcdcAcbiasPint = this.Config<int>("AM335X_LCDC_ACBIAS_PINT")
            .Prompt("AC bias pin transitions per interrupt")
            .Default(0)
            .Range(static () => RuleValue.From("0"), static () => RuleValue.From("15"));

        SelectedDmaBurstSize = this.Choice<DmaBurstSize>(choice =>
        {
            choice.Prompt("DMA burst size");
            choice.Default(DmaBurstSize.Burst16);

            choice.Option(DmaBurstSize.Burst1, "AM335X_LCDC_DMA_BURST1", "1");

            choice.Option(DmaBurstSize.Burst2, "AM335X_LCDC_DMA_BURST2", "2");

            choice.Option(DmaBurstSize.Burst4, "AM335X_LCDC_DMA_BURST4", "4");

            choice.Option(DmaBurstSize.Burst8, "AM335X_LCDC_DMA_BURST8", "8");

            choice.Option(DmaBurstSize.Burst16, "AM335X_LCDC_DMA_BURST16", "16");
        });

        Am335xLcdcFdd = this.Config<int>("AM335X_LCDC_FDD")
            .Prompt("Palette loading delay")
            .Default(128)
            .Range(static () => RuleValue.From("0"), static () => RuleValue.From("255"));

        Am335xLcdcSyncEdge = this.Config<bool>("AM335X_LCDC_SYNC_EDGE")
            .Prompt("HSYNC/VSYNC rise or fall")
            .Default(false);

        Am335xLcdcSyncCtrl = this.Config<bool>("AM335X_LCDC_SYNC_CTRL")
            .Prompt("Hsync/Vsync pixel clock control on/off")
            .Default(true);

        Am335xLcdcPixclkInvert = this.Config<bool>("AM335X_LCDC_PIXCLK_INVERT")
            .Prompt("Invert pixel clock")
            .Default(true);
    }
}
