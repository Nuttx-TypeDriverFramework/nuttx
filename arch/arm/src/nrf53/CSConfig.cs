using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Arch.Arm.Src.Nrf53;

internal sealed class Nrf53Menu : Menu
{
    public enum NRF53ChipSelection { Nrf5340 }
    public enum NRF5340CoreSelection { Cpuapp, Cpunet }
    public Choice<NRF53ChipSelection> SelectedNRF53ChipSelection { get; private set; } = null!;
    public Config<bool> Nrf53Appcore { get; private set; } = null!;
    public Config<bool> Nrf53Netcore { get; private set; } = null!;
    public Choice<NRF5340CoreSelection> SelectedNRF5340CoreSelection { get; private set; } = null!;
    public Config<bool> Nrf53CpuappMemRam512 { get; private set; } = null!;
    public Config<Hex> Nrf53CpuappMemRamSize { get; private set; } = null!;
    public Config<bool> Nrf53CpunetMemRam64 { get; private set; } = null!;
    public Config<Hex> Nrf53CpunetMemRamSize { get; private set; } = null!;
    public Config<bool> Nrf53CpuappMemFlash1024 { get; private set; } = null!;
    public Config<Hex> Nrf53CpuappMemFlashSize { get; private set; } = null!;
    public Config<bool> Nrf53CpunetMemFlash256 { get; private set; } = null!;
    public Config<Hex> Nrf53CpunetMemFlashSize { get; private set; } = null!;
    public Config<bool> Nrf53NetBoot { get; private set; } = null!;
    public Config<bool> Nrf53NetPowerOnBoot { get; private set; } = null!;
    public Config<bool> Nrf53NetGpioAllowAll { get; private set; } = null!;
    public Config<bool> Nrf53EnableApprotect { get; private set; } = null!;
    public Config<bool> Nrf53HaveUart1 { get; private set; } = null!;
    public Config<bool> Nrf53HaveGpiote1 { get; private set; } = null!;
    public Config<bool> Nrf53HavePwm { get; private set; } = null!;
    public Config<bool> Nrf53HaveSaadc { get; private set; } = null!;
    public Config<bool> Nrf53HaveI2c123 { get; private set; } = null!;
    public Config<bool> Nrf53HaveSpi1234 { get; private set; } = null!;
    public Config<bool> Nrf53HaveHfclk192m { get; private set; } = null!;
    public Config<bool> Nrf53HaveQspi { get; private set; } = null!;
    public Config<bool> Nrf53I2cMaster { get; private set; } = null!;
    public Config<bool> Nrf53SpiMaster { get; private set; } = null!;
    public Config<bool> Nrf53Ipc { get; private set; } = null!;
    public Config<bool> Nrf53Uart { get; private set; } = null!;
    public Config<bool> Nrf53Timer { get; private set; } = null!;
    public Config<bool> Nrf53Pwm { get; private set; } = null!;
    public Config<bool> Nrf53Rtc { get; private set; } = null!;
    public Config<bool> Nrf53Qdec { get; private set; } = null!;
    public Nrf53NRF53PeripheralSelectionMenu NRF53PeripheralSelection { get; private set; } = null!;
    public Nrf53ClockConfigurationMenu ClockConfiguration { get; private set; } = null!;
    public Nrf53SystemTimerMenu SystemTimer { get; private set; } = null!;
    public Config<bool> Nrf53FlashPrefetch { get; private set; } = null!;
    public Config<bool> Nrf53Progmem { get; private set; } = null!;
    public Nrf53GpioInterruptConfigurationMenu GpioInterruptConfiguration { get; private set; } = null!;
    public Nrf53PwmConfigurationMenu PwmConfiguration { get; private set; } = null!;
    public Nrf53SaadcConfigurationMenu SaadcConfiguration { get; private set; } = null!;
    public Nrf53SpiConfigurationMenu SpiConfiguration { get; private set; } = null!;
    public Nrf53I2cMasterConfigurationMenu I2cMasterConfiguration { get; private set; } = null!;
    public Nrf53QspiConfigurationMenu QspiConfiguration { get; private set; } = null!;
    public Config<bool> Nrf53Qdec0 { get; private set; } = null!;
    public Config<bool> Nrf53Qdec1 { get; private set; } = null!;
    public Config<bool> Nrf53QencoderIndex { get; private set; } = null!;
    public Config<bool> Nrf53SoftdeviceController { get; private set; } = null!;
    public Config<int> Nrf53SdcClockAccuracy { get; private set; } = null!;
    public Config<int> Nrf53SdcPeripheralCount { get; private set; } = null!;
    public Config<int> Nrf53SdcMaxCount { get; private set; } = null!;
    public Config<bool> Nrf53SdcAdvertising { get; private set; } = null!;
    public Config<bool> Nrf53SdcScanning { get; private set; } = null!;
    public Config<int> Nrf53SdcScanBufferCount { get; private set; } = null!;
    public Config<bool> Nrf53SdcLe2mPhy { get; private set; } = null!;
    public Config<bool> Nrf53SdcLeCodedPhy { get; private set; } = null!;
    public Config<bool> Nrf53SdcDle { get; private set; } = null!;
    public Config<bool> Nrf53SdcFicrStaticAddr { get; private set; } = null!;
    public Config<Hex> Nrf53SdcPubAddr { get; private set; } = null!;

