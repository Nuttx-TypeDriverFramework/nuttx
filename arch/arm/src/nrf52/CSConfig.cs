using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Arch.Arm.Src.Nrf52;

internal sealed class Nrf52Menu : Menu
{
    public enum NRF52ChipSelection { Nrf52832, Nrf52833, Nrf52840 }
    public enum BleControllerRole { Peripheral, Multirole, Central }
    public Choice<NRF52ChipSelection> SelectedNRF52ChipSelection { get; private set; } = null!;
    public Config<bool> ArchFamilyNrf52 { get; private set; } = null!;
    public Config<bool> Nrf52MemRam32 { get; private set; } = null!;
    public Config<bool> Nrf52MemRam64 { get; private set; } = null!;
    public Config<bool> Nrf52MemRam128 { get; private set; } = null!;
    public Config<bool> Nrf52MemRam256 { get; private set; } = null!;
    public Config<Hex> Nrf52MemRamSize { get; private set; } = null!;
    public Config<bool> Nrf52MemFlash256 { get; private set; } = null!;
    public Config<bool> Nrf52MemFlash512 { get; private set; } = null!;
    public Config<bool> Nrf52MemFlash1024 { get; private set; } = null!;
    public Config<Hex> Nrf52MemFlashSize { get; private set; } = null!;
    public Config<bool> Nrf52HaveBprot { get; private set; } = null!;
    public Config<bool> Nrf52HaveAcl { get; private set; } = null!;
    public Config<bool> Nrf52HaveUart1 { get; private set; } = null!;
    public Config<bool> Nrf52HavePort1 { get; private set; } = null!;
    public Config<bool> Nrf52HaveSpi3Master { get; private set; } = null!;
    public Config<bool> Nrf52HaveQspi { get; private set; } = null!;
    public Config<bool> Nrf52HaveUsbdev { get; private set; } = null!;
    public Config<bool> Nrf52HavePwm3 { get; private set; } = null!;
    public Config<bool> Nrf52HaveCryptocell { get; private set; } = null!;
    public Config<bool> Nrf52HaveBlele { get; private set; } = null!;
    public Config<bool> Nrf52HaveIeee802154 { get; private set; } = null!;
    public Config<bool> Nrf52I2cMaster { get; private set; } = null!;
    public Config<bool> Nrf52SpiMaster { get; private set; } = null!;
    public Config<bool> Nrf52Uart { get; private set; } = null!;
    public Config<bool> Nrf52Timer { get; private set; } = null!;
    public Config<bool> Nrf52Pwm { get; private set; } = null!;
    public Config<bool> Nrf52Rtc { get; private set; } = null!;
    public Config<bool> Nrf52Qdec { get; private set; } = null!;
    public Nrf52NRF52PeripheralSelectionMenu NRF52PeripheralSelection { get; private set; } = null!;
    public Nrf52ClockConfigurationMenu ClockConfiguration { get; private set; } = null!;
    public Nrf52SystemTimerMenu SystemTimer { get; private set; } = null!;
    public Config<bool> Nrf52Dcdc { get; private set; } = null!;
    public Config<bool> Nrf52FlashPrefetch { get; private set; } = null!;
    public Config<bool> Nrf52Progmem { get; private set; } = null!;
    public Nrf52GpioInterruptConfigurationMenu GpioInterruptConfiguration { get; private set; } = null!;
    public Nrf52PwmConfigurationMenu PwmConfiguration { get; private set; } = null!;
    public Nrf52RadioConfigurationMenu RadioConfiguration { get; private set; } = null!;
    public Nrf52SaadcConfigurationMenu SaadcConfiguration { get; private set; } = null!;
    public Nrf52SpiConfigurationMenu SpiConfiguration { get; private set; } = null!;
    public Nrf52I2cMasterConfigurationMenu I2cMasterConfiguration { get; private set; } = null!;
    public Nrf52QspiConfigurationMenu QspiConfiguration { get; private set; } = null!;
    public Nrf52UsbdevConfigurationMenu UsbdevConfiguration { get; private set; } = null!;
    public Config<bool> Nrf52Qdec0 { get; private set; } = null!;
    public Config<bool> Nrf52QencoderIndex { get; private set; } = null!;
    public Config<bool> Nrf52SoftdeviceController { get; private set; } = null!;
    public Choice<BleControllerRole> SelectedBleControllerRole { get; private set; } = null!;
    public Config<int> Nrf52SdcClockAccuracy { get; private set; } = null!;
    public Config<int> Nrf52SdcPeripheralCount { get; private set; } = null!;
    public Config<int> Nrf52SdcMaxCount { get; private set; } = null!;
    public Config<bool> Nrf52SdcAdvertising { get; private set; } = null!;
    public Config<bool> Nrf52SdcScanning { get; private set; } = null!;
    public Config<int> Nrf52SdcScanBufferCount { get; private set; } = null!;
    public Config<bool> Nrf52SdcLe2mPhy { get; private set; } = null!;
    public Config<bool> Nrf52SdcLeCodedPhy { get; private set; } = null!;
    public Config<bool> Nrf52SdcDle { get; private set; } = null!;
    public Config<bool> Nrf52SdcFicrStaticAddr { get; private set; } = null!;
    public Config<Hex> Nrf52SdcPubAddr { get; private set; } = null!;

