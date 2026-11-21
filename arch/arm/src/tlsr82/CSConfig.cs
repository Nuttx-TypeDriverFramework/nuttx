using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Arch.Arm.Src.Tlsr82;

internal sealed class Tlsr82Menu : Menu
{
    public enum Tlsr82xxChipSelection { Tlsr8278 }
    public Choice<Tlsr82xxChipSelection> SelectedTlsr82xxChipSelection { get; private set; } = null!;
    public Config<bool> Tlsr82Flash1m { get; private set; } = null!;
    public Config<bool> Tlsr82Flash512k { get; private set; } = null!;
    public Config<bool> Tlsr82Sram64k { get; private set; } = null!;
    public Config<bool> Tlsr82Sram32k { get; private set; } = null!;
    public Config<int> Tlsr82FlashSizeKb { get; private set; } = null!;
    public Config<int> Tlsr82SramSizeKb { get; private set; } = null!;
    public Config<int> Tlsr82CpuClkMhz { get; private set; } = null!;
    public Config<bool> Tlsr82Bootloader { get; private set; } = null!;
    public Config<bool> Tlsr82SoftFpu { get; private set; } = null!;
    public Config<string> Tlsr82SoftFpuLibName { get; private set; } = null!;
    public Config<string> Tlsr82SoftFpuLibPath { get; private set; } = null!;
    public Config<bool> Tlsr8278BleSdk { get; private set; } = null!;
    public Config<string> Tlsr8278BleSdkLibName { get; private set; } = null!;
    public Config<string> Tlsr8278BleSdkLibPath { get; private set; } = null!;
    public Tlsr82PeripheralSupportMenu PeripheralSupport { get; private set; } = null!;

    internal Tlsr82Menu()
    {
        if (Symbols.ArchChipTlsr82.Value)
        {
            this.Comment("TLSR82XX Configuration Options");

            if (Symbols.ArchChipTlsr82.Value)
            {
                SelectedTlsr82xxChipSelection = this.Choice<Tlsr82xxChipSelection>(choice =>
                {
                    choice.Prompt("TLSR82XX Chip Selection");
                    choice.Default(Tlsr82xxChipSelection.Tlsr8278);

                    choice.Option(Tlsr82xxChipSelection.Tlsr8278, "ARCH_CHIP_TLSR8278", "TELINK_TLSR8278")
                        .Help("Multi-mode, Bluetooth LE5.1, AoA/AoD QFN 7x7, 48 pins,\n512KB FLASH, 64KB SRAM");
                    if (choice.Is(Tlsr82xxChipSelection.Tlsr8278))
                    {
                        Symbols.Tlsr82Flash512K.Value = true;
                        Symbols.Tlsr82Sram64K.Value = true;
                    }
                });
            }

            Tlsr82Flash1m = this.Config<bool>("TLSR82_FLASH_1M")
                .Default(false);

            Tlsr82Flash512k = this.Config<bool>("TLSR82_FLASH_512K")
                .Default(false);

            Tlsr82Sram64k = this.Config<bool>("TLSR82_SRAM_64K")
                .Default(false);

            Tlsr82Sram32k = this.Config<bool>("TLSR82_SRAM_32K")
                .Default(false);

            Tlsr82FlashSizeKb = this.Config<int>("TLSR82_FLASH_SIZE_KB")
                .Default(1024, when: () => Tlsr82Flash1m.Value)
                .Default(512, when: () => Tlsr82Flash512k.Value);

            Tlsr82SramSizeKb = this.Config<int>("TLSR82_SRAM_SIZE_KB")
                .Default(64, when: () => Tlsr82Sram64k.Value)
                .Default(32, when: () => Tlsr82Sram32k.Value);

            Tlsr82CpuClkMhz = this.Config<int>("TLSR82_CPU_CLK_MHZ")
                .Prompt("TLSR82_CPU_CLK (Mhz)")
                .Default(48);

            Tlsr82Bootloader = this.Config<bool>("TLSR82_BOOTLOADER")
                .Prompt("TLSR82_BOOTLOADER")
                .Default(false)
                .Help("Configure and position code for use with the telink bootloader.\nDo not select this option if you will load code using JTAG/SWM.");

            Tlsr82SoftFpu = this.Config<bool>("TLSR82_SOFT_FPU")
                .Prompt("TLSR82 Software Fpu Enable")
                .Default(false)
                .Help("Enable software fpu support for tlsr82.");

            if (Tlsr82SoftFpu.Value)
            {
                Tlsr82SoftFpuLibName = this.Config<string>("TLSR82_SOFT_FPU_LIB_NAME")
                    .Prompt("TLSR82 Software Fpu Library Name")
                    .Default("soft-fp")
                    .Help("This is the software fpu library name.");
            }

            if (Tlsr82SoftFpu.Value)
            {
                Tlsr82SoftFpuLibPath = this.Config<string>("TLSR82_SOFT_FPU_LIB_PATH")
                    .Prompt("TLSR82 Software Fpu Library Path")
                    .Default("arch/arm/src/tlsr82/common")
                    .Help("This is the software fpu library path.");
            }

            if (SelectedTlsr82xxChipSelection.Is(Tlsr82xxChipSelection.Tlsr8278))
            {
                Tlsr8278BleSdk = this.Config<bool>("TLSR8278_BLE_SDK")
                    .Prompt("TLSR8278 Bluetooth SDK Enable")
                    .Default(false)
                    .Help("Enable the Bluetooth SDK Code of tlsr8278.");
            }

            if (Tlsr8278BleSdk.Value)
            {
                Tlsr8278BleSdkLibName = this.Config<string>("TLSR8278_BLE_SDK_LIB_NAME")
                    .Prompt("TLSR8278 Bluetooth SDK Library Name")
                    .Default("lt_8278")
                    .Help("This is the library name needed by bluetooth sdk.");
            }

            if (Tlsr8278BleSdk.Value)
            {
                Tlsr8278BleSdkLibPath = this.Config<string>("TLSR8278_BLE_SDK_LIB_PATH")
                    .Prompt("TLSR8278 Bluetooth SDK Library Path")
                    .Default("../apps/vendor/telink/proj_lib")
                    .Help("This is the library path needed by bluetooth sdk.");
            }

            PeripheralSupport = this.Add(new Tlsr82PeripheralSupportMenu());
        }
    }
}