    internal Nrf53Menu()
    {
        this.Comment("nRF53 Configuration Options");

        if (Symbols.ArchChipNrf53.Value)
        {
            SelectedNRF53ChipSelection = this.Choice<NRF53ChipSelection>(choice =>
            {
                choice.Prompt("nRF53 Chip Selection");
                choice.Default(NRF53ChipSelection.Nrf5340);

                choice.Option(NRF53ChipSelection.Nrf5340, "ARCH_CHIP_NRF5340", "nRF5340");
                if (choice.Is(NRF53ChipSelection.Nrf5340))
                {
                    Symbols.Nrf53CpuappMemFlash1024.Value = true;
                    Symbols.Nrf53CpuappMemRam512.Value = true;
                    Symbols.Nrf53CpunetMemFlash256.Value = true;
                    Symbols.Nrf53CpunetMemRam64.Value = true;
                }
            });
        }

        Nrf53Appcore = this.Config<bool>("NRF53_APPCORE")
            .Default(false);
        if (Symbols.Nrf53Appcore.Value)
        {
            Symbols.ArmHaveDsp.Value = true;
            Symbols.ArchHaveFpu.Value = true;
            Symbols.Nrf53HavePwm.Value = true;
            Symbols.Nrf53HaveGpiote1.Value = true;
            Symbols.Nrf53HaveSaadc.Value = true;
            Symbols.Nrf53HaveUart1.Value = true;
            Symbols.Nrf53HaveI2c123.Value = true;
            Symbols.Nrf53HaveSpi1234.Value = true;
            Symbols.Nrf53HaveHfclk192m.Value = true;
            Symbols.Nrf53HaveQspi.Value = true;
        }

        Nrf53Netcore = this.Config<bool>("NRF53_NETCORE")
            .Default(false);

        if (SelectedNRF53ChipSelection.Is(NRF53ChipSelection.Nrf5340))
        {
            SelectedNRF5340CoreSelection = this.Choice<NRF5340CoreSelection>(choice =>
            {
                choice.Prompt("nRF5340 Core Selection");
                choice.Default(NRF5340CoreSelection.Cpuapp);

                choice.Option(NRF5340CoreSelection.Cpuapp, "ARCH_CHIP_NRF5340_CPUAPP", "nRF53 App core");
                if (choice.Is(NRF5340CoreSelection.Cpuapp))
                {
                    Symbols.Nrf53Appcore.Value = true;
                }

                choice.Option(NRF5340CoreSelection.Cpunet, "ARCH_CHIP_NRF5340_CPUNET", "nRF53 Net core");
                if (choice.Is(NRF5340CoreSelection.Cpunet))
                {
                    Symbols.Nrf53Netcore.Value = true;
                }
            });
        }

        Nrf53CpuappMemRam512 = this.Config<bool>("NRF53_CPUAPP_MEM_RAM_512")
            .Default(false);

        Nrf53CpuappMemRamSize = this.Config<Hex>("NRF53_CPUAPP_MEM_RAM_SIZE")
            .Default(static () => RuleValue.From("0x080000"), when: () => Nrf53CpuappMemRam512.Value);

        Nrf53CpunetMemRam64 = this.Config<bool>("NRF53_CPUNET_MEM_RAM_64")
            .Default(false);

        Nrf53CpunetMemRamSize = this.Config<Hex>("NRF53_CPUNET_MEM_RAM_SIZE")
            .Default(static () => RuleValue.From("0x008000"), when: () => Nrf53CpunetMemRam64.Value);

        Nrf53CpuappMemFlash1024 = this.Config<bool>("NRF53_CPUAPP_MEM_FLASH_1024")
            .Default(false);

        Nrf53CpuappMemFlashSize = this.Config<Hex>("NRF53_CPUAPP_MEM_FLASH_SIZE")
            .Default(static () => RuleValue.From("0x100000"), when: () => Nrf53CpuappMemFlash1024.Value);

        Nrf53CpunetMemFlash256 = this.Config<bool>("NRF53_CPUNET_MEM_FLASH_256")
            .Default(false);

        Nrf53CpunetMemFlashSize = this.Config<Hex>("NRF53_CPUNET_MEM_FLASH_SIZE")
            .Default(static () => RuleValue.From("0x040000"), when: () => Nrf53CpunetMemFlash256.Value);

        if (Nrf53Appcore.Value)
        {
            Nrf53NetBoot = this.Config<bool>("NRF53_NET_BOOT")
                .Prompt("nRF53 Net core configuration")
                .Default(true);

            if (Nrf53NetBoot.Value)
            {
                Nrf53NetPowerOnBoot = this.Config<bool>("NRF53_NET_POWER_ON_BOOT")
                    .Prompt("nRF53 Power Net core on App core boot")
                    .Default(true);

                Nrf53NetGpioAllowAll = this.Config<bool>("NRF53_NET_GPIO_ALLOW_ALL")
                    .Prompt("nRF53 allow all GPIO for Net core")
                    .Default(true);
            }
        }

        Nrf53EnableApprotect = this.Config<bool>("NRF53_ENABLE_APPROTECT")
            .Prompt("nRF53 enable APPROTECT")
            .Default(false);

        Nrf53HaveUart1 = this.Config<bool>("NRF53_HAVE_UART1")
            .Default(false);

        Nrf53HaveGpiote1 = this.Config<bool>("NRF53_HAVE_GPIOTE1")
            .Default(false);

        Nrf53HavePwm = this.Config<bool>("NRF53_HAVE_PWM")
            .Default(false);

        Nrf53HaveSaadc = this.Config<bool>("NRF53_HAVE_SAADC")
            .Default(false);

        Nrf53HaveI2c123 = this.Config<bool>("NRF53_HAVE_I2C123")
            .Default(false);

        Nrf53HaveSpi1234 = this.Config<bool>("NRF53_HAVE_SPI1234")
            .Default(false);

        Nrf53HaveHfclk192m = this.Config<bool>("NRF53_HAVE_HFCLK192M")
            .Default(false);

        Nrf53HaveQspi = this.Config<bool>("NRF53_HAVE_QSPI")
            .Default(false);

        Nrf53I2cMaster = this.Config<bool>("NRF53_I2C_MASTER")
            .Default(false);

        Nrf53SpiMaster = this.Config<bool>("NRF53_SPI_MASTER")
            .Default(false);

        Nrf53Ipc = this.Config<bool>("NRF53_IPC")
            .Default(static () => Symbols.Rptun.Value);

        Nrf53Uart = this.Config<bool>("NRF53_UART")
            .Default(false);

        Nrf53Timer = this.Config<bool>("NRF53_TIMER")
            .Default(false);

        Nrf53Pwm = this.Config<bool>("NRF53_PWM")
            .Default(false);

        Nrf53Rtc = this.Config<bool>("NRF53_RTC")
            .Default(false);

        Nrf53Qdec = this.Config<bool>("NRF53_QDEC")
            .Default(false);

        NRF53PeripheralSelection = this.Add(new Nrf53NRF53PeripheralSelectionMenu());

        ClockConfiguration = this.Add(new Nrf53ClockConfigurationMenu());

        SystemTimer = this.Add(new Nrf53SystemTimerMenu());

        if (Nrf53Netcore.Value)
        {
            Nrf53FlashPrefetch = this.Config<bool>("NRF53_FLASH_PREFETCH")
                .Prompt("Enable FLASH Pre-fetch")
                .Default(false)
                .Help("Enable FLASH prefetch");
        }

        Nrf53Progmem = this.Config<bool>("NRF53_PROGMEM")
            .Prompt("FLASH program memory")
            .Default(false)
            .Help("Enable support FLASH interfaces as defined in include/nuttx/progmem.h");
        if (Symbols.Nrf53Progmem.Value)
        {
            Symbols.ArchHaveProgmem.Value = true;
        }

        GpioInterruptConfiguration = this.Add(new Nrf53GpioInterruptConfigurationMenu());

        PwmConfiguration = this.Add(new Nrf53PwmConfigurationMenu());

        SaadcConfiguration = this.Add(new Nrf53SaadcConfigurationMenu());

        SpiConfiguration = this.Add(new Nrf53SpiConfigurationMenu());

        I2cMasterConfiguration = this.Add(new Nrf53I2cMasterConfigurationMenu());

        QspiConfiguration = this.Add(new Nrf53QspiConfigurationMenu());

        Nrf53Qdec0 = this.Config<bool>("NRF53_QDEC0")
            .Prompt("Qencoder 0 (QDEC0) support")
            .Default(false)
            .Help("Enable Qencoder 0 support.");
        if (Symbols.Nrf53Qdec0.Value)
        {
            Symbols.Nrf53Qdec.Value = true;
        }

        Nrf53Qdec1 = this.Config<bool>("NRF53_QDEC1")
            .Prompt("Qencoder 1 (QDEC1) support")
            .Default(false)
            .Help("Enable Qencoder 1 support.");
        if (Symbols.Nrf53Qdec1.Value)
        {
            Symbols.Nrf53Qdec.Value = true;
        }

        if (Symbols.Nrf53Gpiote.Value && Nrf53Qdec.Value)
        {
            Nrf53QencoderIndex = this.Config<bool>("NRF53_QENCODER_INDEX")
                .Prompt("Enable QDEC index pin support")
                .Default(false)
                .Help("Enable index/Z channel support for quadrature encoder.\nUses a GPIO interrupt to detect index pulses and reset\nposition to configured index value. Requires one GPIOTE\nchannel for interrupt detection.");
        }

        if (Symbols.AllowBsdnordicComponents.Value)
        {
            if (Nrf53Netcore.Value)
            {
                Nrf53SoftdeviceController = this.Config<bool>("NRF53_SOFTDEVICE_CONTROLLER", isMenu: true)
                    .Prompt("SoftDevice Controller")
                    .Help("This enables use of Nordic SoftDevice controller\n(SDC). It is a library version of a subset of\nfull SoftDevice, which only includes the BLE\ncontroller implementation.\n\nIt makes use of RTC0, TIMER0 and RADIO so\nthese will be unavailable for direct use by user.\nIt also makes use of DPPI channel range 0-13.");
                if (Symbols.Nrf53SoftdeviceController.Value)
                {
                    Symbols.ArchRamvectors.Value = true;
                    Symbols.ArchIrqprio.Value = true;
                    Symbols.Crypto.Value = true;
                    Symbols.CryptoRandomPool.Value = true;
                    Symbols.Nrf53UseLfclk.Value = true;
                }
            }
        }

        if (Nrf53SoftdeviceController.Value)
        {
            Nrf53SdcClockAccuracy = this.Config<int>("NRF53_SDC_CLOCK_ACCURACY")
                .Prompt("Clock Accuracy [PPM]")
                .Default(250)
                .Help("Select the clock accuracy depending on the chosen low-frequency clock\nsource");

            Nrf53SdcPeripheralCount = this.Config<int>("NRF53_SDC_PERIPHERAL_COUNT")
                .Prompt("Number of peripheral roles to support (also central)")
                .Default(1)
                .Help("This controls how many peripheral connections will be supported. It also\ndetermines the number of central roles from the following:\n\nCENTRAL_ROLES = CONFIG_BLUETOOTH_MAX_CONN - NRF53_SDC_PERIPHERAL_COUNT\nor\nCENTRAL_ROLES = NRF53_SDC_MAX_COUNT - NRF53_SDC_PERIPHERAL_COUNT\n\nSo by choosing these two variables you can control both capabilities.");

            if (!Symbols.NetBluetooth.Value)
            {
                Nrf53SdcMaxCount = this.Config<int>("NRF53_SDC_MAX_COUNT")
                    .Prompt("Maximum number of roles to support")
                    .Default(1);
            }

            Nrf53SdcAdvertising = this.Config<bool>("NRF53_SDC_ADVERTISING")
                .Prompt("Support advertising")
                .Default(true);

            Nrf53SdcScanning = this.Config<bool>("NRF53_SDC_SCANNING")
                .Prompt("Support scanning")
                .Default(true);

            if (Nrf53SdcScanning.Value)
            {
                Nrf53SdcScanBufferCount = this.Config<int>("NRF53_SDC_SCAN_BUFFER_COUNT")
                    .Prompt("Scanning buffer count")
                    .Default(3)
                    .Help("The minimum allowed number of buffers is 2.");
            }

            Nrf53SdcLe2mPhy = this.Config<bool>("NRF53_SDC_LE_2M_PHY")
                .Prompt("Support LE 2M PHY")
                .Default(true);

            if (Symbols.Nrf53SdcMultirole.Raw)
            {
                Nrf53SdcLeCodedPhy = this.Config<bool>("NRF53_SDC_LE_CODED_PHY")
                    .Prompt("Support LE Coded PHY")
                    .Default(static () => Symbols.ArchChipNrf53840.Raw);
            }

            Nrf53SdcDle = this.Config<bool>("NRF53_SDC_DLE")
                .Prompt("Support Data Length Extension (DLE)")
                .Default(true);

            Nrf53SdcFicrStaticAddr = this.Config<bool>("NRF53_SDC_FICR_STATIC_ADDR")
                .Prompt("Configure factory generated static random address")
                .Default(false);

            Nrf53SdcPubAddr = this.Config<Hex>("NRF53_SDC_PUB_ADDR")
                .Prompt("Configure BT public address")
                .Default(static () => RuleValue.From("0x0000000000"));
        }
    }
}