    internal Nrf52Menu()
    {
        this.Comment("nRF52 Configuration Options");

        if (Symbols.ArchChipNrf52.Value)
        {
            SelectedNRF52ChipSelection = this.Choice<NRF52ChipSelection>(choice =>
            {
                choice.Prompt("nRF52 Chip Selection");
                choice.Default(NRF52ChipSelection.Nrf52832);

                choice.Option(NRF52ChipSelection.Nrf52832, "ARCH_CHIP_NRF52832", "nRF52832");
                if (choice.Is(NRF52ChipSelection.Nrf52832))
                {
                    Symbols.ArchFamilyNrf52.Value = true;
                    Symbols.Nrf52MemFlash512.Value = true;
                    Symbols.Nrf52MemRam64.Value = true;
                    Symbols.Nrf52HaveBprot.Value = true;
                }

                choice.Option(NRF52ChipSelection.Nrf52833, "ARCH_CHIP_NRF52833", "nRF52832");
                if (choice.Is(NRF52ChipSelection.Nrf52833))
                {
                    Symbols.ArchFamilyNrf52.Value = true;
                    Symbols.Nrf52MemFlash512.Value = true;
                    Symbols.Nrf52MemRam128.Value = true;
                    Symbols.Nrf52HaveAcl.Value = true;
                    Symbols.Nrf52HaveUart1.Value = true;
                    Symbols.Nrf52HavePort1.Value = true;
                    Symbols.Nrf52HaveSpi3Master.Value = true;
                    Symbols.Nrf52HaveUsbdev.Value = true;
                    Symbols.Nrf52HavePwm3.Value = true;
                }

                choice.Option(NRF52ChipSelection.Nrf52840, "ARCH_CHIP_NRF52840", "nRF52840");
                if (choice.Is(NRF52ChipSelection.Nrf52840))
                {
                    Symbols.ArchFamilyNrf52.Value = true;
                    Symbols.Nrf52MemFlash1024.Value = true;
                    Symbols.Nrf52MemRam256.Value = true;
                    Symbols.Nrf52HaveAcl.Value = true;
                    Symbols.Nrf52HaveUart1.Value = true;
                    Symbols.Nrf52HavePort1.Value = true;
                    Symbols.Nrf52HaveSpi3Master.Value = true;
                    Symbols.Nrf52HaveQspi.Value = true;
                    Symbols.Nrf52HaveUsbdev.Value = true;
                    Symbols.Nrf52HavePwm3.Value = true;
                    Symbols.Nrf52HaveCryptocell.Value = true;
                    Symbols.Nrf52HaveIeee802154.Value = true;
                    Symbols.Nrf52HaveBlelr.Raw = "y";
                }
            });
        }

        ArchFamilyNrf52 = this.Config<bool>("ARCH_FAMILY_NRF52")
            .Default(false);

        Nrf52MemRam32 = this.Config<bool>("NRF52_MEM_RAM_32")
            .Default(false);

        Nrf52MemRam64 = this.Config<bool>("NRF52_MEM_RAM_64")
            .Default(false);

        Nrf52MemRam128 = this.Config<bool>("NRF52_MEM_RAM_128")
            .Default(false);

        Nrf52MemRam256 = this.Config<bool>("NRF52_MEM_RAM_256")
            .Default(false);

        Nrf52MemRamSize = this.Config<Hex>("NRF52_MEM_RAM_SIZE")
            .Default(static () => RuleValue.From("0x008000"), when: () => Nrf52MemRam32.Value)
            .Default(static () => RuleValue.From("0x010000"), when: () => Nrf52MemRam64.Value)
            .Default(static () => RuleValue.From("0x020000"), when: () => Nrf52MemRam128.Value)
            .Default(static () => RuleValue.From("0x040000"), when: () => Nrf52MemRam256.Value);

        Nrf52MemFlash256 = this.Config<bool>("NRF52_MEM_FLASH_256")
            .Default(false);

        Nrf52MemFlash512 = this.Config<bool>("NRF52_MEM_FLASH_512")
            .Default(false);

        Nrf52MemFlash1024 = this.Config<bool>("NRF52_MEM_FLASH_1024")
            .Default(false);

        Nrf52MemFlashSize = this.Config<Hex>("NRF52_MEM_FLASH_SIZE")
            .Default(static () => RuleValue.From("0x040000"), when: () => Nrf52MemFlash256.Value)
            .Default(static () => RuleValue.From("0x080000"), when: () => Nrf52MemFlash512.Value)
            .Default(static () => RuleValue.From("0x100000"), when: () => Nrf52MemFlash1024.Value);

        Nrf52HaveBprot = this.Config<bool>("NRF52_HAVE_BPROT")
            .Default(false);

        Nrf52HaveAcl = this.Config<bool>("NRF52_HAVE_ACL")
            .Default(false);

        Nrf52HaveUart1 = this.Config<bool>("NRF52_HAVE_UART1")
            .Default(false);

        Nrf52HavePort1 = this.Config<bool>("NRF52_HAVE_PORT1")
            .Default(false);

        Nrf52HaveSpi3Master = this.Config<bool>("NRF52_HAVE_SPI3_MASTER")
            .Default(false);

        Nrf52HaveQspi = this.Config<bool>("NRF52_HAVE_QSPI")
            .Default(false);

        Nrf52HaveUsbdev = this.Config<bool>("NRF52_HAVE_USBDEV")
            .Default(false);

        Nrf52HavePwm3 = this.Config<bool>("NRF52_HAVE_PWM3")
            .Default(false);

        Nrf52HaveCryptocell = this.Config<bool>("NRF52_HAVE_CRYPTOCELL")
            .Default(false);

        Nrf52HaveBlele = this.Config<bool>("NRF52_HAVE_BLELE")
            .Default(false);

        Nrf52HaveIeee802154 = this.Config<bool>("NRF52_HAVE_IEEE802154")
            .Default(false);

        Nrf52I2cMaster = this.Config<bool>("NRF52_I2C_MASTER")
            .Default(false);

        Nrf52SpiMaster = this.Config<bool>("NRF52_SPI_MASTER")
            .Default(false);

        Nrf52Uart = this.Config<bool>("NRF52_UART")
            .Default(false);

        Nrf52Timer = this.Config<bool>("NRF52_TIMER")
            .Default(false);

        Nrf52Pwm = this.Config<bool>("NRF52_PWM")
            .Default(false);

        Nrf52Rtc = this.Config<bool>("NRF52_RTC")
            .Default(false);

        Nrf52Qdec = this.Config<bool>("NRF52_QDEC")
            .Default(false);

        NRF52PeripheralSelection = this.Add(new Nrf52NRF52PeripheralSelectionMenu());

        ClockConfiguration = this.Add(new Nrf52ClockConfigurationMenu());

        SystemTimer = this.Add(new Nrf52SystemTimerMenu());

        Nrf52Dcdc = this.Config<bool>("NRF52_DCDC")
            .Prompt("Enable DC/DC regulator")
            .Default(false)
            .Help("This option enables the DC/DC regulator, which reduces\ncurrent consumption. This requires extra circuitry (inductors).");

        Nrf52FlashPrefetch = this.Config<bool>("NRF52_FLASH_PREFETCH")
            .Prompt("Enable FLASH Pre-fetch")
            .Default(true)
            .Help("Enable FLASH prefetch");

        if (Symbols.AllowBsdComponents.Value)
        {
            Nrf52Progmem = this.Config<bool>("NRF52_PROGMEM")
                .Prompt("FLASH program memory")
                .Default(false)
                .Help("Enable support FLASH interfaces as defined in include/nuttx/progmem.h");
            if (Symbols.Nrf52Progmem.Value)
            {
                Symbols.ArchHaveProgmem.Value = true;
            }
        }

        GpioInterruptConfiguration = this.Add(new Nrf52GpioInterruptConfigurationMenu());

        PwmConfiguration = this.Add(new Nrf52PwmConfigurationMenu());

        RadioConfiguration = this.Add(new Nrf52RadioConfigurationMenu());

        SaadcConfiguration = this.Add(new Nrf52SaadcConfigurationMenu());

        SpiConfiguration = this.Add(new Nrf52SpiConfigurationMenu());

        I2cMasterConfiguration = this.Add(new Nrf52I2cMasterConfigurationMenu());

        QspiConfiguration = this.Add(new Nrf52QspiConfigurationMenu());

        UsbdevConfiguration = this.Add(new Nrf52UsbdevConfigurationMenu());

        Nrf52Qdec0 = this.Config<bool>("NRF52_QDEC0")
            .Prompt("Qencoder (QDEC) support")
            .Default(false)
            .Help("Enable Qencoder support.");
        if (Symbols.Nrf52Qdec0.Value)
        {
            Symbols.Nrf52Qdec.Value = true;
        }

        if (Symbols.Nrf52Gpiote.Value && Nrf52Qdec.Value)
        {
            Nrf52QencoderIndex = this.Config<bool>("NRF52_QENCODER_INDEX")
                .Prompt("Enable QDEC index pin support")
                .Default(false)
                .Help("Enable index/Z channel support for quadrature encoder.\nUses a GPIO interrupt to detect index pulses and reset\nposition to configured index value. Requires one GPIOTE\nchannel for interrupt detection.");
        }

        if (Symbols.AllowBsdnordicComponents.Value)
        {
            Nrf52SoftdeviceController = this.Config<bool>("NRF52_SOFTDEVICE_CONTROLLER", isMenu: true)
                .Prompt("SoftDevice Controller")
                .Help("This enables use of Nordic SoftDevice controller\n(SDC). It is a library version of a subset of\nfull SoftDevice, which only includes the BLE\ncontroller implementation.\n\nIt makes use of RTC0, TIMER0 and RADIO so\nthese will be unavailable for direct use by user.\nIt also makes use of PPI channel range 17-31.");
            if (Symbols.Nrf52SoftdeviceController.Value)
            {
                Symbols.ArchRamvectors.Value = true;
                Symbols.ArchIrqprio.Value = true;
                Symbols.Crypto.Value = true;
                Symbols.CryptoRandomPool.Value = true;
                Symbols.Nrf52UseLfclk.Value = true;
            }
        }

        if (Nrf52SoftdeviceController.Value)
        {
            SelectedBleControllerRole = this.Choice<BleControllerRole>(choice =>
            {
                choice.Prompt("BLE Controller role");
                choice.Default(BleControllerRole.Peripheral);

                choice.Option(BleControllerRole.Peripheral, "NRF52_SDC_PERIPHERAL", "BLE Peripheral role");

                choice.Option(BleControllerRole.Multirole, "NRF52_SDC_MULTIROLE", "BLE Multi role");

                choice.Option(BleControllerRole.Central, "NRF52_SDC_CENTRAL", "BLE Central role");
            });

            Nrf52SdcClockAccuracy = this.Config<int>("NRF52_SDC_CLOCK_ACCURACY")
                .Prompt("Clock Accuracy [PPM]")
                .Default(250)
                .Help("Select the clock accuracy depending on the chosen low-frequency clock\nsource");

            Nrf52SdcPeripheralCount = this.Config<int>("NRF52_SDC_PERIPHERAL_COUNT")
                .Prompt("Number of peripheral roles to support (also central)")
                .Default(1, when: () => !SelectedBleControllerRole.Is(BleControllerRole.Central))
                .Default(0, when: () => SelectedBleControllerRole.Is(BleControllerRole.Central))
                .Help("This controls how many peripheral connections will be supported. It also\ndetermines the number of central roles from the following:\n\nCENTRAL_ROLES = CONFIG_BLUETOOTH_MAX_CONN - NRF52_SDC_PERIPHERAL_COUNT\nor\nCENTRAL_ROLES = NRF52_SDC_MAX_COUNT - NRF52_SDC_PERIPHERAL_COUNT\n\nSo by choosing these two variables you can control both capabilities.");

            if (!Symbols.NetBluetooth.Value)
            {
                Nrf52SdcMaxCount = this.Config<int>("NRF52_SDC_MAX_COUNT")
                    .Prompt("Maximum number of roles to support")
                    .Default(1);
            }

            if (!SelectedBleControllerRole.Is(BleControllerRole.Central))
            {
                Nrf52SdcAdvertising = this.Config<bool>("NRF52_SDC_ADVERTISING")
                    .Prompt("Support advertising")
                    .Default(true);
            }

            if (!SelectedBleControllerRole.Is(BleControllerRole.Peripheral))
            {
                Nrf52SdcScanning = this.Config<bool>("NRF52_SDC_SCANNING")
                    .Prompt("Support scanning")
                    .Default(true);
            }

            if (Nrf52SdcScanning.Value)
            {
                Nrf52SdcScanBufferCount = this.Config<int>("NRF52_SDC_SCAN_BUFFER_COUNT")
                    .Prompt("Scanning buffer count")
                    .Default(3)
                    .Help("The minimum allowed number of buffers is 2.");
            }

            Nrf52SdcLe2mPhy = this.Config<bool>("NRF52_SDC_LE_2M_PHY")
                .Prompt("Support LE 2M PHY")
                .Default(true);

            if (SelectedBleControllerRole.Is(BleControllerRole.Multirole))
            {
                Nrf52SdcLeCodedPhy = this.Config<bool>("NRF52_SDC_LE_CODED_PHY")
                    .Prompt("Support LE Coded PHY")
                    .Default(() => SelectedNRF52ChipSelection.Is(NRF52ChipSelection.Nrf52840));
            }

            Nrf52SdcDle = this.Config<bool>("NRF52_SDC_DLE")
                .Prompt("Support Data Length Extension (DLE)")
                .Default(true);

            Nrf52SdcFicrStaticAddr = this.Config<bool>("NRF52_SDC_FICR_STATIC_ADDR")
                .Prompt("Configure factory generated static random address")
                .Default(false);

            Nrf52SdcPubAddr = this.Config<Hex>("NRF52_SDC_PUB_ADDR")
                .Prompt("Configure BT public address")
                .Default(static () => RuleValue.From("0x0000000000"));
        }
    }
}

