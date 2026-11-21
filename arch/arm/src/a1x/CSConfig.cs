using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Arch.Arm.Src.A1x;

internal sealed class A1xMenu : Menu
{
    public enum AllwinnerA1xChipSelection { A10 }
    public enum BootDevice { Nand, Spinor, Sdcard, Usb }
    public Choice<AllwinnerA1xChipSelection> SelectedAllwinnerA1xChipSelection { get; private set; } = null!;
    public A1xAllwinnerA1xPeripheralSupportMenu AllwinnerA1xPeripheralSupport { get; private set; } = null!;
    public Config<bool> A1xPioIrq { get; private set; } = null!;
    public Choice<BootDevice> SelectedBootDevice { get; private set; } = null!;
    public Config<int> A1xDdrMapoffset { get; private set; } = null!;
    public Config<int> A1xDdrMapsize { get; private set; } = null!;

    internal A1xMenu()
    {
        if (Symbols.ArchChipA1x.Value)
        {
            this.Comment("A1x Configuration Options");

            SelectedAllwinnerA1xChipSelection = this.Choice<AllwinnerA1xChipSelection>(choice =>
            {
                choice.Prompt("Allwinner A1X Chip Selection");
                choice.Default(AllwinnerA1xChipSelection.A10);

                choice.Option(AllwinnerA1xChipSelection.A10, "ARCH_CHIP_A10", "A10");
            });

            AllwinnerA1xPeripheralSupport = this.Add(new A1xAllwinnerA1xPeripheralSupportMenu());

            A1xPioIrq = this.Config<bool>("A1X_PIO_IRQ")
                .Prompt("External PIO interrupts")
                .Default(false)
                .Help("Select to enable support for 32 external PIO interrupts.  These will\nbe handled through a second level of interrupt decoding and will\notherwise appear as any other interrupt.");

            SelectedBootDevice = this.Choice<BootDevice>(choice =>
            {
                choice.Prompt("Boot device");
                choice.Default(BootDevice.Sdcard);

                choice.Option(BootDevice.Nand, "A1X_BOOT_NAND", "NAND FLASH");

                choice.Option(BootDevice.Spinor, "A1X_BOOT_SPINOR", "SPI NOR FLASH");

                choice.Option(BootDevice.Sdcard, "A1X_BOOT_SDCARD", "SD card");

                choice.Option(BootDevice.Usb, "A1X_BOOT_USB", "USB");
            });

            A1xDdrMapoffset = this.Config<int>("A1X_DDR_MAPOFFSET")
                .Prompt("Installed SDRAM offset")
                .Default(0)
                .Help("The size of the installed SRAM memory is required in order to\nproperly configure memory mapping.  The mapping will begin at the\nstart of SDRAM plus A1X_DDR_MAPOFFSET and extend for DDR_MAPSIZE\nbytes.  NOTE typically A1X_MAP_OFFSET is zero and A1X_DDR_MAPSIZE is\nthe full, installed size of the DRAM.  But these values can be\nmodified to set aside memory at the beginning or end of SRAM that is\nunmapped (or mapped differently).  NOTE also that this value relates\nclosely to other settings:\n\n        RAM_START and RAM_VSTART give this physical and virtual addresses\n        of the start of usable memory (beginning with .text).  NOTE that\n        this may not necessarily be the actual start of the mapped SDRAM\n        region.  It will be larger if NuttX begins at an offset from\n        beginning of mapped SDRAM (which is the normal case).\n\n        RAM_SIZE gives the size of the .text, .data, and .bss sections\n        plus the size of the available heap.  NOTE that RAM_SIZE may not\n        include all of SDRAM up to the end of mapped region.");

            A1xDdrMapsize = this.Config<int>("A1X_DDR_MAPSIZE")
                .Prompt("Installed SDRAM size")
                .Default(1073741824)
                .Help("The size of the installed SRAM memory is required in order to\nproperly configure memory mapping.  The mapping will begin at the\nstart of SDRAM plus A1X_DDR_MAPOFFSET and extend for DDR_MAPSIZE\nbytes.  NOTE typically A1X_MAP_OFFSET is zero and A1X_DDR_MAPSIZE is\nthe full, installed size of the DRAM.  But these values can be\nmodified to set aside memory at the beginning or end of SRAM that is\nunmapped (or mapped differently).  NOTE also that this value relates\nclosely to other settings:\n\n        RAM_START and RAM_VSTART give this physical and virtual addresses\n        of the start of usable memory (beginning with .text).  NOTE that\n        this may not necessarily be the actual start of the mapped SDRAM\n        region.  It will be larger if NuttX begins at an offset from\n        beginning of mapped SDRAM (which is the normal case).\n\n        RAM_SIZE gives the size of the .text, .data, and .bss sections\n        plus the size of the available heap.  NOTE that RAM_SIZE may not\n        include all of SDRAM up to the end of mapped region.");
        }
    }
}