internal sealed class Nrf53NRF53PeripheralSelectionMenu : Menu
{
    public Config<bool> Nrf53Gpiote { get; private set; } = null!;
    public Config<bool> Nrf53I2c0Master { get; private set; } = null!;
    public Config<bool> Nrf53I2c1Master { get; private set; } = null!;
    public Config<bool> Nrf53I2c2Master { get; private set; } = null!;
    public Config<bool> Nrf53I2c3Master { get; private set; } = null!;
    public Config<bool> Nrf53Spi0Master { get; private set; } = null!;
    public Config<bool> Nrf53Spi1Master { get; private set; } = null!;
    public Config<bool> Nrf53Spi2Master { get; private set; } = null!;
    public Config<bool> Nrf53Spi3Master { get; private set; } = null!;
    public Config<bool> Nrf53Spi4Master { get; private set; } = null!;
    public Config<bool> Nrf53Uart0 { get; private set; } = null!;
    public Config<bool> Nrf53Uart1 { get; private set; } = null!;
    public Config<bool> Nrf53Qspi { get; private set; } = null!;
    public Config<bool> Nrf53Timer0 { get; private set; } = null!;
    public Config<bool> Nrf53Timer1 { get; private set; } = null!;
    public Config<bool> Nrf53Timer2 { get; private set; } = null!;
    public Config<bool> Nrf53Pwm0 { get; private set; } = null!;
    public Config<bool> Nrf53Pwm1 { get; private set; } = null!;
    public Config<bool> Nrf53Pwm2 { get; private set; } = null!;
    public Config<bool> Nrf53Saadc { get; private set; } = null!;
    public Config<bool> Nrf53Rtc0 { get; private set; } = null!;
    public Config<bool> Nrf53Rtc1 { get; private set; } = null!;
    public Config<bool> Nrf53Usbdev { get; private set; } = null!;