internal sealed class Nrf52NRF52PeripheralSelectionMenu : Menu
{
    public Config<bool> Nrf52I2c0Master { get; private set; } = null!;
    public Config<bool> Nrf52I2c1Master { get; private set; } = null!;
    public Config<bool> Nrf52Spi0Master { get; private set; } = null!;
    public Config<bool> Nrf52Spi1Master { get; private set; } = null!;
    public Config<bool> Nrf52Spi2Master { get; private set; } = null!;
    public Config<bool> Nrf52Spi3Master { get; private set; } = null!;
    public Config<bool> Nrf52Gpiote { get; private set; } = null!;
    public Config<bool> Nrf52Uart0 { get; private set; } = null!;
    public Config<bool> Nrf52Uart1 { get; private set; } = null!;
    public Config<bool> Nrf52Rng { get; private set; } = null!;
    public Config<bool> Nrf52Qspi { get; private set; } = null!;
    public Config<bool> Nrf52Wdt { get; private set; } = null!;
    public Config<bool> Nrf52Radio { get; private set; } = null!;
    public Config<bool> Nrf52Nfct { get; private set; } = null!;
    public Config<bool> Nrf52Saadc { get; private set; } = null!;
    public Config<bool> Nrf52Timer0 { get; private set; } = null!;
    public Config<bool> Nrf52Timer1 { get; private set; } = null!;
    public Config<bool> Nrf52Timer2 { get; private set; } = null!;
    public Config<bool> Nrf52Timer3 { get; private set; } = null!;
    public Config<bool> Nrf52Timer4 { get; private set; } = null!;
    public Config<bool> Nrf52Pwm0 { get; private set; } = null!;
    public Config<bool> Nrf52Pwm1 { get; private set; } = null!;
    public Config<bool> Nrf52Pwm2 { get; private set; } = null!;
    public Config<bool> Nrf52Pwm3 { get; private set; } = null!;
    public Config<bool> Nrf52Ppi { get; private set; } = null!;
    public Config<bool> Nrf52Rtc0 { get; private set; } = null!;
    public Config<bool> Nrf52Rtc1 { get; private set; } = null!;
    public Config<bool> Nrf52Rtc2 { get; private set; } = null!;
    public Config<bool> Nrf52I2s { get; private set; } = null!;
    public Config<bool> Nrf52Usbdev { get; private set; } = null!;
    public Config<bool> Nrf52Comp { get; private set; } = null!;