internal sealed class A1xAllwinnerA1xPeripheralSupportMenu : Menu
{
    public Config<bool> A1xUart0 { get; private set; } = null!;
    public Config<bool> A1xUart1 { get; private set; } = null!;
    public Config<bool> A1xUart2 { get; private set; } = null!;
    public Config<bool> A1xUart3 { get; private set; } = null!;
    public Config<bool> A1xUart4 { get; private set; } = null!;
    public Config<bool> A1xUart5 { get; private set; } = null!;
    public Config<bool> A1xUart6 { get; private set; } = null!;
    public Config<bool> A1xUart7 { get; private set; } = null!;
    public Config<bool> A1xIr0 { get; private set; } = null!;
    public Config<bool> A1xIr1 { get; private set; } = null!;
    public Config<bool> A1xTwi0 { get; private set; } = null!;
    public Config<bool> A1xTwi1 { get; private set; } = null!;
    public Config<bool> A1xTwi2 { get; private set; } = null!;
    public Config<bool> A1xSpi0 { get; private set; } = null!;
    public Config<bool> A1xSpi1 { get; private set; } = null!;
    public Config<bool> A1xSpi2 { get; private set; } = null!;
    public Config<bool> A1xSpi3 { get; private set; } = null!;
    public Config<bool> A1xNc { get; private set; } = null!;
    public Config<bool> A1xAc97 { get; private set; } = null!;
    public Config<bool> A1xTs { get; private set; } = null!;
    public Config<bool> A1xIis { get; private set; } = null!;
    public Config<bool> A1xKeypad { get; private set; } = null!;
    public Config<bool> A1xTimer1 { get; private set; } = null!;
    public Config<bool> A1xTimer2 { get; private set; } = null!;
    public Config<bool> A1xTimer3 { get; private set; } = null!;
    public Config<bool> A1xTimer4 { get; private set; } = null!;
    public Config<bool> A1xTimer5 { get; private set; } = null!;
    public Config<bool> A1xIrqAlarm { get; private set; } = null!;
    public Config<bool> A1xIrqWd { get; private set; } = null!;
    public Config<bool> A1xCan { get; private set; } = null!;
    public Config<bool> A1xDma { get; private set; } = null!;
    public Config<bool> A1xPio { get; private set; } = null!;
    public Config<bool> A1xTouch { get; private set; } = null!;
    public Config<bool> A1xAudio { get; private set; } = null!;
    public Config<bool> A1xLradc { get; private set; } = null!;
    public Config<bool> A1xSdmmc0 { get; private set; } = null!;
    public Config<bool> A1xSdmmc1 { get; private set; } = null!;
    public Config<bool> A1xSdmmc2 { get; private set; } = null!;
    public Config<bool> A1xSdmmc3 { get; private set; } = null!;
    public Config<bool> A1xNand { get; private set; } = null!;
    public Config<bool> A1xUsb0 { get; private set; } = null!;
    public Config<bool> A1xUsb1 { get; private set; } = null!;
    public Config<bool> A1xUsb2 { get; private set; } = null!;
    public Config<bool> A1xUsb3 { get; private set; } = null!;
    public Config<bool> A1xUsb4 { get; private set; } = null!;
    public Config<bool> A1xScr { get; private set; } = null!;
    public Config<bool> A1xCsi0 { get; private set; } = null!;
    public Config<bool> A1xCsi1 { get; private set; } = null!;
    public Config<bool> A1xLcdc0 { get; private set; } = null!;
    public Config<bool> A1xLcdc1 { get; private set; } = null!;
    public Config<bool> A1xMp { get; private set; } = null!;
    public Config<bool> A1xDefe0 { get; private set; } = null!;
    public Config<bool> A1xIrqDebe0 { get; private set; } = null!;
    public Config<bool> A1xDefe1 { get; private set; } = null!;
    public Config<bool> A1xIrqDebe1 { get; private set; } = null!;
    public Config<bool> A1xPmu { get; private set; } = null!;
    public Config<bool> A1xTzasc { get; private set; } = null!;
    public Config<bool> A1xPata { get; private set; } = null!;
    public Config<bool> A1xVe { get; private set; } = null!;
    public Config<bool> A1xSs { get; private set; } = null!;
    public Config<bool> A1xEmac { get; private set; } = null!;
    public Config<bool> A1xHdmi { get; private set; } = null!;
    public Config<bool> A1xTve { get; private set; } = null!;
    public Config<bool> A1xAce { get; private set; } = null!;
    public Config<bool> A1xTvd { get; private set; } = null!;
    public Config<bool> A1xPs20 { get; private set; } = null!;
    public Config<bool> A1xPs21 { get; private set; } = null!;
    public Config<bool> A1xPle { get; private set; } = null!;
    public Config<bool> A1xIrqPerfmu { get; private set; } = null!;
    public Config<bool> A1xGpu { get; private set; } = null!;