    internal Nrf53NRF53PeripheralSelectionMenu() : base("nRF53 Peripheral Selection")
    {
        Nrf53Gpiote = this.Config<bool>("NRF53_GPIOTE")
            .Prompt("GPIOTE (GPIO interrupts)")
            .Default(false);

        Nrf53I2c0Master = this.Config<bool>("NRF53_I2C0_MASTER")
            .Prompt("I2C0 Master")
            .Default(false);
        if (Symbols.Nrf53I2c0Master.Value)
        {
            Symbols.Nrf53I2cMaster.Value = true;
        }

        if (Symbols.Nrf53HaveI2c123.Value)
        {
            Nrf53I2c1Master = this.Config<bool>("NRF53_I2C1_MASTER")
                .Prompt("I2C1 Master")
                .Default(false);
            if (Symbols.Nrf53I2c1Master.Value)
            {
                Symbols.Nrf53I2cMaster.Value = true;
            }
        }

        if (Symbols.Nrf53HaveI2c123.Value)
        {
            Nrf53I2c2Master = this.Config<bool>("NRF53_I2C2_MASTER")
                .Prompt("I2C2 Master")
                .Default(false);
            if (Symbols.Nrf53I2c2Master.Value)
            {
                Symbols.Nrf53I2cMaster.Value = true;
            }
        }

        if (Symbols.Nrf53HaveI2c123.Value)
        {
            Nrf53I2c3Master = this.Config<bool>("NRF53_I2C3_MASTER")
                .Prompt("I2C3 Master")
                .Default(false);
            if (Symbols.Nrf53I2c3Master.Value)
            {
                Symbols.Nrf53I2cMaster.Value = true;
            }
        }

        Nrf53Spi0Master = this.Config<bool>("NRF53_SPI0_MASTER")
            .Prompt("SPI0 Master")
            .Default(false);
        if (Symbols.Nrf53Spi0Master.Value)
        {
            Symbols.Nrf53SpiMaster.Value = true;
        }

        if (Symbols.Nrf53HaveSpi1234.Value)
        {
            Nrf53Spi1Master = this.Config<bool>("NRF53_SPI1_MASTER")
                .Prompt("SPI1 Master")
                .Default(false);
            if (Symbols.Nrf53Spi1Master.Value)
            {
                Symbols.Nrf53SpiMaster.Value = true;
            }

            Nrf53Spi2Master = this.Config<bool>("NRF53_SPI2_MASTER")
                .Prompt("SPI2 Master")
                .Default(false);
            if (Symbols.Nrf53Spi2Master.Value)
            {
                Symbols.Nrf53SpiMaster.Value = true;
            }

            Nrf53Spi3Master = this.Config<bool>("NRF53_SPI3_MASTER")
                .Prompt("SPI3 Master")
                .Default(false);
            if (Symbols.Nrf53Spi3Master.Value)
            {
                Symbols.Nrf53SpiMaster.Value = true;
            }

            Nrf53Spi4Master = this.Config<bool>("NRF53_SPI4_MASTER")
                .Prompt("SPI4 Master")
                .Default(false);
            if (Symbols.Nrf53Spi4Master.Value)
            {
                Symbols.Nrf53SpiMaster.Value = true;
            }
        }

        Nrf53Uart0 = this.Config<bool>("NRF53_UART0")
            .Prompt("UART0")
            .Default(false);
        if (Symbols.Nrf53Uart0.Value)
        {
            Symbols.Uart0Serialdriver.Value = true;
            Symbols.Nrf53Uart.Value = true;
        }

        if (Symbols.Nrf53HaveUart1.Value)
        {
            Nrf53Uart1 = this.Config<bool>("NRF53_UART1")
                .Prompt("UART1")
                .Default(false);
            if (Symbols.Nrf53Uart1.Value)
            {
                Symbols.Uart1Serialdriver.Value = true;
                Symbols.Nrf53Uart.Value = true;
            }
        }

        if (Symbols.Nrf53HaveQspi.Value)
        {
            Nrf53Qspi = this.Config<bool>("NRF53_QSPI")
                .Prompt("QSPI")
                .Default(false);
        }

        if (!Symbols.Nrf53SoftdeviceController.Value)
        {
            Nrf53Timer0 = this.Config<bool>("NRF53_TIMER0")
                .Prompt("TIMER0")
                .Default(false);
            if (Symbols.Nrf53Timer0.Value)
            {
                Symbols.Nrf53Timer.Value = true;
            }
        }

        Nrf53Timer1 = this.Config<bool>("NRF53_TIMER1")
            .Prompt("TIMER1")
            .Default(false);
        if (Symbols.Nrf53Timer1.Value)
        {
            Symbols.Nrf53Timer.Value = true;
        }

        Nrf53Timer2 = this.Config<bool>("NRF53_TIMER2")
            .Prompt("TIMER2");
        if (Symbols.Nrf53Timer2.Value)
        {
            Symbols.Nrf53Timer.Value = true;
        }

        Nrf53Pwm0 = this.Config<bool>("NRF53_PWM0")
            .Prompt("PWM0")
            .Default(false);
        if (Symbols.Nrf53Pwm0.Value)
        {
            Symbols.Nrf53Pwm.Value = true;
        }

        Nrf53Pwm1 = this.Config<bool>("NRF53_PWM1")
            .Prompt("PWM1")
            .Default(false);
        if (Symbols.Nrf53Pwm1.Value)
        {
            Symbols.Nrf53Pwm.Value = true;
        }

        Nrf53Pwm2 = this.Config<bool>("NRF53_PWM2")
            .Prompt("PWM2")
            .Default(false);
        if (Symbols.Nrf53Pwm2.Value)
        {
            Symbols.Nrf53Pwm.Value = true;
        }

        Nrf53Saadc = this.Config<bool>("NRF53_SAADC")
            .Prompt("SAADC")
            .Default(false);

        if (!Symbols.Nrf53SoftdeviceController.Value)
        {
            Nrf53Rtc0 = this.Config<bool>("NRF53_RTC0")
                .Prompt("RTC0")
                .Default(false);
            if (Symbols.Nrf53Rtc0.Value)
            {
                Symbols.Nrf53Rtc.Value = true;
            }
        }

        Nrf53Rtc1 = this.Config<bool>("NRF53_RTC1")
            .Prompt("RTC1")
            .Default(false);
        if (Symbols.Nrf53Rtc1.Value)
        {
            Symbols.Nrf53Rtc.Value = true;
        }

        if (Symbols.Nrf53HfclkXtal.Value)
        {
            Nrf53Usbdev = this.Config<bool>("NRF53_USBDEV")
                .Prompt("USB Device")
                .Default(false);
            if (Symbols.Nrf53Usbdev.Value)
            {
                Symbols.Usbdev.Value = true;
            }
        }
    }
}