    internal Nrf52NRF52PeripheralSelectionMenu() : base("nRF52 Peripheral Selection")
    {
        Nrf52I2c0Master = this.Config<bool>("NRF52_I2C0_MASTER")
            .Prompt("I2C0 Master")
            .Default(false);
        if (Symbols.Nrf52I2c0Master.Value)
        {
            Symbols.Nrf52I2cMaster.Value = true;
        }

        Nrf52I2c1Master = this.Config<bool>("NRF52_I2C1_MASTER")
            .Prompt("I2C1 Master")
            .Default(false);
        if (Symbols.Nrf52I2c1Master.Value)
        {
            Symbols.Nrf52I2cMaster.Value = true;
        }

        Nrf52Spi0Master = this.Config<bool>("NRF52_SPI0_MASTER")
            .Prompt("SPI0 Master")
            .Default(false);
        if (Symbols.Nrf52Spi0Master.Value)
        {
            Symbols.Nrf52SpiMaster.Value = true;
        }

        Nrf52Spi1Master = this.Config<bool>("NRF52_SPI1_MASTER")
            .Prompt("SPI1 Master")
            .Default(false);
        if (Symbols.Nrf52Spi1Master.Value)
        {
            Symbols.Nrf52SpiMaster.Value = true;
        }

        Nrf52Spi2Master = this.Config<bool>("NRF52_SPI2_MASTER")
            .Prompt("SPI2 Master")
            .Default(false);
        if (Symbols.Nrf52Spi2Master.Value)
        {
            Symbols.Nrf52SpiMaster.Value = true;
        }

        if (Symbols.Nrf52HaveSpi3Master.Value)
        {
            Nrf52Spi3Master = this.Config<bool>("NRF52_SPI3_MASTER")
                .Prompt("SPI3 Master")
                .Default(false);
            if (Symbols.Nrf52Spi3Master.Value)
            {
                Symbols.Nrf52SpiMaster.Value = true;
            }
        }

        Nrf52Gpiote = this.Config<bool>("NRF52_GPIOTE")
            .Prompt("GPIOTE (GPIO interrupts)")
            .Default(false);

        Nrf52Uart0 = this.Config<bool>("NRF52_UART0")
            .Prompt("UART0")
            .Default(false);
        if (Symbols.Nrf52Uart0.Value)
        {
            Symbols.Uart0Serialdriver.Value = true;
            Symbols.Nrf52Uart.Value = true;
        }

        if (Symbols.Nrf52HaveUart1.Value)
        {
            Nrf52Uart1 = this.Config<bool>("NRF52_UART1")
                .Prompt("UART1")
                .Default(false);
            if (Symbols.Nrf52Uart1.Value)
            {
                Symbols.Uart1Serialdriver.Value = true;
                Symbols.Nrf52Uart.Value = true;
            }
        }

        Nrf52Rng = this.Config<bool>("NRF52_RNG")
            .Prompt("Random Generator")
            .Default(false);
        if (Symbols.Nrf52Rng.Value)
        {
            Symbols.ArchHaveRng.Value = true;
        }

        if (Symbols.Nrf52HaveQspi.Value)
        {
            Nrf52Qspi = this.Config<bool>("NRF52_QSPI")
                .Prompt("QSPI")
                .Default(false);
        }

        Nrf52Wdt = this.Config<bool>("NRF52_WDT")
            .Prompt("Watchdog (WDT)")
            .Default(false);
        if (Symbols.Nrf52Wdt.Value)
        {
            Symbols.Watchdog.Value = true;
        }

        if (Symbols.Experimental.Value)
        {
            if (!Symbols.Nrf52SoftdeviceController.Value)
            {
                Nrf52Radio = this.Config<bool>("NRF52_RADIO")
                    .Prompt("RADIO")
                    .Default(false);
            }
        }

        Nrf52Nfct = this.Config<bool>("NRF52_NFCT")
            .Prompt("NFCT")
            .Default(false);

        Nrf52Saadc = this.Config<bool>("NRF52_SAADC")
            .Prompt("SAADC")
            .Default(false);

        if (!Symbols.Nrf52SoftdeviceController.Value)
        {
            Nrf52Timer0 = this.Config<bool>("NRF52_TIMER0")
                .Prompt("TIMER0")
                .Default(false);
            if (Symbols.Nrf52Timer0.Value)
            {
                Symbols.Nrf52Timer.Value = true;
            }
        }

        Nrf52Timer1 = this.Config<bool>("NRF52_TIMER1")
            .Prompt("TIMER1")
            .Default(false);
        if (Symbols.Nrf52Timer1.Value)
        {
            Symbols.Nrf52Timer.Value = true;
        }

        Nrf52Timer2 = this.Config<bool>("NRF52_TIMER2")
            .Prompt("TIMER2")
            .Default(false);
        if (Symbols.Nrf52Timer2.Value)
        {
            Symbols.Nrf52Timer.Value = true;
        }

        Nrf52Timer3 = this.Config<bool>("NRF52_TIMER3")
            .Prompt("TIMER3")
            .Default(false);
        if (Symbols.Nrf52Timer3.Value)
        {
            Symbols.Nrf52Timer.Value = true;
        }

        Nrf52Timer4 = this.Config<bool>("NRF52_TIMER4")
            .Prompt("TIMER4")
            .Default(false);
        if (Symbols.Nrf52Timer4.Value)
        {
            Symbols.Nrf52Timer.Value = true;
        }

        Nrf52Pwm0 = this.Config<bool>("NRF52_PWM0")
            .Prompt("PWM0")
            .Default(false);
        if (Symbols.Nrf52Pwm0.Value)
        {
            Symbols.Nrf52Pwm.Value = true;
        }

        Nrf52Pwm1 = this.Config<bool>("NRF52_PWM1")
            .Prompt("PWM1")
            .Default(false);
        if (Symbols.Nrf52Pwm1.Value)
        {
            Symbols.Nrf52Pwm.Value = true;
        }

        Nrf52Pwm2 = this.Config<bool>("NRF52_PWM2")
            .Prompt("PWM2")
            .Default(false);
        if (Symbols.Nrf52Pwm2.Value)
        {
            Symbols.Nrf52Pwm.Value = true;
        }

        if (Symbols.Nrf52HavePwm3.Value)
        {
            Nrf52Pwm3 = this.Config<bool>("NRF52_PWM3")
                .Prompt("PWM3")
                .Default(false);
            if (Symbols.Nrf52Pwm3.Value)
            {
                Symbols.Nrf52Pwm.Value = true;
            }
        }

        Nrf52Ppi = this.Config<bool>("NRF52_PPI")
            .Prompt("PPI")
            .Default(false);

        if (!Symbols.Nrf52SoftdeviceController.Value)
        {
            Nrf52Rtc0 = this.Config<bool>("NRF52_RTC0")
                .Prompt("RTC0")
                .Default(false);
            if (Symbols.Nrf52Rtc0.Value)
            {
                Symbols.Nrf52Rtc.Value = true;
            }
        }

        Nrf52Rtc1 = this.Config<bool>("NRF52_RTC1")
            .Prompt("RTC1")
            .Default(false);
        if (Symbols.Nrf52Rtc1.Value)
        {
            Symbols.Nrf52Rtc.Value = true;
        }

        Nrf52Rtc2 = this.Config<bool>("NRF52_RTC2")
            .Prompt("RTC2")
            .Default(false);
        if (Symbols.Nrf52Rtc2.Value)
        {
            Symbols.Nrf52Rtc.Value = true;
        }

        Nrf52I2s = this.Config<bool>("NRF52_I2S")
            .Prompt("I2S")
            .Default(false);

        if (Symbols.Nrf52HaveUsbdev.Value)
        {
            if (Symbols.Nrf52HfclkXtal.Value)
            {
                Nrf52Usbdev = this.Config<bool>("NRF52_USBDEV")
                    .Prompt("USB Device")
                    .Default(false);
                if (Symbols.Nrf52Usbdev.Value)
                {
                    Symbols.Usbdev.Value = true;
                }
            }
        }

        Nrf52Comp = this.Config<bool>("NRF52_COMP")
            .Prompt("COMP")
            .Default(false);
    }
}