internal sealed class Tlsr82PeripheralSupportMenu : Menu
{
    public Config<bool> Tlsr82Timer { get; private set; } = null!;
    public Config<bool> Tlsr82Timer1 { get; private set; } = null!;
    public Config<bool> Tlsr82Timer2 { get; private set; } = null!;
    public Config<bool> Tlsr82Watchdog { get; private set; } = null!;
    public Config<int> Tlsr82WdogDeftimout { get; private set; } = null!;
    public Config<bool> Tlsr82Uart { get; private set; } = null!;
    public Config<bool> Tlsr82Uart0 { get; private set; } = null!;
    public Config<int> Tlsr82Uart0TxBufSize { get; private set; } = null!;
    public Config<int> Tlsr82Uart0RxBufSize { get; private set; } = null!;
    public Config<bool> Tlsr82Uart0Rxdma { get; private set; } = null!;
    public Config<int> Tlsr82Uart0RxdmaBufSize { get; private set; } = null!;
    public Config<bool> Tlsr82Uart0Txdma { get; private set; } = null!;
    public Config<int> Tlsr82Uart0TxdmaBufSize { get; private set; } = null!;
    public Config<bool> Tlsr82Gpio { get; private set; } = null!;
    public Config<bool> Tlsr82GpioIrq { get; private set; } = null!;
    public Config<bool> Tlsr82GpioValidation { get; private set; } = null!;
    public Config<bool> Tlsr82GpioDumpregs { get; private set; } = null!;
    public Config<bool> Tlsr82I2c { get; private set; } = null!;
    public Config<bool> Tlsr82Spi { get; private set; } = null!;
    public Config<bool> Tlsr82SpiConsole { get; private set; } = null!;
    public Config<bool> Tlsr82SpiSyslog { get; private set; } = null!;
    public Config<bool> Tlsr82Usb { get; private set; } = null!;
    public Config<bool> Tlsr82Pwm { get; private set; } = null!;
    public Config<bool> Tlsr82Pwm0 { get; private set; } = null!;
    public Config<bool> Tlsr82Pwm0Pulsecount { get; private set; } = null!;
    public Config<bool> Tlsr82Pwm1 { get; private set; } = null!;
    public Config<bool> Tlsr82Pwm2 { get; private set; } = null!;
    public Config<bool> Tlsr82Pwm3 { get; private set; } = null!;
    public Config<bool> Tlsr82Pwm4 { get; private set; } = null!;
    public Config<bool> Tlsr82Pwm5 { get; private set; } = null!;
    public Config<bool> Tlsr82Audio { get; private set; } = null!;
    public Config<bool> Tlsr82Qedc { get; private set; } = null!;
    public Config<bool> Tlsr82Medc { get; private set; } = null!;
    public Config<bool> Tlsr82Adc { get; private set; } = null!;
    public Config<bool> Tlsr82AdcCali { get; private set; } = null!;
    public Config<Hex> Tlsr82AdcCaliParaAddr { get; private set; } = null!;
    public Config<bool> Tlsr82AdcChan0 { get; private set; } = null!;
    public Config<bool> Tlsr82AdcChan1 { get; private set; } = null!;
    public Config<bool> Tlsr82AdcChan2 { get; private set; } = null!;
    public Config<bool> Tlsr82AdcVbat { get; private set; } = null!;
    public Config<int> Tlsr82AdcFiltNum { get; private set; } = null!;
    public Config<bool> Tlsr82Lpcomp { get; private set; } = null!;
    public Config<bool> Tlsr82Pke { get; private set; } = null!;
    public Config<bool> Tlsr82Aes { get; private set; } = null!;
    public Config<bool> Tlsr82Rng { get; private set; } = null!;
    public Config<bool> Tlsr82Pta { get; private set; } = null!;
    public Config<bool> Tlsr82Flash { get; private set; } = null!;
    public Config<Hex> Tlsr82FlashFsOffset { get; private set; } = null!;
    public Config<Hex> Tlsr82FlashFsSize { get; private set; } = null!;
    public Config<bool> Tlsr82FlashWriteBuffer { get; private set; } = null!;
    public Config<int> Tlsr82FlashWriteBufferSize { get; private set; } = null!;
    public Config<bool> Tlsr82FlashProtect { get; private set; } = null!;
    public Config<bool> Tlsr82FlashCali { get; private set; } = null!;
    public Config<Hex> Tlsr82FlashCaliParaAddr { get; private set; } = null!;
    public Config<bool> Tlsr82FlashTest { get; private set; } = null!;