internal sealed class Nrf53ClockConfigurationMenu : Menu
{
    public enum LfclkSource { Xtal, Rc, Synth }
    public enum Hfclk192mSource { Value192, Value96, Value48 }
    public Config<bool> Nrf53HfclkXtal { get; private set; } = null!;
    public Config<bool> Nrf53UseLfclk { get; private set; } = null!;
    public Choice<LfclkSource> SelectedLfclkSource { get; private set; } = null!;
    public Config<bool> Nrf53UseHfclk192m { get; private set; } = null!;
    public Choice<Hfclk192mSource> SelectedHfclk192mSource { get; private set; } = null!;
    public Config<bool> Nrf53OscillatorLfxo { get; private set; } = null!;

    internal Nrf53ClockConfigurationMenu() : base("Clock Configuration")
    {
        Nrf53HfclkXtal = this.Config<bool>("NRF53_HFCLK_XTAL")
            .Prompt("Enable HFCLK from external crystal")
            .Default(false)
            .Help("If the board includes an external high-frequency crystal, enable this\noption to supply the HFCLK. If this option is disabled, the internal\noscillator will be used.\nNote that the RADIO peripheral requires the HFCLK to be used.");

        Nrf53UseLfclk = this.Config<bool>("NRF53_USE_LFCLK")
            .Prompt("Enable LFCLK")
            .Default(false)
            .Help("Enable low-frequency clock.");

        if (Nrf53UseLfclk.Value)
        {
            SelectedLfclkSource = this.Choice<LfclkSource>(choice =>
            {
                choice.Prompt("LFCLK source");
                choice.Default(LfclkSource.Xtal);

                choice.Option(LfclkSource.Xtal, "NRF53_LFCLK_XTAL", "External 32.768Khz crystal");

                choice.Option(LfclkSource.Rc, "NRF53_LFCLK_RC", "Internal RC oscillator");

                choice.Option(LfclkSource.Synth, "NRF53_LFCLK_SYNTH", "Synthesized from HFCLK");
            });
        }

        if (Symbols.Nrf53HaveHfclk192m.Value)
        {
            Nrf53UseHfclk192m = this.Config<bool>("NRF53_USE_HFCLK192M")
                .Prompt("Enable HFCLK192M")
                .Default(false)
                .Help("Enable HFCLK192M clock.");
        }

        if (Nrf53UseHfclk192m.Value)
        {
            SelectedHfclk192mSource = this.Choice<Hfclk192mSource>(choice =>
            {
                choice.Prompt("HFCLK192M source");
                choice.Default(Hfclk192mSource.Value192);

                choice.Option(Hfclk192mSource.Value192, "NRF53_HFCLK192M_192", "HFCLK192M is 192MHz");

                choice.Option(Hfclk192mSource.Value96, "NRF53_HFCLK192M_96", "HFCLK192M is 96MHz");

                choice.Option(Hfclk192mSource.Value48, "NRF53_HFCLK192M_48", "HFCLK192M is 48MHz");
            });
        }

        if (Symbols.Nrf53Appcore.Value)
        {
            Nrf53OscillatorLfxo = this.Config<bool>("NRF53_OSCILLATOR_LFXO")
                .Prompt("Configure LFXO oscillator")
                .Default(() => SelectedLfclkSource.Is(LfclkSource.Xtal))
                .Help("Configure LFXO oscillator");
        }
    }
}