internal sealed class Nrf52ClockConfigurationMenu : Menu
{
    public enum LfclkSource { Xtal, Rc, Synth }
    public Config<bool> Nrf52HfclkXtal { get; private set; } = null!;
    public Config<bool> Nrf52UseLfclk { get; private set; } = null!;
    public Choice<LfclkSource> SelectedLfclkSource { get; private set; } = null!;

    internal Nrf52ClockConfigurationMenu() : base("Clock Configuration")
    {
        Nrf52HfclkXtal = this.Config<bool>("NRF52_HFCLK_XTAL")
            .Prompt("Enable HFCLK from external crystal")
            .Default(false)
            .Help("If the board includes an external high-frequency crystal, enable this\noption to supply the HFCLK. If this option is disabled, the internal\noscillator will be used.\nNote that the RADIO peripheral requires the HFCLK to be used.");

        Nrf52UseLfclk = this.Config<bool>("NRF52_USE_LFCLK")
            .Prompt("Enable LFCLK")
            .Default(false)
            .Help("Enable low-frequency clock.");

        if (Nrf52UseLfclk.Value)
        {
            SelectedLfclkSource = this.Choice<LfclkSource>(choice =>
            {
                choice.Prompt("LFCLK source");
                choice.Default(LfclkSource.Xtal);

                choice.Option(LfclkSource.Xtal, "NRF52_LFCLK_XTAL", "External 32.768Khz crystal");

                choice.Option(LfclkSource.Rc, "NRF52_LFCLK_RC", "Internal RC oscillator");

                choice.Option(LfclkSource.Synth, "NRF52_LFCLK_SYNTH", "Synthesized from HFCLK");
            });
        }
    }
}

internal sealed class Nrf52SystemTimerMenu : Menu
{
    public enum SystemTimerSource { Systick, Rtc }
    public Config<bool> Nrf52Systimer { get; private set; } = null!;
    public Choice<SystemTimerSource> SelectedSystemTimerSource { get; private set; } = null!;
    public Config<int> Nrf52SystimerRtcInstance { get; private set; } = null!;