    internal Tlsr82PeripheralSupportMenu() : base("TLSR82 Peripheral Support")
    {
        Tlsr82Timer = this.Config<bool>("TLSR82_TIMER", isMenu: true)
            .Prompt("Timer Configuration")
            .Default(false);

        if (Tlsr82Timer.Value)
        {
            Tlsr82Timer1 = this.Config<bool>("TLSR82_TIMER1")
                .Prompt("Tlsr82 Timer1")
                .Default(false);

            if (!Symbols.Tlsr82Watchdog.Value)
            {
                Tlsr82Timer2 = this.Config<bool>("TLSR82_TIMER2")
                    .Prompt("Tlsr82 Timer2")
                    .Default(false);
            }

            Tlsr82Watchdog = this.Config<bool>("TLSR82_WATCHDOG")
                .Prompt("Tlsr82 WatchDoag")
                .Default(false);

            if (Tlsr82Watchdog.Value)
            {
                Tlsr82WdogDeftimout = this.Config<int>("TLSR82_WDOG_DEFTIMOUT")
                    .Prompt("Tlsr82 Watchdog default timeout time (ms)")
                    .Default(5000)
                    .Help("This value is the default watchdog timeout time.");
            }
        }

        Tlsr82Uart = this.Config<bool>("TLSR82_UART", isMenu: true)
            .Prompt("Uart Configuration")
            .Default(false);

        if (Tlsr82Uart.Value)
        {
            Tlsr82Uart0 = this.Config<bool>("TLSR82_UART0")
                .Prompt("Tlsr82 Uart0")
                .Default(false);

            if (Tlsr82Uart0.Value)
            {
                Tlsr82Uart0TxBufSize = this.Config<int>("TLSR82_UART0_TX_BUF_SIZE")
                    .Prompt("Tlsr82 Uart0 Tx Buffer Size")
                    .Default(240)
                    .Help("The Uart0 transmit buffer size.");
            }

            if (Tlsr82Uart0.Value)
            {
                Tlsr82Uart0RxBufSize = this.Config<int>("TLSR82_UART0_RX_BUF_SIZE")
                    .Prompt("Tlsr82 Uart0 Rx Buffer Size")
                    .Default(240)
                    .Help("The Uart0 receive buffer size.");
            }

            if (Tlsr82Uart0.Value)
            {
                Tlsr82Uart0Rxdma = this.Config<bool>("TLSR82_UART0_RXDMA")
                    .Prompt("Tlsr82 Uart0 RxDma Enable")
                    .Default(false);
                if (Symbols.Tlsr82Uart0Rxdma.Value)
                {
                    Symbols.SerialRxdma.Value = true;
                }
            }

            if (Tlsr82Uart0Rxdma.Value)
            {
                Tlsr82Uart0RxdmaBufSize = this.Config<int>("TLSR82_UART0_RXDMA_BUF_SIZE")
                    .Prompt("Tlsr82 Uart0 RxDma Buffer Size")
                    .Default(240)
                    .Range(static () => RuleValue.From("16"), static () => RuleValue.From("240"))
                    .Help("This value is the uart0 rx dma buffer size, this size must be less\nthan 240 and be multiple of 16.");
            }

            if (Tlsr82Uart0.Value)
            {
                Tlsr82Uart0Txdma = this.Config<bool>("TLSR82_UART0_TXDMA")
                    .Prompt("Tlsr82 Uart0 TxDma Enable")
                    .Default(false);
                if (Symbols.Tlsr82Uart0Txdma.Value)
                {
                    Symbols.SerialTxdma.Value = true;
                }
            }

            if (Tlsr82Uart0Txdma.Value)
            {
                Tlsr82Uart0TxdmaBufSize = this.Config<int>("TLSR82_UART0_TXDMA_BUF_SIZE")
                    .Prompt("Tlsr82 Uart0 TxDma Buffer Size")
                    .Default(240)
                    .Range(static () => RuleValue.From("16"), static () => RuleValue.From("240"))
                    .Help("This value is the uart0 tx dma buffer size, this size must be less\nthan 240 and be multiple of 16.");
            }
        }

        Tlsr82Gpio = this.Config<bool>("TLSR82_GPIO", isMenu: true)
            .Prompt("GPIO Configuration")
            .Default(false);

        if (Tlsr82Gpio.Value)
        {
            Tlsr82GpioIrq = this.Config<bool>("TLSR82_GPIO_IRQ")
                .Prompt("Tlsr82 gpio interrupt enable")
                .Default(false);

            Tlsr82GpioValidation = this.Config<bool>("TLSR82_GPIO_VALIDATION")
                .Prompt("Tlsr82 gpio validation enable")
                .Default(false)
                .Help("If enable this config, when config the gpio as multiplex function,\nfunction tlsr82_gpio_cfg_check() can be used to check whether the\ngpio can be configured be this multiplex function. But this function\nneed more flash space.");

            if (Symbols.DebugGpioInfo.Value)
            {
                Tlsr82GpioDumpregs = this.Config<bool>("TLSR82_GPIO_DUMPREGS")
                    .Prompt("Tlsr82 gpio dump registers enable")
                    .Default(false)
                    .Help("If enable this config, developer can call tlsr82_gpio_dumpregs() to\ndump all the gpio registers.");
            }
        }

        Tlsr82I2c = this.Config<bool>("TLSR82_I2C", isMenu: true)
            .Prompt("I2C Configuration")
            .Default(false);

        Tlsr82Spi = this.Config<bool>("TLSR82_SPI", isMenu: true)
            .Prompt("SPI Configuration")
            .Default(false);

        if (Tlsr82Spi.Value)
        {
            Tlsr82SpiConsole = this.Config<bool>("TLSR82_SPI_CONSOLE")
                .Prompt("TLSR82 SPI as console output")
                .Default(false)
                .Help("This configuration will enable the spi as the console output\n(printf), input function is not implemented in current code.\nThis is a useful debug option, because some tc32 architecture chips\nonly have one uart, another debug log output channel is needed\nwhen the only uart is used for doing other things.");

            Tlsr82SpiSyslog = this.Config<bool>("TLSR82_SPI_SYSLOG")
                .Prompt("TLSR82 SPI as syslog output")
                .Default(false)
                .Help("This configuration will enable the spi as the syslog output\nchannel (syslog). This is a useful debug option, because some tc32\narchitecture chips only have one uart, another debug log output\nchannel is needed when the only uart is used for doing other things.");
        }

        Tlsr82Usb = this.Config<bool>("TLSR82_USB", isMenu: true)
            .Prompt("USB Configuration")
            .Default(false);

        Tlsr82Pwm = this.Config<bool>("TLSR82_PWM", isMenu: true)
            .Prompt("PWM Configuration")
            .Default(false);

        if (Tlsr82Pwm.Value)
        {
            Tlsr82Pwm0 = this.Config<bool>("TLSR82_PWM0")
                .Prompt("TLSR82 PWM0 Enable")
                .Default(false);
            if (Symbols.Tlsr82Pwm0.Value)
            {
                Symbols.Pwm.Value = true;
            }

            Tlsr82Pwm0Pulsecount = this.Config<bool>("TLSR82_PWM0_PULSECOUNT")
                .Prompt("TLSR82 PWM0 PulseCount Enable")
                .Default(false);
            if (Symbols.Tlsr82Pwm0Pulsecount.Value)
            {
                Symbols.ArchHavePulsecount.Value = true;
                Symbols.Pulsecount.Value = true;
            }

            Tlsr82Pwm1 = this.Config<bool>("TLSR82_PWM1")
                .Prompt("TLSR82 PWM1 Enable")
                .Default(false);
            if (Symbols.Tlsr82Pwm1.Value)
            {
                Symbols.Pwm.Value = true;
            }

            Tlsr82Pwm2 = this.Config<bool>("TLSR82_PWM2")
                .Prompt("TLSR82 PWM2 Enable")
                .Default(false);
            if (Symbols.Tlsr82Pwm2.Value)
            {
                Symbols.Pwm.Value = true;
            }

            Tlsr82Pwm3 = this.Config<bool>("TLSR82_PWM3")
                .Prompt("TLSR82 PWM3 Enable")
                .Default(false);
            if (Symbols.Tlsr82Pwm3.Value)
            {
                Symbols.Pwm.Value = true;
            }

            Tlsr82Pwm4 = this.Config<bool>("TLSR82_PWM4")
                .Prompt("TLSR82 PWM4 Enable")
                .Default(false);
            if (Symbols.Tlsr82Pwm4.Value)
            {
                Symbols.Pwm.Value = true;
            }

            Tlsr82Pwm5 = this.Config<bool>("TLSR82_PWM5")
                .Prompt("TLSR82 PWM5 Enable")
                .Default(false);
            if (Symbols.Tlsr82Pwm5.Value)
            {
                Symbols.Pwm.Value = true;
            }
        }

        Tlsr82Audio = this.Config<bool>("TLSR82_AUDIO", isMenu: true)
            .Prompt("AUDIO Configuration")
            .Default(false);

        Tlsr82Qedc = this.Config<bool>("TLSR82_QEDC", isMenu: true)
            .Prompt("QEDE Configuration")
            .Default(false);

        Tlsr82Medc = this.Config<bool>("TLSR82_MEDC", isMenu: true)
            .Prompt("MEDC Configuration")
            .Default(false);

        Tlsr82Adc = this.Config<bool>("TLSR82_ADC", isMenu: true)
            .Prompt("ADC Configuration")
            .Default(false);

        if (Tlsr82Adc.Value)
        {
            Tlsr82AdcCali = this.Config<bool>("TLSR82_ADC_CALI")
                .Prompt("TLSR82 Adc calibration enable")
                .Default(false)
                .Help("When enable the adc calibration, adc driver will read the calibration\nparameters stored in the flash during initialization and use these\nparameters to calibrate the sample value.");

            Tlsr82AdcCaliParaAddr = this.Config<Hex>("TLSR82_ADC_CALI_PARA_ADDR")
                .Default(static () => RuleValue.From("0x3fff8"), when: () => Tlsr82AdcCali.Value)
                .Help("This is the adc calibration parameters address, this address must be\nequal to the address defined in production tools.");

            Tlsr82AdcChan0 = this.Config<bool>("TLSR82_ADC_CHAN0")
                .Prompt("TLSR82 Adc channel 0 enable")
                .Default(false);

            Tlsr82AdcChan1 = this.Config<bool>("TLSR82_ADC_CHAN1")
                .Prompt("TLSR82 Adc channel 1 enable")
                .Default(false);

            Tlsr82AdcChan2 = this.Config<bool>("TLSR82_ADC_CHAN2")
                .Prompt("TLSR82 Adc channel 2 enable")
                .Default(false);

            Tlsr82AdcVbat = this.Config<bool>("TLSR82_ADC_VBAT")
                .Prompt("TLSR82 Adc channel Vbat enable")
                .Default(false);

            Tlsr82AdcFiltNum = this.Config<int>("TLSR82_ADC_FILT_NUM")
                .Prompt("TLSR82 Adc filter average number")
                .Default(4)
                .Help("This number determines the average number during sampling, driver will\nremove max and min sample values and calculate the average of the\nremaining values as the last sample value.\nNote: This number must be multiple of 4.");
        }

        Tlsr82Lpcomp = this.Config<bool>("TLSR82_LPCOMP", isMenu: true)
            .Prompt("LPCOMP Configuration")
            .Default(false);

        Tlsr82Pke = this.Config<bool>("TLSR82_PKE", isMenu: true)
            .Prompt("PKE Configuration")
            .Default(false);

        Tlsr82Aes = this.Config<bool>("TLSR82_AES", isMenu: true)
            .Prompt("AES Configuration")
            .Default(false);
        if (Symbols.Tlsr82Aes.Value)
        {
            Symbols.Crypto.Value = true;
            Symbols.CryptoAes.Value = true;
        }

        Tlsr82Rng = this.Config<bool>("TLSR82_RNG", isMenu: true)
            .Prompt("RNG Configuration")
            .Default(false);

        Tlsr82Pta = this.Config<bool>("TLSR82_PTA", isMenu: true)
            .Prompt("PTA Configuration")
            .Default(false);

        if (Symbols.Mtd.Value)
        {
            Tlsr82Flash = this.Config<bool>("TLSR82_FLASH", isMenu: true)
                .Prompt("FLASH Configuration")
                .Default(false);
            if (Symbols.Tlsr82Flash.Value)
            {
                Symbols.MtdByteWrite.Value = true;
            }
        }

        if (Tlsr82Flash.Value)
        {
            Tlsr82FlashFsOffset = this.Config<Hex>("TLSR82_FLASH_FS_OFFSET")
                .Prompt("Start address of flash used by the file system")
                .Default(static () => RuleValue.From("0x00060000"))
                .Help("This value is the start address of flash used by the file system,\ntherefore, this value must be larger than the end of code address.");

            Tlsr82FlashFsSize = this.Config<Hex>("TLSR82_FLASH_FS_SIZE")
                .Prompt("Size of flash used by the file system")
                .Default(static () => RuleValue.From("0x20000"))
                .Help("This value is the size of flash used by the file system, therefore,\nTLSR82_FLASH_FS_SIZE + TLSR82_FLASH_FS_OFFSET must less than the\nboundary address of flash.");

            if (Symbols.MtdByteWrite.Value)
            {
                Tlsr82FlashWriteBuffer = this.Config<bool>("TLSR82_FLASH_WRITE_BUFFER")
                    .Prompt("Enable the flash byte write buffer")
                    .Default(false)
                    .Help("When enable this config, the flash byte write operation will write the\ndata to a middle buffer and then write the flash using this buffer to\navoid the data buffer passed by apps is at flash. The flash not support\nread during writing.");
            }

            if (Tlsr82FlashWriteBuffer.Value)
            {
                Tlsr82FlashWriteBufferSize = this.Config<int>("TLSR82_FLASH_WRITE_BUFFER_SIZE")
                    .Prompt("Flash byte write buffer size")
                    .Default(40)
                    .Range(static () => RuleValue.From("16"), static () => RuleValue.From("256"))
                    .Help("Flash byte write buffer size, the larger this size, the higher byte write\nefficiency.");
            }

            Tlsr82FlashProtect = this.Config<bool>("TLSR82_FLASH_PROTECT")
                .Prompt("Flash erase/write protect enable")
                .Default(false)
                .Help("When enable this config, application can use ioctl(fd, MTDIOC_PROTECT/\nMTDIOC_UNPROTECT, arg) to protect or unprotect the flash. The protect\nand unprotect operations cost several millisecond, be careful to use it\nif the application has performance requirements.");

            Tlsr82FlashCali = this.Config<bool>("TLSR82_FLASH_CALI")
                .Prompt("Flash voltage calibration enable")
                .Default(false)
                .Help("When enable the flash calibration, flash driver will read the calibration\nparameters stored in the flash during initialization and use these\nparameters to calibrate the flash voltage.");

            if (Tlsr82FlashCali.Value)
            {
                Tlsr82FlashCaliParaAddr = this.Config<Hex>("TLSR82_FLASH_CALI_PARA_ADDR")
                    .Prompt("Flash voltage calibration address")
                    .Default(static () => RuleValue.From("0x3ffd0"))
                    .Help("This is the flash calibration parameters address, this address must be\nequal to the address defined in production tools.");
            }

            Tlsr82FlashTest = this.Config<bool>("TLSR82_FLASH_TEST")
                .Prompt("Enable the flash test when initializing")
                .Default(false)
                .Help("When enable this config, the flash test function will execute when\nthe flash initializing. This config is useful to debug the flash\nproblem.");
        }
    }
}