internal sealed class Nrf53SystemTimerMenu : Menu
{
    public enum SystemTimerSource { Systick, Rtc }
    public Config<bool> Nrf53Systimer { get; private set; } = null!;
    public Choice<SystemTimerSource> SelectedSystemTimerSource { get; private set; } = null!;
    public Config<int> Nrf53SystimerRtcInstance { get; private set; } = null!;

    internal Nrf53SystemTimerMenu() : base("System Timer")
    {
        Nrf53Systimer = this.Config<bool>("NRF53_SYSTIMER")
            .Default(true);

        SelectedSystemTimerSource = this.Choice<SystemTimerSource>(choice =>
        {
            choice.Prompt("System Timer Source");
            choice.Default(SystemTimerSource.Systick);
            choice.Help("Choose which hardware resource will drive NuttX\nsystem time");

            choice.Option(SystemTimerSource.Systick, "NRF53_SYSTIMER_SYSTICK", "SysTick")
                .Help("Use ARM SysTick. It can be used for tickless and\nnon-tickless mode.\n\nNOTE: nrf53 implementation of WFE/WFI involves is\nincompatible with SysTick. This means that if\nyou choose this option, WFE/WFI will not be used\nin idle loop.");
            if (choice.Is(SystemTimerSource.Systick))
            {
                Symbols.TimerArch.Value = true;
                Symbols.Timer.Value = true;
                Symbols.Armv8mSystick.Value = true;
            }

            choice.Option(SystemTimerSource.Rtc, "NRF53_SYSTIMER_RTC", "RTC")
                .Help("Use RTC timer in tickless mode.");
            if (choice.Is(SystemTimerSource.Rtc))
            {
                Symbols.Nrf53Rtc.Value = true;
                Symbols.SchedTickless.Value = true;
                Symbols.SchedTicklessAlarm.Value = true;
                Symbols.Nrf53UseLfclk.Value = true;
            }
        });

        if (SelectedSystemTimerSource.Is(SystemTimerSource.Rtc))
        {
            Nrf53SystimerRtcInstance = this.Config<int>("NRF53_SYSTIMER_RTC_INSTANCE")
                .Prompt("RTC timer instance")
                .Default(0, when: static () => !Symbols.Nrf53SoftdeviceController.Value)
                .Default(1, when: static () => Symbols.Nrf53SoftdeviceController.Value)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("Which RTC instance to use to drive the system timer");
        }
    }
}

internal sealed class Nrf53GpioInterruptConfigurationMenu : Menu
{
    public Config<bool> Nrf53PerPinInterrupts { get; private set; } = null!;

    internal Nrf53GpioInterruptConfigurationMenu() : base("GPIO Interrupt Configuration")
    {
        if (Symbols.Nrf53Gpiote.Value)
        {
            Nrf53PerPinInterrupts = this.Config<bool>("NRF53_PER_PIN_INTERRUPTS")
                .Prompt("Per-pin interrupt callbacks")
                .Default(static () => !Symbols.DefaultSmall.Value)
                .Help("The GPIOTE peripheral supports a limited number of channels which can\nbe set to EVENT mode and thus generate interrupts on pin state changes.\nAnother mechanism offered by the GPIO/GPIOTE peripherals is the PORT\nevent. This event is generated from a signal shared by all pins in\nthe GPIO port.\n\nThis option enables the ability to set per-pin callbacks that will\nbe invoked from the main GPIOTE ISR when a PORT event is generated.\nAs this involves extra storage to store each callback, this option can\nbe disabled to save space. In such case, it is possible to set a callback\nfor the whole PORT event directly.");
        }
    }
}