    internal Nrf52SystemTimerMenu() : base("System Timer")
    {
        Nrf52Systimer = this.Config<bool>("NRF52_SYSTIMER")
            .Default(true);

        SelectedSystemTimerSource = this.Choice<SystemTimerSource>(choice =>
        {
            choice.Prompt("System Timer Source");
            choice.Default(SystemTimerSource.Systick);
            choice.Help("Choose which hardware resource will drive NuttX\nsystem time");

            choice.Option(SystemTimerSource.Systick, "NRF52_SYSTIMER_SYSTICK", "SysTick")
                .Help("Use ARM SysTick. It can be used for tickless and\nnon-tickless mode.\n\nNOTE: nRF52 implementation of WFE/WFI involves is\nincompatible with SysTick. This means that if\nyou choose this option, WFE/WFI will not be used\nin idle loop.");
            if (choice.Is(SystemTimerSource.Systick))
            {
                Symbols.TimerArch.Value = true;
                Symbols.Timer.Value = true;
                Symbols.Armv7mSystick.Value = true;
            }

            choice.Option(SystemTimerSource.Rtc, "NRF52_SYSTIMER_RTC", "RTC")
                .Help("Use RTC timer in tickless mode.");
            if (choice.Is(SystemTimerSource.Rtc))
            {
                Symbols.Nrf52Rtc.Value = true;
                Symbols.SchedTickless.Value = true;
                Symbols.SchedTicklessAlarm.Value = true;
                Symbols.Nrf52UseLfclk.Value = true;
            }
        });

        if (SelectedSystemTimerSource.Is(SystemTimerSource.Rtc))
        {
            Nrf52SystimerRtcInstance = this.Config<int>("NRF52_SYSTIMER_RTC_INSTANCE")
                .Prompt("RTC timer instance")
                .Default(0, when: static () => !Symbols.Nrf52SoftdeviceController.Value)
                .Default(1, when: static () => Symbols.Nrf52SoftdeviceController.Value)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("2"))
                .Help("Which RTC instance to use to drive the system timer");
        }
    }
}

internal sealed class Nrf52GpioInterruptConfigurationMenu : Menu
{
    public Config<bool> Nrf52PerPinInterrupts { get; private set; } = null!;

    internal Nrf52GpioInterruptConfigurationMenu() : base("GPIO Interrupt Configuration")
    {
        if (Symbols.Nrf52Gpiote.Value)
        {
            Nrf52PerPinInterrupts = this.Config<bool>("NRF52_PER_PIN_INTERRUPTS")
                .Prompt("Per-pin interrupt callbacks")
                .Default(static () => !Symbols.DefaultSmall.Value)
                .Help("The GPIOTE peripheral supports a limited number of channels which can\nbe set to EVENT mode and thus generate interrupts on pin state changes.\nAnother mechanism offered by the GPIO/GPIOTE peripherals is the PORT\nevent. This event is generated from a signal shared by all pins in\nthe GPIO port.\n\nThis option enables the ability to set per-pin callbacks that will\nbe invoked from the main GPIOTE ISR when a PORT event is generated.\nAs this involves extra storage to store each callback, this option can\nbe disabled to save space. In such case, it is possible to set a callback\nfor the whole PORT event directly.");
        }
    }
}

internal sealed class Nrf52PwmConfigurationMenu : Menu
{
    public Config<bool> Nrf52PwmMultichan { get; private set; } = null!;
    public Config<bool> Nrf52Pwm0Ch0 { get; private set; } = null!;
    public Config<bool> Nrf52Pwm0Ch1 { get; private set; } = null!;
    public Config<bool> Nrf52Pwm0Ch2 { get; private set; } = null!;
    public Config<bool> Nrf52Pwm0Ch3 { get; private set; } = null!;
    public Config<bool> Nrf52Pwm1Ch0 { get; private set; } = null!;
    public Config<bool> Nrf52Pwm1Ch1 { get; private set; } = null!;
    public Config<bool> Nrf52Pwm1Ch2 { get; private set; } = null!;
    public Config<bool> Nrf52Pwm1Ch3 { get; private set; } = null!;
    public Config<bool> Nrf52Pwm2Ch0 { get; private set; } = null!;
    public Config<bool> Nrf52Pwm2Ch1 { get; private set; } = null!;
    public Config<bool> Nrf52Pwm2Ch2 { get; private set; } = null!;
    public Config<bool> Nrf52Pwm2Ch3 { get; private set; } = null!;
    public Config<bool> Nrf52Pwm3Ch0 { get; private set; } = null!;
    public Config<bool> Nrf52Pwm3Ch1 { get; private set; } = null!;
    public Config<bool> Nrf52Pwm3Ch2 { get; private set; } = null!;
    public Config<bool> Nrf52Pwm3Ch3 { get; private set; } = null!;
    public Config<int> Nrf52Pwm0Channel { get; private set; } = null!;
    public Config<int> Nrf52Pwm1Channel { get; private set; } = null!;
    public Config<int> Nrf52Pwm2Channel { get; private set; } = null!;
    public Config<int> Nrf52Pwm3Channel { get; private set; } = null!;