    internal A1xAllwinnerA1xPeripheralSupportMenu() : base("Allwinner A1X Peripheral Support")
    {
        A1xUart0 = this.Config<bool>("A1X_UART0")
            .Prompt("UART 0")
            .Default(false);
        if (Symbols.A1xUart0.Value)
        {
            Symbols.Uart0Serialdriver.Value = true;
            Symbols.ArchHaveSerialTermios.Value = true;
        }

        A1xUart1 = this.Config<bool>("A1X_UART1")
            .Prompt("UART 1")
            .Default(false);
        if (Symbols.A1xUart1.Value)
        {
            Symbols.Uart1Serialdriver.Value = true;
            Symbols.ArchHaveSerialTermios.Value = true;
        }

        A1xUart2 = this.Config<bool>("A1X_UART2")
            .Prompt("UART 2")
            .Default(false);
        if (Symbols.A1xUart2.Value)
        {
            Symbols.Uart2Serialdriver.Value = true;
            Symbols.ArchHaveSerialTermios.Value = true;
        }

        A1xUart3 = this.Config<bool>("A1X_UART3")
            .Prompt("UART 3")
            .Default(false);
        if (Symbols.A1xUart3.Value)
        {
            Symbols.Uart3Serialdriver.Value = true;
            Symbols.ArchHaveSerialTermios.Value = true;
        }

        A1xUart4 = this.Config<bool>("A1X_UART4")
            .Prompt("UART 4")
            .Default(false);
        if (Symbols.A1xUart4.Value)
        {
            Symbols.Uart4Serialdriver.Value = true;
            Symbols.ArchHaveSerialTermios.Value = true;
        }

        A1xUart5 = this.Config<bool>("A1X_UART5")
            .Prompt("UART 5")
            .Default(false);
        if (Symbols.A1xUart5.Value)
        {
            Symbols.Uart5Serialdriver.Value = true;
            Symbols.ArchHaveSerialTermios.Value = true;
        }

        A1xUart6 = this.Config<bool>("A1X_UART6")
            .Prompt("UART 6")
            .Default(false);
        if (Symbols.A1xUart6.Value)
        {
            Symbols.Uart6Serialdriver.Value = true;
            Symbols.ArchHaveSerialTermios.Value = true;
        }

        A1xUart7 = this.Config<bool>("A1X_UART7")
            .Prompt("UART 7")
            .Default(false);
        if (Symbols.A1xUart7.Value)
        {
            Symbols.Uart7Serialdriver.Value = true;
            Symbols.ArchHaveSerialTermios.Value = true;
        }

        A1xIr0 = this.Config<bool>("A1X_IR0")
            .Prompt("IR 0")
            .Default(false);

        A1xIr1 = this.Config<bool>("A1X_IR1")
            .Prompt("IR 1")
            .Default(false);

        A1xTwi0 = this.Config<bool>("A1X_TWI0")
            .Prompt("TWI 0")
            .Default(false);

        A1xTwi1 = this.Config<bool>("A1X_TWI1")
            .Prompt("TWI 1")
            .Default(false);

        A1xTwi2 = this.Config<bool>("A1X_TWI2")
            .Prompt("TWI 2")
            .Default(false);

        A1xSpi0 = this.Config<bool>("A1X_SPI0")
            .Prompt("SPI 0")
            .Default(false);

        A1xSpi1 = this.Config<bool>("A1X_SPI1")
            .Prompt("SPI 1")
            .Default(false);

        A1xSpi2 = this.Config<bool>("A1X_SPI2")
            .Prompt("SPI 2")
            .Default(false);

        A1xSpi3 = this.Config<bool>("A1X_SPI3")
            .Prompt("SPI3")
            .Default(false);

        A1xNc = this.Config<bool>("A1X_NC")
            .Prompt("NC")
            .Default(false);

        A1xAc97 = this.Config<bool>("A1X_AC97")
            .Prompt("AC97")
            .Default(false);

        A1xTs = this.Config<bool>("A1X_TS")
            .Prompt("TS")
            .Default(false);

        A1xIis = this.Config<bool>("A1X_IIS")
            .Prompt("Digital Audio Controller")
            .Default(false);

        A1xKeypad = this.Config<bool>("A1X_KEYPAD")
            .Prompt("Keypad")
            .Default(false);

        A1xTimer1 = this.Config<bool>("A1X_TIMER1")
            .Prompt("Timer 1")
            .Default(false);

        A1xTimer2 = this.Config<bool>("A1X_TIMER2")
            .Prompt("Timer 2")
            .Default(false);

        A1xTimer3 = this.Config<bool>("A1X_TIMER3")
            .Prompt("Timer 3")
            .Default(false);

        A1xTimer4 = this.Config<bool>("A1X_TIMER4")
            .Prompt("Timer 4")
            .Default(false);

        A1xTimer5 = this.Config<bool>("A1X_TIMER5")
            .Prompt("Timer 5")
            .Default(false);

        A1xIrqAlarm = this.Config<bool>("A1X_IRQ_Alarm")
            .Prompt("Alarm")
            .Default(false);

        A1xIrqWd = this.Config<bool>("A1X_IRQ_WD")
            .Prompt("Watchdog")
            .Default(false);

        A1xCan = this.Config<bool>("A1X_CAN")
            .Prompt("CAN Bus controller")
            .Default(false);

        A1xDma = this.Config<bool>("A1X_DMA")
            .Prompt("DMA")
            .Default(false);

        A1xPio = this.Config<bool>("A1X_PIO")
            .Prompt("PIO")
            .Default(false);

        A1xTouch = this.Config<bool>("A1X_TOUCH")
            .Prompt("Touch Panel")
            .Default(false);

        A1xAudio = this.Config<bool>("A1X_AUDIO")
            .Prompt("Analog Audio Codec")
            .Default(false);

        A1xLradc = this.Config<bool>("A1X_LRADC")
            .Prompt("LRADC")
            .Default(false);

        A1xSdmmc0 = this.Config<bool>("A1X_SDMMC0")
            .Prompt("SD/MMC Host Controller 0")
            .Default(false);

        A1xSdmmc1 = this.Config<bool>("A1X_SDMMC1")
            .Prompt("SD/MMC Host Controller 1")
            .Default(false);

        A1xSdmmc2 = this.Config<bool>("A1X_SDMMC2")
            .Prompt("SD/MMC Host Controller 2")
            .Default(false);

        A1xSdmmc3 = this.Config<bool>("A1X_SDMMC3")
            .Prompt("SD/MMC Host Controller 3")
            .Default(false);

        A1xNand = this.Config<bool>("A1X_NAND")
            .Prompt("NAND Flash Controller (NFC)")
            .Default(false);

        A1xUsb0 = this.Config<bool>("A1X_USB0")
            .Prompt("USB 0")
            .Default(false);

        A1xUsb1 = this.Config<bool>("A1X_USB1")
            .Prompt("USB 1")
            .Default(false);

        A1xUsb2 = this.Config<bool>("A1X_USB2")
            .Prompt("USB 2")
            .Default(false);

        A1xUsb3 = this.Config<bool>("A1X_USB3")
            .Prompt("USB 3")
            .Default(false);

        A1xUsb4 = this.Config<bool>("A1X_USB4")
            .Prompt("USB 4")
            .Default(false);

        A1xScr = this.Config<bool>("A1X_SCR")
            .Prompt("SCR")
            .Default(false);

        A1xCsi0 = this.Config<bool>("A1X_CSI0")
            .Prompt("CSI 0")
            .Default(false);

        A1xCsi1 = this.Config<bool>("A1X_CSI1")
            .Prompt("CSI 1")
            .Default(false);

        A1xLcdc0 = this.Config<bool>("A1X_LCDC0")
            .Prompt("LCD Controller 0")
            .Default(false);

        A1xLcdc1 = this.Config<bool>("A1X_LCDC1")
            .Prompt("LCD Controller 1")
            .Default(false);

        A1xMp = this.Config<bool>("A1X_MP")
            .Prompt("MP")
            .Default(false);

        A1xDefe0 = this.Config<bool>("A1X_DEFE0")
            .Prompt("DE-FE0")
            .Default(false);

        A1xIrqDebe0 = this.Config<bool>("A1X_IRQ_DEBE0")
            .Prompt("DE-BE0")
            .Default(false);

        A1xDefe1 = this.Config<bool>("A1X_DEFE1")
            .Prompt("DE-FE1")
            .Default(false);

        A1xIrqDebe1 = this.Config<bool>("A1X_IRQ_DEBE1")
            .Prompt("DE-BE1")
            .Default(false);

        A1xPmu = this.Config<bool>("A1X_PMU")
            .Prompt("PMU")
            .Default(false);

        A1xTzasc = this.Config<bool>("A1X_TZASC")
            .Prompt("TZASC")
            .Default(false);

        A1xPata = this.Config<bool>("A1X_PATA")
            .Prompt("PATA")
            .Default(false);

        A1xVe = this.Config<bool>("A1X_VE")
            .Prompt("VE")
            .Default(false);

        A1xSs = this.Config<bool>("A1X_SS")
            .Prompt("Security System")
            .Default(false);

        A1xEmac = this.Config<bool>("A1X_EMAC")
            .Prompt("EMAC")
            .Default(false);

        A1xHdmi = this.Config<bool>("A1X_HDMI")
            .Prompt("HDMI")
            .Default(false);

        A1xTve = this.Config<bool>("A1X_TVE")
            .Prompt("TV encoder 0/1")
            .Default(false);

        A1xAce = this.Config<bool>("A1X_ACE")
            .Prompt("ACE")
            .Default(false);

        A1xTvd = this.Config<bool>("A1X_TVD")
            .Prompt("TV decoder")
            .Default(false);

        A1xPs20 = this.Config<bool>("A1X_PS20")
            .Prompt("PS2-0")
            .Default(false);

        A1xPs21 = this.Config<bool>("A1X_PS21")
            .Prompt("PS2-1")
            .Default(false);

        A1xPle = this.Config<bool>("A1X_PLE")
            .Prompt("PLE")
            .Default(false);

        A1xIrqPerfmu = this.Config<bool>("A1X_IRQ_PERFMU")
            .Prompt("Performance monitor")
            .Default(false);

        A1xGpu = this.Config<bool>("A1X_GPU")
            .Prompt("GPU")
            .Default(false);
    }
}