internal sealed class Nrf53PwmConfigurationMenu : Menu
{
    public Config<bool> Nrf53PwmMultichan { get; private set; } = null!;
    public Config<bool> Nrf53Pwm0Ch0 { get; private set; } = null!;
    public Config<bool> Nrf53Pwm0Ch1 { get; private set; } = null!;
    public Config<bool> Nrf53Pwm0Ch2 { get; private set; } = null!;
    public Config<bool> Nrf53Pwm0Ch3 { get; private set; } = null!;
    public Config<bool> Nrf53Pwm1Ch0 { get; private set; } = null!;
    public Config<bool> Nrf53Pwm1Ch1 { get; private set; } = null!;
    public Config<bool> Nrf53Pwm1Ch2 { get; private set; } = null!;
    public Config<bool> Nrf53Pwm1Ch3 { get; private set; } = null!;
    public Config<bool> Nrf53Pwm2Ch0 { get; private set; } = null!;
    public Config<bool> Nrf53Pwm2Ch1 { get; private set; } = null!;
    public Config<bool> Nrf53Pwm2Ch2 { get; private set; } = null!;
    public Config<bool> Nrf53Pwm2Ch3 { get; private set; } = null!;
    public Config<int> Nrf53Pwm0Channel { get; private set; } = null!;
    public Config<int> Nrf53Pwm1Channel { get; private set; } = null!;
    public Config<int> Nrf53Pwm2Channel { get; private set; } = null!;

    internal Nrf53PwmConfigurationMenu() : base("PWM configuration")
    {
        if (Symbols.Nrf53Pwm.Value)
        {
            Nrf53PwmMultichan = this.Config<bool>("NRF53_PWM_MULTICHAN")
                .Prompt("PWM Multiple Output Channels")
                .Default(false);

            if (Nrf53PwmMultichan.Value)
            {
                if (Symbols.Nrf53Pwm0.Value)
                {
                    Nrf53Pwm0Ch0 = this.Config<bool>("NRF53_PWM0_CH0")
                        .Prompt("PWM0 Channel 0 Output")
                        .Default(false)
                        .Help("Enables channel 0 output.");

                    Nrf53Pwm0Ch1 = this.Config<bool>("NRF53_PWM0_CH1")
                        .Prompt("PWM0 Channel 1 Output")
                        .Default(false)
                        .Help("Enables channel 1 output.");

                    Nrf53Pwm0Ch2 = this.Config<bool>("NRF53_PWM0_CH2")
                        .Prompt("PWM0 Channel 2 Output")
                        .Default(false)
                        .Help("Enables channel 2 output.");

                    Nrf53Pwm0Ch3 = this.Config<bool>("NRF53_PWM0_CH3")
                        .Prompt("PWM0 Channel 3 Output")
                        .Default(false)
                        .Help("Enables channel 3 output.");
                }

                if (Symbols.Nrf53Pwm1.Value)
                {
                    Nrf53Pwm1Ch0 = this.Config<bool>("NRF53_PWM1_CH0")
                        .Prompt("PWM1 Channel 0 Output")
                        .Default(false)
                        .Help("Enables channel 0 output.");

                    Nrf53Pwm1Ch1 = this.Config<bool>("NRF53_PWM1_CH1")
                        .Prompt("PWM1 Channel 1 Output")
                        .Default(false)
                        .Help("Enables channel 1 output.");

                    Nrf53Pwm1Ch2 = this.Config<bool>("NRF53_PWM1_CH2")
                        .Prompt("PWM1 Channel 2 Output")
                        .Default(false)
                        .Help("Enables channel 2 output.");

                    Nrf53Pwm1Ch3 = this.Config<bool>("NRF53_PWM1_CH3")
                        .Prompt("PWM1 Channel 3 Output")
                        .Default(false)
                        .Help("Enables channel 3 output.");
                }

                if (Symbols.Nrf53Pwm2.Value)
                {
                    Nrf53Pwm2Ch0 = this.Config<bool>("NRF53_PWM2_CH0")
                        .Prompt("PWM2 Channel 0 Output")
                        .Default(false)
                        .Help("Enables channel 0 output.");

                    Nrf53Pwm2Ch1 = this.Config<bool>("NRF53_PWM2_CH1")
                        .Prompt("PWM2 Channel 1 Output")
                        .Default(false)
                        .Help("Enables channel 1 output.");

                    Nrf53Pwm2Ch2 = this.Config<bool>("NRF53_PWM2_CH2")
                        .Prompt("PWM2 Channel 2 Output")
                        .Default(false)
                        .Help("Enables channel 2 output.");

                    Nrf53Pwm2Ch3 = this.Config<bool>("NRF53_PWM2_CH3")
                        .Prompt("PWM2 Channel 3 Output")
                        .Default(false)
                        .Help("Enables channel 3 output.");
                }
            }

            if (!Nrf53PwmMultichan.Value)
            {
                if (Symbols.Nrf53Pwm0.Value)
                {
                    Nrf53Pwm0Channel = this.Config<int>("NRF53_PWM0_CHANNEL")
                        .Prompt("PWM0 Output Channel")
                        .Default(0)
                        .Range(static () => RuleValue.From("0"), static () => RuleValue.From("3"));
                }

                if (Symbols.Nrf53Pwm1.Value)
                {
                    Nrf53Pwm1Channel = this.Config<int>("NRF53_PWM1_CHANNEL")
                        .Prompt("PWM1 Output Channel")
                        .Default(0)
                        .Range(static () => RuleValue.From("0"), static () => RuleValue.From("3"));
                }

                if (Symbols.Nrf53Pwm2.Value)
                {
                    Nrf53Pwm2Channel = this.Config<int>("NRF53_PWM2_CHANNEL")
                        .Prompt("PWM2 Output Channel")
                        .Default(0)
                        .Range(static () => RuleValue.From("0"), static () => RuleValue.From("3"));
                }
            }
        }
    }
}