    internal Nrf52PwmConfigurationMenu() : base("PWM configuration")
    {
        if (Symbols.Nrf52Pwm.Value)
        {
            Nrf52PwmMultichan = this.Config<bool>("NRF52_PWM_MULTICHAN")
                .Prompt("PWM Multiple Output Channels")
                .Default(false);

            if (Nrf52PwmMultichan.Value)
            {
                if (Symbols.Nrf52Pwm0.Value)
                {
                    Nrf52Pwm0Ch0 = this.Config<bool>("NRF52_PWM0_CH0")
                        .Prompt("PWM0 Channel 0 Output")
                        .Default(false)
                        .Help("Enables channel 0 output.");

                    Nrf52Pwm0Ch1 = this.Config<bool>("NRF52_PWM0_CH1")
                        .Prompt("PWM0 Channel 1 Output")
                        .Default(false)
                        .Help("Enables channel 1 output.");

                    Nrf52Pwm0Ch2 = this.Config<bool>("NRF52_PWM0_CH2")
                        .Prompt("PWM0 Channel 2 Output")
                        .Default(false)
                        .Help("Enables channel 2 output.");

                    Nrf52Pwm0Ch3 = this.Config<bool>("NRF52_PWM0_CH3")
                        .Prompt("PWM0 Channel 3 Output")
                        .Default(false)
                        .Help("Enables channel 3 output.");
                }

                if (Symbols.Nrf52Pwm1.Value)
                {
                    Nrf52Pwm1Ch0 = this.Config<bool>("NRF52_PWM1_CH0")
                        .Prompt("PWM1 Channel 0 Output")
                        .Default(false)
                        .Help("Enables channel 0 output.");

                    Nrf52Pwm1Ch1 = this.Config<bool>("NRF52_PWM1_CH1")
                        .Prompt("PWM1 Channel 1 Output")
                        .Default(false)
                        .Help("Enables channel 1 output.");

                    Nrf52Pwm1Ch2 = this.Config<bool>("NRF52_PWM1_CH2")
                        .Prompt("PWM1 Channel 2 Output")
                        .Default(false)
                        .Help("Enables channel 2 output.");

                    Nrf52Pwm1Ch3 = this.Config<bool>("NRF52_PWM1_CH3")
                        .Prompt("PWM1 Channel 3 Output")
                        .Default(false)
                        .Help("Enables channel 3 output.");
                }

                if (Symbols.Nrf52Pwm2.Value)
                {
                    Nrf52Pwm2Ch0 = this.Config<bool>("NRF52_PWM2_CH0")
                        .Prompt("PWM2 Channel 0 Output")
                        .Default(false)
                        .Help("Enables channel 0 output.");

                    Nrf52Pwm2Ch1 = this.Config<bool>("NRF52_PWM2_CH1")
                        .Prompt("PWM2 Channel 1 Output")
                        .Default(false)
                        .Help("Enables channel 1 output.");

                    Nrf52Pwm2Ch2 = this.Config<bool>("NRF52_PWM2_CH2")
                        .Prompt("PWM2 Channel 2 Output")
                        .Default(false)
                        .Help("Enables channel 2 output.");

                    Nrf52Pwm2Ch3 = this.Config<bool>("NRF52_PWM2_CH3")
                        .Prompt("PWM2 Channel 3 Output")
                        .Default(false)
                        .Help("Enables channel 3 output.");
                }

                if (Symbols.Nrf52Pwm3.Value)
                {
                    Nrf52Pwm3Ch0 = this.Config<bool>("NRF52_PWM3_CH0")
                        .Prompt("PWM3 Channel 0 Output")
                        .Default(false)
                        .Help("Enables channel 0 output.");

                    Nrf52Pwm3Ch1 = this.Config<bool>("NRF52_PWM3_CH1")
                        .Prompt("PWM3 Channel 1 Output")
                        .Default(false)
                        .Help("Enables channel 1 output.");

                    Nrf52Pwm3Ch2 = this.Config<bool>("NRF52_PWM3_CH2")
                        .Prompt("PWM3 Channel 2 Output")
                        .Default(false)
                        .Help("Enables channel 2 output.");

                    Nrf52Pwm3Ch3 = this.Config<bool>("NRF52_PWM3_CH3")
                        .Prompt("PWM3 Channel 3 Output")
                        .Default(false)
                        .Help("Enables channel 3 output.");
                }
            }

            if (!Nrf52PwmMultichan.Value)
            {
                if (Symbols.Nrf52Pwm0.Value)
                {
                    Nrf52Pwm0Channel = this.Config<int>("NRF52_PWM0_CHANNEL")
                        .Prompt("PWM0 Output Channel")
                        .Default(0)
                        .Range(static () => RuleValue.From("0"), static () => RuleValue.From("3"));
                }

                if (Symbols.Nrf52Pwm1.Value)
                {
                    Nrf52Pwm1Channel = this.Config<int>("NRF52_PWM1_CHANNEL")
                        .Prompt("PWM1 Output Channel")
                        .Default(0)
                        .Range(static () => RuleValue.From("0"), static () => RuleValue.From("3"));
                }

                if (Symbols.Nrf52Pwm2.Value)
                {
                    Nrf52Pwm2Channel = this.Config<int>("NRF52_PWM2_CHANNEL")
                        .Prompt("PWM2 Output Channel")
                        .Default(0)
                        .Range(static () => RuleValue.From("0"), static () => RuleValue.From("3"));
                }

                if (Symbols.Nrf52Pwm3.Value)
                {
                    Nrf52Pwm3Channel = this.Config<int>("NRF52_PWM3_CHANNEL")
                        .Prompt("PWM3 Output Channel")
                        .Default(0)
                        .Range(static () => RuleValue.From("0"), static () => RuleValue.From("3"));
                }
            }
        }
    }
}

internal sealed class Nrf52RadioConfigurationMenu : Menu
{
    public Config<bool> Nrf52RadioCustom { get; private set; } = null!;
    public Config<bool> Nrf52RadioIeee802154 { get; private set; } = null!;
    public Config<bool> Nrf52RadioIeee802154Superframe { get; private set; } = null!;
    public Config<int> Nrf52RadioIeee802154GtsSlots { get; private set; } = null!;
    public Config<bool> Nrf52RadioIeee802154Trace { get; private set; } = null!;
    public Config<int> Nrf52RadioIeee802154TraceBufsize { get; private set; } = null!;

    internal Nrf52RadioConfigurationMenu() : base("RADIO Configuration")
    {
        if (Symbols.Nrf52Radio.Value)
        {
            Nrf52RadioCustom = this.Config<bool>("NRF52_RADIO_CUSTOM")
                .Prompt("RADIO uses custom IRQ handlers")
                .Default(false);

            if (Symbols.Nrf52HaveIeee802154.Value)
            {
                Nrf52RadioIeee802154 = this.Config<bool>("NRF52_RADIO_IEEE802154")
                    .Prompt("RADIO IEEE802.15.4 protocol")
                    .Default(false);
                if (Symbols.Nrf52RadioIeee802154.Value)
                {
                    Symbols.ArchRamvectors.Value = true;
                    Symbols.ArchIrqprio.Value = true;
                    Symbols.Nrf52RadioCustom.Value = true;
                    Symbols.Nrf52Timer0.Value = true;
                }
            }

            if (Nrf52RadioIeee802154.Value)
            {
                Nrf52RadioIeee802154Superframe = this.Config<bool>("NRF52_RADIO_IEEE802154_SUPERFRAME")
                    .Prompt("RADIO IEEE802.15.4 superframe support")
                    .Default(false);
                if (Symbols.Nrf52RadioIeee802154Superframe.Value)
                {
                    Symbols.Nrf52Rtc0.Value = true;
                    Symbols.Nrf52UseLfclk.Value = true;
                }

                if (Nrf52RadioIeee802154Superframe.Value)
                {
                    Nrf52RadioIeee802154GtsSlots = this.Config<int>("NRF52_RADIO_IEEE802154_GTS_SLOTS")
                        .Prompt("RADIO IEEE802.15.4 GTS slots")
                        .Default(2);
                }

                Nrf52RadioIeee802154Trace = this.Config<bool>("NRF52_RADIO_IEEE802154_TRACE")
                    .Prompt("RADIO IEEE802.15.4 trace support")
                    .Default(false);

                if (Nrf52RadioIeee802154Trace.Value)
                {
                    Nrf52RadioIeee802154TraceBufsize = this.Config<int>("NRF52_RADIO_IEEE802154_TRACE_BUFSIZE")
                        .Prompt("RADIO IEEE802.15.4 trace buffer size")
                        .Default(1024);
                }
            }
        }
    }
}

internal sealed class Nrf52SaadcConfigurationMenu : Menu
{
    public enum SaadcTriggerSelection { Task, Timer }
    public Choice<SaadcTriggerSelection> SelectedSaadcTriggerSelection { get; private set; } = null!;
    public Config<int> Nrf52SaadcTimerCc { get; private set; } = null!;
    public Config<int> Nrf52SaadcOversample { get; private set; } = null!;
    public Config<int> Nrf52SaadcResolution { get; private set; } = null!;
    public Config<int> Nrf52SaadcChannels { get; private set; } = null!;
    public Config<bool> Nrf52SaadcLimits { get; private set; } = null!;

    internal Nrf52SaadcConfigurationMenu() : base("SAADC Configuration")
    {
        if (Symbols.Nrf52Saadc.Value)
        {
            SelectedSaadcTriggerSelection = this.Choice<SaadcTriggerSelection>(choice =>
            {
                choice.Prompt("SAADC trigger selection");
                choice.Default(SaadcTriggerSelection.Task);
                choice.Help("Choose mode for sample rate control");

                choice.Option(SaadcTriggerSelection.Task, "NRF52_SAADC_TASK", "SAADC Task trigger");

                choice.Option(SaadcTriggerSelection.Timer, "NRF52_SAADC_TIMER", "SAADC Timer trigger");
            });

            if (SelectedSaadcTriggerSelection.Is(SaadcTriggerSelection.Timer))
            {
                Nrf52SaadcTimerCc = this.Config<int>("NRF52_SAADC_TIMER_CC")
                    .Prompt("SAADC Timer CC")
                    .Default(0)
                    .Range(static () => RuleValue.From("80"), static () => RuleValue.From("2047"));
            }

            Nrf52SaadcOversample = this.Config<int>("NRF52_SAADC_OVERSAMPLE")
                .Prompt("SAADC oversample")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("8"))
                .Help("SAADC oversample control");

            Nrf52SaadcResolution = this.Config<int>("NRF52_SAADC_RESOLUTION")
                .Prompt("SAADC resolution")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("3"))
                .Help("SAADC resolution 0 - 8 bits, 1 - 10 bits, 2 - 12 bits, 3 - 14 bits");

            Nrf52SaadcChannels = this.Config<int>("NRF52_SAADC_CHANNELS")
                .Prompt("SAADC channels")
                .Default(8)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("8"))
                .Help("SAADC channels");

            Nrf52SaadcLimits = this.Config<bool>("NRF52_SAADC_LIMITS")
                .Prompt("SAADC limits enable")
                .Default(false)
                .Help("SAADC limist enable");
        }
    }
}

internal sealed class Nrf52SpiConfigurationMenu : Menu
{
    public Config<bool> Nrf52SpiMasterInterrupts { get; private set; } = null!;
    public Config<bool> Nrf52SpiMasterWorkaround1byteTransfer { get; private set; } = null!;

    internal Nrf52SpiConfigurationMenu() : base("SPI Configuration")
    {
        if (Symbols.Nrf52SpiMaster.Value)
        {
            Nrf52SpiMasterInterrupts = this.Config<bool>("NRF52_SPI_MASTER_INTERRUPTS")
                .Prompt("SPI Master interrupts support")
                .Default(false);

            if (Symbols.ArchChipNrf52832.Value)
            {
                Nrf52SpiMasterWorkaround1byteTransfer = this.Config<bool>("NRF52_SPI_MASTER_WORKAROUND_1BYTE_TRANSFER")
                    .Prompt("Master 1 Byte transfer anomaly workaround")
                    .Default(true)
                    .Help("Enable the workaround to fix SPI Master 1 byte transfer bug\nwhich occurs in NRF52832 revision 1 and revision 2.");
                if (Symbols.Nrf52SpiMasterWorkaround1ByteTransfer.Value)
                {
                    Symbols.Nrf52Ppi.Value = true;
                }
            }
        }
    }
}

internal sealed class Nrf52I2cMasterConfigurationMenu : Menu
{
    public Config<bool> Nrf52I2cMasterDisableNostart { get; private set; } = null!;
    public Config<int> Nrf52I2cMasterCopyBufSize { get; private set; } = null!;
    public Config<bool> Nrf52I2cMasterWorkaround400kbpsTiming { get; private set; } = null!;

    internal Nrf52I2cMasterConfigurationMenu() : base("I2C Master Configuration")
    {
        if (Symbols.Nrf52I2cMaster.Value)
        {
            Nrf52I2cMasterDisableNostart = this.Config<bool>("NRF52_I2C_MASTER_DISABLE_NOSTART")
                .Prompt("Disable the I2C Master NOSTART flag support")
                .Default(false)
                .Help("To combine two i2c messages that are part of a\nsingle transaction (NO_STOP-NO_START) the nrf52\nhardware requires these be joined into a single\ntransfer. This can be expensive and some devices\ncan get away with multi-part transfers as separate\ntransfers.  Enable this at your own risk!");

            if (!Nrf52I2cMasterDisableNostart.Value)
            {
                Nrf52I2cMasterCopyBufSize = this.Config<int>("NRF52_I2C_MASTER_COPY_BUF_SIZE")
                    .Prompt("Static buffer size for NOSTART flag support")
                    .Default(4)
                    .Help("To combine two i2c messages that are part of a\nsingle transaction (NO_STOP-NO_START) the nrf52\nhardware requires these be joined into a single\ntransfer. This static buffer will be used if the\ntransaction will fit otherwise it will fall back\non malloc.");
            }

            if (Symbols.ArchChipNrf52840.Value)
            {
                Nrf52I2cMasterWorkaround400kbpsTiming = this.Config<bool>("NRF52_I2C_MASTER_WORKAROUND_400KBPS_TIMING")
                    .Prompt("Master 400Kbps timing anomaly workaround")
                    .Default(true)
                    .Help("Enable the workaround to fix I2C Master 400Kbps timing bug\nwhich occurs in all NRF52840 revisions to date.");
            }
        }
    }
}

internal sealed class Nrf52QspiConfigurationMenu : Menu
{
    public Config<int> Nrf52QspiRxdelay { get; private set; } = null!;

    internal Nrf52QspiConfigurationMenu() : base("QSPI Configuration")
    {
        if (Symbols.Nrf52Qspi.Value)
        {
            Nrf52QspiRxdelay = this.Config<int>("NRF52_QSPI_RXDELAY")
                .Prompt("QSPI RX delay")
                .Default(2)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("7"))
                .Help("The input serial data sampling delay.");
        }
    }
}

internal sealed class Nrf52UsbdevConfigurationMenu : Menu
{

    internal Nrf52UsbdevConfigurationMenu() : base("USBDEV Configuration")
    {
    }
}