internal sealed class Nrf53SaadcConfigurationMenu : Menu
{
    public enum SaadcTriggerSelection { Task, Timer }
    public Choice<SaadcTriggerSelection> SelectedSaadcTriggerSelection { get; private set; } = null!;
    public Config<int> Nrf53SaadcTimerCc { get; private set; } = null!;
    public Config<int> Nrf53SaadcOversample { get; private set; } = null!;
    public Config<int> Nrf53SaadcResolution { get; private set; } = null!;
    public Config<int> Nrf53SaadcChannels { get; private set; } = null!;
    public Config<bool> Nrf53SaadcLimits { get; private set; } = null!;

    internal Nrf53SaadcConfigurationMenu() : base("SAADC Configuration")
    {
        if (Symbols.Nrf53Saadc.Value)
        {
            SelectedSaadcTriggerSelection = this.Choice<SaadcTriggerSelection>(choice =>
            {
                choice.Prompt("SAADC trigger selection");
                choice.Default(SaadcTriggerSelection.Task);
                choice.Help("Choose mode for sample rate control");

                choice.Option(SaadcTriggerSelection.Task, "NRF53_SAADC_TASK", "SAADC Task trigger");

                choice.Option(SaadcTriggerSelection.Timer, "NRF53_SAADC_TIMER", "SAADC Timer trigger");
            });

            if (SelectedSaadcTriggerSelection.Is(SaadcTriggerSelection.Timer))
            {
                Nrf53SaadcTimerCc = this.Config<int>("NRF53_SAADC_TIMER_CC")
                    .Prompt("SAADC Timer CC")
                    .Default(0)
                    .Range(static () => RuleValue.From("80"), static () => RuleValue.From("2047"));
            }

            Nrf53SaadcOversample = this.Config<int>("NRF53_SAADC_OVERSAMPLE")
                .Prompt("SAADC oversample")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("8"))
                .Help("SAADC oversample control");

            Nrf53SaadcResolution = this.Config<int>("NRF53_SAADC_RESOLUTION")
                .Prompt("SAADC resolution")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("3"))
                .Help("SAADC resolution 0 - 8 bits, 1 - 10 bits, 2 - 12 bits, 3 - 14 bits");

            Nrf53SaadcChannels = this.Config<int>("NRF53_SAADC_CHANNELS")
                .Prompt("SAADC channels")
                .Default(8)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("8"))
                .Help("SAADC channels");

            Nrf53SaadcLimits = this.Config<bool>("NRF53_SAADC_LIMITS")
                .Prompt("SAADC limits enable")
                .Default(false)
                .Help("SAADC limist enable");
        }
    }
}

internal sealed class Nrf53SpiConfigurationMenu : Menu
{
    public Config<bool> Nrf53SpiMasterInterrupts { get; private set; } = null!;

    internal Nrf53SpiConfigurationMenu() : base("SPI Configuration")
    {
        if (Symbols.Nrf53SpiMaster.Value)
        {
            Nrf53SpiMasterInterrupts = this.Config<bool>("NRF53_SPI_MASTER_INTERRUPTS")
                .Prompt("SPI Master interrupts support")
                .Default(false);
        }
    }
}

internal sealed class Nrf53I2cMasterConfigurationMenu : Menu
{
    public Config<bool> Nrf53I2cMasterDisableNostart { get; private set; } = null!;
    public Config<int> Nrf53I2cMasterCopyBufSize { get; private set; } = null!;
    public Config<bool> Nrf53I2cMasterWorkaround400kbpsTiming { get; private set; } = null!;

    internal Nrf53I2cMasterConfigurationMenu() : base("I2C Master Configuration")
    {
        if (Symbols.Nrf53I2cMaster.Value)
        {
            Nrf53I2cMasterDisableNostart = this.Config<bool>("NRF53_I2C_MASTER_DISABLE_NOSTART")
                .Prompt("Disable the I2C Master NOSTART flag support")
                .Default(false)
                .Help("To combine two i2c messages that are part of a\nsingle transaction (NO_STOP-NO_START) the nrf53\nhardware requires these be joined into a single\ntransfer. This can be expensive and some devices\ncan get away with multi-part transfers as separate\ntransfers.  Enable this at your own risk!");

            if (!Nrf53I2cMasterDisableNostart.Value)
            {
                Nrf53I2cMasterCopyBufSize = this.Config<int>("NRF53_I2C_MASTER_COPY_BUF_SIZE")
                    .Prompt("Static buffer size for NOSTART flag support")
                    .Default(4)
                    .Help("To combine two i2c messages that are part of a\nsingle transaction (NO_STOP-NO_START) the nrf53\nhardware requires these be joined into a single\ntransfer. This static buffer will be used if the\ntransaction will fit otherwise it will fall back\non malloc.");
            }

            Nrf53I2cMasterWorkaround400kbpsTiming = this.Config<bool>("NRF53_I2C_MASTER_WORKAROUND_400KBPS_TIMING")
                .Prompt("Master 400Kbps timing anomaly workaround")
                .Default(true)
                .Help("Enable the workaround to fix I2C Master 400Kbps timing bug\nwhich occurs in all NRF5340 revisions to date.");
        }
    }
}

internal sealed class Nrf53QspiConfigurationMenu : Menu
{
    public Config<int> Nrf53QspiRxdelay { get; private set; } = null!;

    internal Nrf53QspiConfigurationMenu() : base("QSPI Configuration")
    {
        if (Symbols.Nrf53Qspi.Value)
        {
            Nrf53QspiRxdelay = this.Config<int>("NRF53_QSPI_RXDELAY")
                .Prompt("QSPI RX delay")
                .Default(2)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("7"))
                .Help("The input serial data sampling delay.");
        }
    }
}
