using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Arch.Xtensa.Src.Common.Espressif;

internal sealed class EspressifMenu : Menu
{
    public EspressifLogLevelMenu LogLevel { get; private set; } = null!;
    public EspressifInterruptConfigurationMenu InterruptConfiguration { get; private set; } = null!;
    public Config<bool> EspRmt { get; private set; } = null!;
    public Config<bool> RmtLoopTestMode { get; private set; } = null!;
    public Config<int> RmtDefaultRxBufferSize { get; private set; } = null!;
    public Config<bool> EspMcpwm { get; private set; } = null!;
    public Config<bool> EspPcnt { get; private set; } = null!;
    public Config<bool> EspressifAdc { get; private set; } = null!;
    public Config<bool> EspressifAdc1 { get; private set; } = null!;
    public Config<bool> EspressifAdc2 { get; private set; } = null!;
    public Config<bool> EspressifEfuse { get; private set; } = null!;
    public Config<bool> EspressifEfuseVirtual { get; private set; } = null!;
    public Config<bool> EspressifEfuseVirtualKeepInFlash { get; private set; } = null!;
    public EspressifVirtualEFuseOptionsMenu VirtualEFuseOptions { get; private set; } = null!;
    public Config<bool> EspressifTemp { get; private set; } = null!;
    public Config<bool> EspSdm { get; private set; } = null!;
    public Config<bool> EspressifLedc { get; private set; } = null!;
    public Config<bool> EspressifShaAccelerator { get; private set; } = null!;
    public Config<bool> EspressifAesAccelerator { get; private set; } = null!;
    public Config<bool> EspressifI2s { get; private set; } = null!;
    public Config<bool> EspressifI2s0 { get; private set; } = null!;
    public Config<bool> EspressifI2s1 { get; private set; } = null!;
    public Config<bool> EspressifI2cPeriphMasterMode { get; private set; } = null!;
    public Config<bool> EspressifI2cPeriphSlaveMode { get; private set; } = null!;
    public Config<bool> EspressifI2c0Slave { get; private set; } = null!;
    public Config<bool> EspressifI2c1Slave { get; private set; } = null!;
    public Config<bool> EspressifI2cBitbang { get; private set; } = null!;
    public Config<bool> EspressifSpiPeriph { get; private set; } = null!;
    public Config<bool> EspressifSpiBitbang { get; private set; } = null!;
    public Config<bool> EspressifSpiflash { get; private set; } = null!;
    public Config<bool> EspressifDedicatedGpio { get; private set; } = null!;
    public Config<bool> EspressifGpioIrq { get; private set; } = null!;
    public Config<bool> EspressifDedicatedGpioIrq { get; private set; } = null!;
    public EspressifLedcConfigurationMenu LedcConfiguration { get; private set; } = null!;
    public EspressifBootloaderAndImageConfigurationMenu BootloaderAndImageConfiguration { get; private set; } = null!;
    public EspressifLpCoreLowPowerCoreCoprocessorConfigurationMenu LpCoreLowPowerCoreCoprocessorConfiguration { get; private set; } = null!;
    public EspressifPmConfigurationMenu PmConfiguration { get; private set; } = null!;
    public EspressifPulseCounterPcntConfigurationMenu PulseCounterPcntConfiguration { get; private set; } = null!;
    public EspressifInternalTemperatureSensorConfigurationMenu InternalTemperatureSensorConfiguration { get; private set; } = null!;
    public EspressifI2sConfigurationMenu I2sConfiguration { get; private set; } = null!;
    public EspressifI2cBitbangConfigurationMenu I2cBitbangConfiguration { get; private set; } = null!;
    public EspressifSpiBitbangConfigurationMenu SpiBitbangConfiguration { get; private set; } = null!;
    public Config<bool> EspressifHaveOtaPartition { get; private set; } = null!;
    public EspressifSpiFlashConfigurationMenu SpiFlashConfiguration { get; private set; } = null!;
    public Config<bool> EspressifWireless { get; private set; } = null!;
    public Config<bool> EspressifWifi { get; private set; } = null!;
    public Config<bool> EspressifBle { get; private set; } = null!;
    public Config<bool> EspCoexSwCoexistEnable { get; private set; } = null!;
    public Config<bool> EspressifWifiBtCoexist { get; private set; } = null!;
    public EspressifWiFiConfigurationMenu WiFiConfiguration { get; private set; } = null!;
    public Config<bool> EspressifEspnowPktradio { get; private set; } = null!;
    public Config<int> EspressifEspnowPktradioFramelen { get; private set; } = null!;
    public Config<Hex> EspressifEspnowPktradioPanid { get; private set; } = null!;
    public Config<Hex> EspressifEspnowPktradioPanaddr { get; private set; } = null!;
    public Config<int> EspPhyIrqstateFlagsNumber { get; private set; } = null!;
    public EspressifBleConfigurationMenu BleConfiguration { get; private set; } = null!;
    public Config<bool> EspressifHrTimer { get; private set; } = null!;

    internal EspressifMenu()
    {
        LogLevel = this.Add(new EspressifLogLevelMenu());

        InterruptConfiguration = this.Add(new EspressifInterruptConfigurationMenu());

        EspRmt = this.Config<bool>("ESP_RMT")
            .Prompt("Remote Control Module (RMT)")
            .Default(false)
            .Help("The RMT (Remote Control Transceiver) peripheral was designed to act as\nan infrared transceiver. However, due to the flexibility of its data\nformat, RMT can be extended to a versatile and general-purpose\ntransceiver, transmitting or receiving many other types of signals.");

        if (EspRmt.Value)
        {
            RmtLoopTestMode = this.Config<bool>("RMT_LOOP_TEST_MODE")
                .Prompt("Enable RMT loop test pin mapping")
                .Default(false)
                .Help("Use a loop test pin mapping for RMT RX/TX.\nWhen enabled, board pin definitions can route RX/TX to the same\nGPIO for loopback testing without external wiring.");
        }

        if (EspRmt.Value)
        {
            RmtDefaultRxBufferSize = this.Config<int>("RMT_DEFAULT_RX_BUFFER_SIZE")
                .Prompt("Default RX buffer size")
                .Default(100)
                .Help("The RMT RX default buffer size. This is the expected buffer size\nthat should be returned on a receive operation.");
        }

        if (Symbols.ArchChipEsp32.Value || Symbols.ArchChipEsp32s3.Value)
        {
            EspMcpwm = this.Config<bool>("ESP_MCPWM")
                .Prompt("Motor Control PWM (MCPWM)")
                .Default(false)
                .Help("Enable support for timer capture and motor control using\nthe Motor Control PWM peripheral.");
        }

        EspPcnt = this.Config<bool>("ESP_PCNT")
            .Prompt("Pulse Counter (PCNT / QE) Module")
            .Default(false);
        if (Symbols.EspPcnt.Value)
        {
            Symbols.Capture.Value = true;
        }

        EspressifAdc = this.Config<bool>("ESPRESSIF_ADC")
            .Prompt("Analog-to-digital converter (ADC)")
            .Default(false)
            .Help("Enable support for analog-to-digital converter (ADC) peripheral.");
        if (Symbols.EspressifAdc.Value)
        {
            Symbols.Analog.Value = true;
            Symbols.Adc.Value = true;
        }

        if (EspressifAdc.Value)
        {
            EspressifAdc1 = this.Config<bool>("ESPRESSIF_ADC_1")
                .Default(true)
                .Prompt("Enable SAR ADC 1");

            EspressifAdc2 = this.Config<bool>("ESPRESSIF_ADC_2")
                .Default(false)
                .Prompt("Enable SAR ADC 2");
        }

        EspressifEfuse = this.Config<bool>("ESPRESSIF_EFUSE")
            .Prompt("EFUSE support")
            .Default(false)
            .Help("Enable efuse support.");
        if (Symbols.EspressifEfuse.Value)
        {
            Symbols.Efuse.Value = true;
        }

        if (EspressifEfuse.Value)
        {
            EspressifEfuseVirtual = this.Config<bool>("ESPRESSIF_EFUSE_VIRTUAL")
                .Prompt("Virtual EFUSE support")
                .Default(true)
                .Help("Enable virtual efuse support to simulate eFuse operations in RAM, changes will be reverted each reboot.");
        }

        if (EspressifEfuseVirtual.Value)
        {
            EspressifEfuseVirtualKeepInFlash = this.Config<bool>("ESPRESSIF_EFUSE_VIRTUAL_KEEP_IN_FLASH")
                .Prompt("Keep E-Fuses in flash")
                .Default(true)
                .Help("In addition to the \"Virtual E-Fuses support\" option, this option just adds\na feature to keep E-Fuses after reboots in flash memory.\n\nDuring startup, the E-Fuses are copied from flash or,\nin case if flash is empty, from real E-Fuse to RAM and then update flash.\nThis mode is useful when need to keep changes after reboot (testing secure_boot,\nflash_encryption or using MCUBoot + encryption).");
        }

        if (EspressifEfuseVirtualKeepInFlash.Value || Symbols.EspressifBootloaderMcuboot.Value)
        {
            VirtualEFuseOptions = this.Add(new EspressifVirtualEFuseOptionsMenu());
        }

        if (Symbols.ArchChipEsp32s2.Value || Symbols.ArchChipEsp32s3.Value)
        {
            EspressifTemp = this.Config<bool>("ESPRESSIF_TEMP")
                .Prompt("Internal Temperature Sensor")
                .Default(false)
                .Help("A built-in sensor used to measure the chip's internal temperature.");
        }

        EspSdm = this.Config<bool>("ESP_SDM")
            .Prompt("Sigma-Delta Modulation (SDM) Module")
            .Default(false);
        if (Symbols.EspSdm.Value)
        {
            Symbols.Analog.Value = true;
            Symbols.Dac.Value = true;
        }

        if (Symbols.ArchChipEsp32s2.Value || Symbols.ArchChipEsp32s3.Value)
        {
            EspressifLedc = this.Config<bool>("ESPRESSIF_LEDC")
                .Prompt("LEDC (PWM)")
                .Default(false);
            if (Symbols.EspressifLedc.Value)
            {
                Symbols.Pwm.Value = true;
            }
        }

        if (!Symbols.ArchChipEsp32.Value)
        {
            EspressifShaAccelerator = this.Config<bool>("ESPRESSIF_SHA_ACCELERATOR")
                .Prompt("SHA Accelerator")
                .Default(false)
                .Help("Enable SHA accelerator support.");
        }

        if (!Symbols.ArchChipEsp32.Value)
        {
            EspressifAesAccelerator = this.Config<bool>("ESPRESSIF_AES_ACCELERATOR")
                .Prompt("AES Accelerator")
                .Default(false)
                .Help("Enable AES accelerator support.");
        }

        EspressifI2s = this.Config<bool>("ESPRESSIF_I2S")
            .Default(false);

        EspressifI2s0 = this.Config<bool>("ESPRESSIF_I2S0")
            .Prompt("I2S 0")
            .Default(false);
        if (Symbols.EspressifI2s0.Value)
        {
            Symbols.EspressifI2s.Value = true;
            Symbols.I2s.Value = true;
            if (Symbols.ArchChipEsp32s3.Value)
            {
                Symbols.Esp32s3Dma.Value = true;
            }
            if (Symbols.ArchChipEsp32s3.Value)
            {
                Symbols.EspressifGpioIrq.Value = true;
            }
            if (Symbols.ArchChipEsp32s2.Value)
            {
                Symbols.EspressifGpioIrq.Value = true;
            }
            if (Symbols.ArchChipEsp32.Value)
            {
                Symbols.EspressifGpioIrq.Value = true;
            }
            Symbols.SchedHpwork.Value = true;
            Symbols.ArchDma.Value = true;
        }

        if (!Symbols.ArchChipEsp32s2.Value)
        {
            EspressifI2s1 = this.Config<bool>("ESPRESSIF_I2S1")
                .Prompt("I2S 1")
                .Default(false);
            if (Symbols.EspressifI2s1.Value)
            {
                Symbols.EspressifI2s.Value = true;
                Symbols.I2s.Value = true;
                if (Symbols.ArchChipEsp32s3.Value)
                {
                    Symbols.Esp32s3Dma.Value = true;
                }
                if (Symbols.ArchChipEsp32s3.Value)
                {
                    Symbols.EspressifGpioIrq.Value = true;
                }
                if (Symbols.ArchChipEsp32.Value)
                {
                    Symbols.EspressifGpioIrq.Value = true;
                }
                Symbols.SchedHpwork.Value = true;
                Symbols.ArchDma.Value = true;
            }
        }

        if (Symbols.Esp32s3I2cPeriphMasterMode.Value || Symbols.Esp32s2I2cPeriphMasterMode.Value || Symbols.Esp32I2cPeriphMasterMode.Value)
        {
            EspressifI2cPeriphMasterMode = this.Config<bool>("ESPRESSIF_I2C_PERIPH_MASTER_MODE")
                .Default(false);
        }

        if (Symbols.Esp32s3I2cPeriphSlaveMode.Value || Symbols.Esp32s2I2cPeriphSlaveMode.Value || Symbols.Esp32I2cPeriphSlaveMode.Value)
        {
            EspressifI2cPeriphSlaveMode = this.Config<bool>("ESPRESSIF_I2C_PERIPH_SLAVE_MODE")
                .Default(false);
        }

        if (Symbols.Esp32s3I2c0SlaveMode.Value || Symbols.Esp32s2I2c0SlaveMode.Value || Symbols.Esp32I2c0SlaveMode.Value)
        {
            EspressifI2c0Slave = this.Config<bool>("ESPRESSIF_I2C0_SLAVE")
                .Default(false);
        }

        if (Symbols.Esp32s3I2c1SlaveMode.Value || Symbols.Esp32s2I2c1SlaveMode.Value || Symbols.Esp32I2c1SlaveMode.Value)
        {
            EspressifI2c1Slave = this.Config<bool>("ESPRESSIF_I2C1_SLAVE")
                .Default(false);
        }

        EspressifI2cBitbang = this.Config<bool>("ESPRESSIF_I2C_BITBANG")
            .Prompt("I2C Bitbang")
            .Default(false)
            .Help("Software implemented I2C peripheral with GPIOs. Suggested to use if I2C peripherals are already in use.");
        if (Symbols.EspressifI2cBitbang.Value)
        {
            Symbols.I2cBitbang.Value = true;
            if (Symbols.ArchChipEsp32s3.Value)
            {
                Symbols.Esp32s3I2c.Value = true;
            }
            if (Symbols.ArchChipEsp32s2.Value)
            {
                Symbols.Esp32s2I2c.Value = true;
            }
            if (Symbols.ArchChipEsp32.Value)
            {
                Symbols.Esp32I2c.Value = true;
            }
            Symbols.I2c.Value = true;
            Symbols.I2cBitbang.Value = true;
        }

        if (Symbols.Esp32s3Spi2.Value || Symbols.Esp32s3Spi3.Value || Symbols.Esp32Spi2.Value || Symbols.Esp32Spi3.Value || Symbols.Esp32s2Spi2.Value || Symbols.Esp32s2Spi3.Value)
        {
            EspressifSpiPeriph = this.Config<bool>("ESPRESSIF_SPI_PERIPH")
                .Default(false);
        }

        EspressifSpiBitbang = this.Config<bool>("ESPRESSIF_SPI_BITBANG")
            .Prompt("SPI Bitbang")
            .Default(false)
            .Help("Software implemented SPI peripheral with GPIOs. Suggested to use if SPI peripherals are already in use.");
        if (Symbols.EspressifSpiBitbang.Value)
        {
            if (Symbols.ArchChipEsp32.Value)
            {
                Symbols.Esp32Spi.Value = true;
            }
            if (Symbols.ArchChipEsp32s2.Value)
            {
                Symbols.Esp32s2Spi.Value = true;
            }
            if (Symbols.ArchChipEsp32s3.Value)
            {
                Symbols.Esp32s3Spi.Value = true;
            }
            Symbols.Spi.Value = true;
            Symbols.SpiBitbang.Value = true;
        }

        if (!Symbols.Esp32PartitionTable.Value && !Symbols.Esp32s3PartitionTable.Value && !Symbols.Esp32s3Spiram.Value)
        {
            EspressifSpiflash = this.Config<bool>("ESPRESSIF_SPIFLASH")
                .Prompt("SPI Flash (User Storage)")
                .Default(false)
                .Help("Enable SPI Flash driver for general storage support. This allows\nmounting an MTD partition at a configurable region in flash.\nWhen using partition table on SPIRAM, legacy drivers for SPI Flash\nused instead, making this option not available.");
        }

        if (!Symbols.ArchChipEsp32.Value)
        {
            EspressifDedicatedGpio = this.Config<bool>("ESPRESSIF_DEDICATED_GPIO")
                .Prompt("Dedicated GPIO")
                .Default(false)
                .Help("Enable dedicated GPIO support for faster response time.\nDedicated GPIO is suitable for faster response times required\napplications like simulate serial/parallel interfaces in a bit-banging way.\nIt can work as pin grouping and you can use any pin up to 8 pins for\ninput and 8 pins for output for dedicated gpio in total.");
        }

        EspressifGpioIrq = this.Config<bool>("ESPRESSIF_GPIO_IRQ")
            .Prompt("GPIO pin interrupts")
            .Default(false)
            .Help("Enable support for interrupting GPIO pins.");

        if (EspressifDedicatedGpio.Value && Symbols.ArchChipEsp32s2.Value)
        {
            EspressifDedicatedGpioIrq = this.Config<bool>("ESPRESSIF_DEDICATED_GPIO_IRQ")
                .Prompt("Dedicated GPIO IRQ")
                .Default(false)
                .Help("Enable dedicated GPIO IRQ support");
        }

        if (EspressifLedc.Value)
        {
            LedcConfiguration = this.Add(new EspressifLedcConfigurationMenu());
        }

        BootloaderAndImageConfiguration = this.Add(new EspressifBootloaderAndImageConfigurationMenu());

        LpCoreLowPowerCoreCoprocessorConfiguration = this.Add(new EspressifLpCoreLowPowerCoreCoprocessorConfigurationMenu());

        PmConfiguration = this.Add(new EspressifPmConfigurationMenu());

        if (EspPcnt.Value)
        {
            PulseCounterPcntConfiguration = this.Add(new EspressifPulseCounterPcntConfigurationMenu());
        }

        if (EspressifTemp.Value)
        {
            InternalTemperatureSensorConfiguration = this.Add(new EspressifInternalTemperatureSensorConfigurationMenu());
        }

        if (EspressifI2s.Value)
        {
            I2sConfiguration = this.Add(new EspressifI2sConfigurationMenu());
        }

        if (EspressifI2cBitbang.Value)
        {
            I2cBitbangConfiguration = this.Add(new EspressifI2cBitbangConfigurationMenu());
        }

        if (EspressifSpiBitbang.Value)
        {
            SpiBitbangConfiguration = this.Add(new EspressifSpiBitbangConfigurationMenu());
        }

        EspressifHaveOtaPartition = this.Config<bool>("ESPRESSIF_HAVE_OTA_PARTITION")
            .Default(false);

        SpiFlashConfiguration = this.Add(new EspressifSpiFlashConfigurationMenu());

        EspressifWireless = this.Config<bool>("ESPRESSIF_WIRELESS")
            .Default(false)
            .Help("Enable Wireless support");
        if (Symbols.EspressifWireless.Value)
        {
            Symbols.Net.Value = true;
            Symbols.ArchPhyInterrupt.Value = true;
            if (Symbols.ArchChipEsp32s2.Value)
            {
                Symbols.Esp32s2Rng.Value = true;
            }
            if (Symbols.ArchChipEsp32s2.Value)
            {
                Symbols.Esp32s2RtTimer.Value = true;
            }
            if (Symbols.ArchChipEsp32s2.Value)
            {
                Symbols.Esp32s2Timer0.Value = true;
            }
            if (Symbols.ArchChipEsp32s3.Value)
            {
                Symbols.Esp32s3Rng.Value = true;
            }
            if (Symbols.ArchChipEsp32s3.Value)
            {
                Symbols.Esp32s3RtTimer.Value = true;
            }
            if (Symbols.ArchChipEsp32s3.Value)
            {
                Symbols.Esp32s3Timer0.Value = true;
            }
            if (Symbols.ArchChipEsp32.Value)
            {
                Symbols.Esp32Rng.Value = true;
            }
            if (Symbols.ArchChipEsp32.Value)
            {
                Symbols.Esp32RtTimer.Value = true;
            }
            if (Symbols.ArchChipEsp32.Value)
            {
                Symbols.Esp32Timer0.Value = true;
            }
        }

        EspressifWifi = this.Config<bool>("ESPRESSIF_WIFI")
            .Prompt("Wi-Fi")
            .Default(false)
            .Help("Enable Wi-Fi support");
        if (Symbols.EspressifWifi.Value)
        {
            Symbols.EspressifWireless.Value = true;
        }

        if (Symbols.ArchChipEsp32s3.Value || Symbols.ArchChipEsp32.Value)
        {
            EspressifBle = this.Config<bool>("ESPRESSIF_BLE")
                .Prompt("BLE")
                .Default(false)
                .Help("Enable BLE support.");
            if (Symbols.EspressifBle.Value)
            {
                Symbols.EspressifWireless.Value = true;
                if (Symbols.Smp.Value && Symbols.ArchChipEsp32.Value)
                {
                    Symbols.BluetoothTxcmdPinnedToCore.Value = true;
                }
                if (Symbols.ArchChipEsp32.Value)
                {
                    Symbols.BluetoothCntrlHostFlowDisable.Value = true;
                }
            }
        }

        if (EspressifWifi.Value && EspressifBle.Value)
        {
            EspCoexSwCoexistEnable = this.Config<bool>("ESP_COEX_SW_COEXIST_ENABLE")
                .Prompt("Software WiFi/Bluetooth/IEEE 802.15.4 coexistence")
                .Default(true)
                .Help("If enabled, WiFi & Bluetooth coexistence is controlled by software rather than hardware.\nRecommended for heavy traffic scenarios. Both coexistence configuration options are\nautomatically managed, no user intervention is required.\nIf only Bluetooth is used, it is recommended to disable this option to reduce binary file\nsize.");
        }

        if (EspressifWifi.Value && EspressifBle.Value)
        {
            EspressifWifiBtCoexist = this.Config<bool>("ESPRESSIF_WIFI_BT_COEXIST", isMenu: true)
                .Prompt("Wi-Fi and BT coexist")
                .Default(true, when: () => EspressifWifi.Value && EspressifBle.Value)
                .Default(false);
            if (Symbols.EspressifWifiBtCoexist.Value)
            {
                Symbols.EspressifWifiStaDisconnectPm.Value = true;
            }
        }

        if (EspressifWifi.Value)
        {
            WiFiConfiguration = this.Add(new EspressifWiFiConfigurationMenu());
        }

        if (EspressifWireless.Value)
        {
            if (Symbols.WirelessPktradio.Value)
            {
                EspressifEspnowPktradio = this.Config<bool>("ESPRESSIF_ESPNOW_PKTRADIO")
                    .Prompt("ESPNOW pktradio support")
                    .Default(false)
                    .Help("Enable using espnow for pktradio, the addressing of nodes is\nbased on a PANID and PANADDRESS. Node communication is limited\nto nodes with the same PANID. There is a direct relation\nbetween the PANADDRESS and the ipv6 address of a node:\n  PANADDRESS: 0xaabb\n  ipv6 address: AAAA 0000 0000 0000 0000 00ff fe00 bbaa\nFor local link AAAA is fe80.");
            }
        }

        if (EspressifEspnowPktradio.Value)
        {
            EspressifEspnowPktradioFramelen = this.Config<int>("ESPRESSIF_ESPNOW_PKTRADIO_FRAMELEN")
                .Prompt("ESPNOW pktradio frame length")
                .Range(static () => RuleValue.From("127"), static () => RuleValue.From("250"))
                .Default(196)
                .Help("Frame size used for espnow transmissions. Ensure that this is\nset equal for all nodes.");

            EspressifEspnowPktradioPanid = this.Config<Hex>("ESPRESSIF_ESPNOW_PKTRADIO_PANID")
                .Prompt("ESPNOW pktradio node panid")
                .Range(static () => RuleValue.From("0x0"), static () => RuleValue.From("0xffff"))
                .Default(static () => RuleValue.From("0x0"))
                .Help("PANID for espnow pktradio.");

            EspressifEspnowPktradioPanaddr = this.Config<Hex>("ESPRESSIF_ESPNOW_PKTRADIO_PANADDR")
                .Prompt("ESPNOW pktradio node address")
                .Range(static () => RuleValue.From("0x0"), static () => RuleValue.From("0xffff"))
                .Default(static () => RuleValue.From("0xfffe"))
                .Help("PANADDRESS for espnow pktradio.");
        }

        EspPhyIrqstateFlagsNumber = this.Config<int>("ESP_PHY_IRQSTATE_FLAGS_NUMBER")
            .Prompt("Number of IRQ status lists for PHY initialization")
            .Default(3)
            .Help("The number of IRQ status lists to be saved when PHY enter a critical state multiple times\nat the same time during initialization.");

        if (EspressifBle.Value)
        {
            BleConfiguration = this.Add(new EspressifBleConfigurationMenu());
        }

        EspressifHrTimer = this.Config<bool>("ESPRESSIF_HR_TIMER")
            .Default(static () => Symbols.RtcDriver.Value)
            .Help("A high-resolution hardware timer for supporting the management of\nkernel events.\nThe HR Timer is built on top of the System Timer (SYSTIMER) peripheral.\nTimer callbacks are dispatched from a high-priority kernel task.");
    }
}

internal sealed class EspressifLogLevelMenu : Menu
{
    public Config<bool> EspressifLogLevelNone { get; private set; } = null!;
    public Config<bool> EspressifLogLevelError { get; private set; } = null!;
    public Config<bool> EspressifLogLevelWarn { get; private set; } = null!;
    public Config<bool> EspressifLogLevelInfo { get; private set; } = null!;
    public Config<bool> EspressifLogLevelDebug { get; private set; } = null!;
    public Config<bool> EspressifLogLevelVerbose { get; private set; } = null!;
    public Config<int> EspressifLogLevel { get; private set; } = null!;

    internal EspressifLogLevelMenu() : base("Espressif Log Level")
    {
        this.VisibleWhen(static () => Symbols.DebugFeatures.Value);
        if (!Symbols.DebugFeatures.Value && !Symbols.DebugError.Value && !Symbols.DebugWarn.Value && !Symbols.DebugInfo.Value)
        {
            EspressifLogLevelNone = this.Config<bool>("ESPRESSIF_LOG_LEVEL_NONE")
                .Prompt("NONE")
                .Default(true)
                .Help("No log output from Espressif log messages.");
        }

        if (Symbols.DebugError.Value)
        {
            EspressifLogLevelError = this.Config<bool>("ESPRESSIF_LOG_LEVEL_ERROR")
                .Prompt("ERROR")
                .Default(true)
                .Help("Display critical errors from Espressif log messages.");
        }

        if (Symbols.DebugWarn.Value)
        {
            EspressifLogLevelWarn = this.Config<bool>("ESPRESSIF_LOG_LEVEL_WARN")
                .Prompt("WARN")
                .Default(true)
                .Help("Display warning messages from Espressif log messages.");
        }

        if (Symbols.DebugInfo.Value)
        {
            EspressifLogLevelInfo = this.Config<bool>("ESPRESSIF_LOG_LEVEL_INFO")
                .Prompt("INFO")
                .Default(true)
                .Help("Display information messages from Espressif log messages.");
        }

        if (Symbols.DebugInfo.Value)
        {
            EspressifLogLevelDebug = this.Config<bool>("ESPRESSIF_LOG_LEVEL_DEBUG")
                .Prompt("DEBUG")
                .Default(false)
                .Help("Display extra information from Espressif log messages.");
        }

        if (Symbols.DebugInfo.Value)
        {
            EspressifLogLevelVerbose = this.Config<bool>("ESPRESSIF_LOG_LEVEL_VERBOSE")
                .Prompt("VERBOSE")
                .Default(false)
                .Help("Display bigger chunks of debugging information, or frequent messages\nwhich can potentially flood the output from Espressif log messages.");
        }

        EspressifLogLevel = this.Config<int>("ESPRESSIF_LOG_LEVEL")
            .Default(5, when: () => EspressifLogLevelVerbose.Value)
            .Default(4, when: () => EspressifLogLevelDebug.Value)
            .Default(3, when: () => EspressifLogLevelInfo.Value)
            .Default(2, when: () => EspressifLogLevelWarn.Value)
            .Default(1, when: () => EspressifLogLevelError.Value)
            .Default(0, when: () => EspressifLogLevelNone.Value);
    }
}

internal sealed class EspressifInterruptConfigurationMenu : Menu
{
    public Config<bool> EspressifIramIsrDebug { get; private set; } = null!;

    internal EspressifInterruptConfigurationMenu() : base("Interrupt Configuration")
    {
        EspressifIramIsrDebug = this.Config<bool>("ESPRESSIF_IRAM_ISR_DEBUG")
            .Prompt("Enable debugging of the IRAM-enabled interrupts")
            .Default(false)
            .Help("This option enables keeping track of the IRAM-enabled interrupts by\nregistering its execution when non-IRAM interrupts are disabled. It\nkeeps track of the IRQ executed and register how many times since\nboot it was executed.");
    }
}

internal sealed class EspressifVirtualEFuseOptionsMenu : Menu
{
    public Config<Hex> EspressifEfuseVirtualKeepInFlashOffset { get; private set; } = null!;
    public Config<Hex> EspressifEfuseVirtualKeepInFlashSize { get; private set; } = null!;

    internal EspressifVirtualEFuseOptionsMenu() : base("Virtual E-Fuse Options")
    {
        EspressifEfuseVirtualKeepInFlashOffset = this.Config<Hex>("ESPRESSIF_EFUSE_VIRTUAL_KEEP_IN_FLASH_OFFSET")
            .Prompt("Virtual E-Fuses offset in flash")
            .Default(static () => RuleValue.From("0x10000"), when: static () => Symbols.EspressifBootloaderMcuboot.Value)
            .Default(static () => RuleValue.From("0x250000"), when: static () => !Symbols.EspressifBootloaderMcuboot.Value)
            .Help("Offset in flash where the E-Fuses will be stored when using the \"E-Fuses size to keep in flash\" option.");

        EspressifEfuseVirtualKeepInFlashSize = this.Config<Hex>("ESPRESSIF_EFUSE_VIRTUAL_KEEP_IN_FLASH_SIZE")
            .Prompt("Virtual E-Fuses size to keep in flash")
            .Default(static () => RuleValue.From("0x2000"))
            .Help("Size of E-Fuse region to keep in flash.");
    }
}

internal sealed class EspressifLedcConfigurationMenu : Menu
{
    public Config<Hex> EspressifLedcHpoint { get; private set; } = null!;
    public Config<bool> EspressifLedcTimer0 { get; private set; } = null!;
    public Config<int> EspressifLedcTimer0Channels { get; private set; } = null!;
    public Config<int> EspressifLedcTimer0Resolution { get; private set; } = null!;
    public Config<bool> EspressifLedcTimer1 { get; private set; } = null!;
    public Config<int> EspressifLedcTimer1Channels { get; private set; } = null!;
    public Config<int> EspressifLedcTimer1Resolution { get; private set; } = null!;
    public Config<bool> EspressifLedcTimer2 { get; private set; } = null!;
    public Config<int> EspressifLedcTimer2Channels { get; private set; } = null!;
    public Config<int> EspressifLedcTimer2Resolution { get; private set; } = null!;
    public Config<bool> EspressifLedcTimer3 { get; private set; } = null!;
    public Config<int> EspressifLedcTimer3Channels { get; private set; } = null!;
    public Config<int> EspressifLedcTimer3Resolution { get; private set; } = null!;
    public Config<int> EspressifLedcChannel0Pin { get; private set; } = null!;
    public Config<int> EspressifLedcChannel1Pin { get; private set; } = null!;
    public Config<int> EspressifLedcChannel2Pin { get; private set; } = null!;
    public Config<int> EspressifLedcChannel3Pin { get; private set; } = null!;
    public Config<int> EspressifLedcChannel4Pin { get; private set; } = null!;
    public Config<int> EspressifLedcChannel5Pin { get; private set; } = null!;
    public Config<int> EspressifLedcChannel6Pin { get; private set; } = null!;
    public Config<int> EspressifLedcChannel7Pin { get; private set; } = null!;

    internal EspressifLedcConfigurationMenu() : base("LEDC configuration")
    {
        EspressifLedcHpoint = this.Config<Hex>("ESPRESSIF_LEDC_HPOINT")
            .Prompt("LEDC hpoint value")
            .Default(static () => RuleValue.From("0x0000"))
            .Range(static () => RuleValue.From("0x0"), static () => RuleValue.From("1048575"))
            .Help("This value sets the start point of the pulse within each timer period,\nmeasured in timer ticks. It allows adjusting the phase of the signal.");

        EspressifLedcTimer0 = this.Config<bool>("ESPRESSIF_LEDC_TIMER0", isMenu: true)
            .Prompt("Timer 0")
            .Default(false);

        if (EspressifLedcTimer0.Value)
        {
            EspressifLedcTimer0Channels = this.Config<int>("ESPRESSIF_LEDC_TIMER0_CHANNELS")
                .Prompt("Number of Timer 0 channels")
                .Default(2, when: static () => Symbols.PwmNchannels.Raw > RuleValue.From("1"))
                .Default(1, when: static () => Symbols.PwmNchannels.Raw == RuleValue.From("1"))
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("6"));

            EspressifLedcTimer0Resolution = this.Config<int>("ESPRESSIF_LEDC_TIMER0_RESOLUTION")
                .Prompt("Timer 0 resolution")
                .Default(12)
                .Range(static () => RuleValue.From("1"), static () => RuleValue.From("14"))
                .Help("Timer resolution in bits. The resolution is the number of bits used to by the timer\ncounter to generate the PWM signal. The duty cycle provided by the upper layers\nwill be scaled to fit the resolution.");
        }

        EspressifLedcTimer1 = this.Config<bool>("ESPRESSIF_LEDC_TIMER1", isMenu: true)
            .Prompt("Timer 1")
            .Default(false);

        if (EspressifLedcTimer1.Value)
        {
            EspressifLedcTimer1Channels = this.Config<int>("ESPRESSIF_LEDC_TIMER1_CHANNELS")
                .Prompt("Number of Timer 1 channels")
                .Default(2, when: static () => Symbols.PwmNchannels.Raw > RuleValue.From("1"))
                .Default(1, when: static () => Symbols.PwmNchannels.Raw == RuleValue.From("1"))
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("6"));

            EspressifLedcTimer1Resolution = this.Config<int>("ESPRESSIF_LEDC_TIMER1_RESOLUTION")
                .Prompt("Timer 1 resolution")
                .Default(12)
                .Range(static () => RuleValue.From("1"), static () => RuleValue.From("14"))
                .Help("Timer resolution in bits. The resolution is the number of bits used to by the timer\ncounter to generate the PWM signal. The duty cycle provided by the upper layers\nwill be scaled to fit the resolution.");
        }

        EspressifLedcTimer2 = this.Config<bool>("ESPRESSIF_LEDC_TIMER2", isMenu: true)
            .Prompt("Timer 2")
            .Default(false);

        if (EspressifLedcTimer2.Value)
        {
            EspressifLedcTimer2Channels = this.Config<int>("ESPRESSIF_LEDC_TIMER2_CHANNELS")
                .Prompt("Number of Timer 2 channels")
                .Default(2, when: static () => Symbols.PwmNchannels.Raw > RuleValue.From("1"))
                .Default(1, when: static () => Symbols.PwmNchannels.Raw == RuleValue.From("1"))
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("6"));

            EspressifLedcTimer2Resolution = this.Config<int>("ESPRESSIF_LEDC_TIMER2_RESOLUTION")
                .Prompt("Timer 2 resolution")
                .Default(12)
                .Range(static () => RuleValue.From("1"), static () => RuleValue.From("14"))
                .Help("Timer resolution in bits. The resolution is the number of bits used to by the timer\ncounter to generate the PWM signal. The duty cycle provided by the upper layers\nwill be scaled to fit the resolution.");
        }

        EspressifLedcTimer3 = this.Config<bool>("ESPRESSIF_LEDC_TIMER3", isMenu: true)
            .Prompt("Timer 3")
            .Default(false);

        if (EspressifLedcTimer3.Value)
        {
            EspressifLedcTimer3Channels = this.Config<int>("ESPRESSIF_LEDC_TIMER3_CHANNELS")
                .Prompt("Number of Timer 3 channels")
                .Default(2, when: static () => Symbols.PwmNchannels.Raw > RuleValue.From("1"))
                .Default(1, when: static () => Symbols.PwmNchannels.Raw == RuleValue.From("1"))
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("6"));

            EspressifLedcTimer3Resolution = this.Config<int>("ESPRESSIF_LEDC_TIMER3_RESOLUTION")
                .Prompt("Timer 3 resolution")
                .Default(12)
                .Range(static () => RuleValue.From("1"), static () => RuleValue.From("14"))
                .Help("Timer resolution in bits. The resolution is the number of bits used to by the timer\ncounter to generate the PWM signal. The duty cycle provided by the upper layers\nwill be scaled to fit the resolution.");
        }

        if (!Symbols.Esp32s2Ledc.Value && !Symbols.Esp32s3Ledc.Value)
        {
            EspressifLedcChannel0Pin = this.Config<int>("ESPRESSIF_LEDC_CHANNEL0_PIN")
                .Prompt("Channel 0 pin")
                .Default(2)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("48"), when: static () => Symbols.ArchChipEsp32s3.Value)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("46"), when: static () => Symbols.ArchChipEsp32s2.Value);

            EspressifLedcChannel1Pin = this.Config<int>("ESPRESSIF_LEDC_CHANNEL1_PIN")
                .Prompt("Channel 1 pin")
                .Default(3)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("48"), when: static () => Symbols.ArchChipEsp32s3.Value)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("46"), when: static () => Symbols.ArchChipEsp32s2.Value);

            EspressifLedcChannel2Pin = this.Config<int>("ESPRESSIF_LEDC_CHANNEL2_PIN")
                .Prompt("Channel 2 pin")
                .Default(4)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("48"), when: static () => Symbols.ArchChipEsp32s3.Value)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("46"), when: static () => Symbols.ArchChipEsp32s2.Value);

            EspressifLedcChannel3Pin = this.Config<int>("ESPRESSIF_LEDC_CHANNEL3_PIN")
                .Prompt("Channel 3 pin")
                .Default(5)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("48"), when: static () => Symbols.ArchChipEsp32s3.Value)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("46"), when: static () => Symbols.ArchChipEsp32s2.Value);

            if (Symbols.PwmNchannels.Raw > RuleValue.From("1"))
            {
                EspressifLedcChannel4Pin = this.Config<int>("ESPRESSIF_LEDC_CHANNEL4_PIN")
                    .Prompt("Channel 4 pin")
                    .Default(6)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("48"), when: static () => Symbols.ArchChipEsp32s3.Value)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("46"), when: static () => Symbols.ArchChipEsp32s2.Value);

                EspressifLedcChannel5Pin = this.Config<int>("ESPRESSIF_LEDC_CHANNEL5_PIN")
                    .Prompt("Channel 5 pin")
                    .Default(7)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("48"), when: static () => Symbols.ArchChipEsp32s3.Value)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("46"), when: static () => Symbols.ArchChipEsp32s2.Value);

                EspressifLedcChannel6Pin = this.Config<int>("ESPRESSIF_LEDC_CHANNEL6_PIN")
                    .Prompt("Channel 6 pin")
                    .Default(8)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("48"), when: static () => Symbols.ArchChipEsp32s3.Value)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("46"), when: static () => Symbols.ArchChipEsp32s2.Value);

                EspressifLedcChannel7Pin = this.Config<int>("ESPRESSIF_LEDC_CHANNEL7_PIN")
                    .Prompt("Channel 7 pin")
                    .Default(9)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("48"), when: static () => Symbols.ArchChipEsp32s3.Value)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("46"), when: static () => Symbols.ArchChipEsp32s2.Value);
            }
        }
    }
}

internal sealed class EspressifBootloaderAndImageConfigurationMenu : Menu
{
    public enum EspressifSecureFlashEncryptionMode { Development, Release }
    public Config<bool> EspressifBootloaderMcuboot { get; private set; } = null!;
    public Config<bool> EspressifSecureFlashEncEnabled { get; private set; } = null!;
    public Config<bool> EspressifSecureFlashUartBootloaderAllowEnc { get; private set; } = null!;
    public Config<bool> EspressifSecureFlashUartBootloaderAllowDec { get; private set; } = null!;
    public Config<bool> EspressifSecureFlashUartBootloaderAllowCache { get; private set; } = null!;
    public Choice<EspressifSecureFlashEncryptionMode> SelectedEspressifSecureFlashEncryptionMode { get; private set; } = null!;
    public Config<bool> EspressifSecureFlashEncUseHostKey { get; private set; } = null!;
    public Config<string> EspressifSecureFlashEncHostKeyName { get; private set; } = null!;
    public Config<bool> EspressifSecureFlashEncFlashDeviceEncrypted { get; private set; } = null!;

    internal EspressifBootloaderAndImageConfigurationMenu() : base("Bootloader and Image Configuration")
    {
        EspressifBootloaderMcuboot = this.Config<bool>("ESPRESSIF_BOOTLOADER_MCUBOOT")
            .Help("Enables the Espressif port of MCUboot to be used as 2nd stage bootloader.");

        if (EspressifBootloaderMcuboot.Value)
        {
            EspressifSecureFlashEncEnabled = this.Config<bool>("ESPRESSIF_SECURE_FLASH_ENC_ENABLED")
                .Prompt("Enable Flash Encryption on boot (READ DOCS FIRST)")
                .Default(false)
                .Help("If this option is set, flash contents will be encrypted by the bootloader on first boot.\n\nNote: After first boot, the system will be permanently encrypted. Re-flashing an encrypted\nsystem is complicated and not always possible.\n\nRead https://docs.espressif.com/projects/esp-idf/en/latest/security/flash-encryption.html\nbefore enabling.");
            if (Symbols.EspressifSecureFlashEncEnabled.Value)
            {
                Symbols.EspressifEfuse.Value = true;
            }
        }

        if (EspressifSecureFlashEncEnabled.Value)
        {
            if (Symbols.EspressifSecureFlashEncryptionModeDevelopment.Value)
            {
                EspressifSecureFlashUartBootloaderAllowEnc = this.Config<bool>("ESPRESSIF_SECURE_FLASH_UART_BOOTLOADER_ALLOW_ENC")
                    .Prompt("Leave UART bootloader encryption enabled")
                    .Default(false)
                    .Help("If not set (default), the bootloader will permanently disable UART bootloader encryption access on\nfirst boot. If set, the UART bootloader will still be able to access hardware encryption.\n\nIt is recommended to only set this option in testing environments.");
            }

            if (Symbols.EspressifSecureFlashEncryptionModeDevelopment.Value)
            {
                EspressifSecureFlashUartBootloaderAllowDec = this.Config<bool>("ESPRESSIF_SECURE_FLASH_UART_BOOTLOADER_ALLOW_DEC")
                    .Prompt("Leave UART bootloader decryption enabled")
                    .Default(false)
                    .Help("If not set (default), the bootloader will permanently disable UART bootloader decryption access on\nfirst boot. If set, the UART bootloader will still be able to access hardware decryption.\n\nOnly set this option in testing environments. Setting this option allows complete bypass of flash\nencryption.");
            }

            if (Symbols.EspressifSecureFlashEncryptionModeDevelopment.Value)
            {
                EspressifSecureFlashUartBootloaderAllowCache = this.Config<bool>("ESPRESSIF_SECURE_FLASH_UART_BOOTLOADER_ALLOW_CACHE")
                    .Prompt("Leave UART bootloader flash cache enabled")
                    .Default(false)
                    .Help("If not set (default), the bootloader will permanently disable UART bootloader flash cache access on\nfirst boot. If set, the UART bootloader will still be able to access the flash cache.\n\nOnly set this option in testing environments.");
            }

            SelectedEspressifSecureFlashEncryptionMode = this.Choice<EspressifSecureFlashEncryptionMode>("ESPRESSIF_SECURE_FLASH_ENCRYPTION_MODE", choice =>
            {
                choice.Prompt("Enable usage mode");
                choice.Default(EspressifSecureFlashEncryptionMode.Development);
                choice.Help("By default, Development mode is enabled which allows ROM download mode to perform Flash Encryption\noperations (plaintext is sent to the device, and it encrypts it internally and writes ciphertext\nto flash). This mode is not secure, it's possible for an attacker to write their own chosen plaintext\nto flash.\n\nRelease mode should always be selected for production or manufacturing. Once enabled it's no longer\npossible for the device in ROM Download Mode to use the Flash Encryption hardware.\n\nRefer to the Flash Encryption section of the ESP-IDF Programmer's Guide for details:\nhttps://docs.espressif.com/projects/esp-idf/en/latest/esp32/security/flash-encryption.html#flash-encryption-configuration");

                choice.Option(EspressifSecureFlashEncryptionMode.Development, "ESPRESSIF_SECURE_FLASH_ENCRYPTION_MODE_DEVELOPMENT", "Development (NOT SECURE)");
                if (choice.Is(EspressifSecureFlashEncryptionMode.Development))
                {
                    Symbols.EspressifSecureFlashUartBootloaderAllowEnc.Value = true;
                }

                choice.Option(EspressifSecureFlashEncryptionMode.Release, "ESPRESSIF_SECURE_FLASH_ENCRYPTION_MODE_RELEASE", "Release");
            });

            EspressifSecureFlashEncUseHostKey = this.Config<bool>("ESPRESSIF_SECURE_FLASH_ENC_USE_HOST_KEY")
                .Prompt("Require user provided encryption key for flash encryption")
                .Default(true)
                .Help("This option enables the requirement of a host generated flash encryption key.\n\nIf not selected, a random key will be generated by the bootloader on first boot.\nIn this case, the user will not have access to the key and will be unable to reuse it.");

            if (EspressifSecureFlashEncUseHostKey.Value)
            {
                EspressifSecureFlashEncHostKeyName = this.Config<string>("ESPRESSIF_SECURE_FLASH_ENC_HOST_KEY_NAME")
                    .Prompt("Path to flash encryption key")
                    .Default("flash_enc_key.bin")
                    .Help("Path to the key file used to encrypt the flash.\n\nThis key is in a binary format and is generated by espsecure application.\n\nPath is evaluated relative to the NuttX root directory.\n\nYou can generate a new signing key by running the following command:\n$ espsecure.py generate_flash_encryption_key <key_name>");
            }

            if (SelectedEspressifSecureFlashEncryptionMode.Is(EspressifSecureFlashEncryptionMode.Development))
            {
                if (!Symbols.EspressifEfuseVirtual.Value)
                {
                    EspressifSecureFlashEncFlashDeviceEncrypted = this.Config<bool>("ESPRESSIF_SECURE_FLASH_ENC_FLASH_DEVICE_ENCRYPTED")
                        .Prompt("Device is already encrypted")
                        .Default(false)
                        .Help("Append --encrypt to esptool.py write_flash command.\n\nThis option is useful when the device already has a flash encryption key,\nand the user wants to simply flash a new firmware to it, using the key already present.\nIf requires that the DEVELOPMENT mode is set, it is not possible to reflash\nin RELEASE mode.");
                }
            }
        }
    }
}

internal sealed class EspressifLpCoreLowPowerCoreCoprocessorConfigurationMenu : Menu
{
    public Config<bool> EspressifUseUlpRiscvCore { get; private set; } = null!;

    internal EspressifLpCoreLowPowerCoreCoprocessorConfigurationMenu() : base("LP Core (Low-power core) Coprocessor Configuration")
    {
        if (Symbols.ArchChipEsp32s3.Value || Symbols.ArchChipEsp32s2.Value)
        {
            EspressifUseUlpRiscvCore = this.Config<bool>("ESPRESSIF_USE_ULP_RISCV_CORE")
                .Default(true, when: static () => Symbols.ArchChipEsp32s2.Raw & Symbols.Esp32s2UlpCoprocReserveMem.Raw > RuleValue.From("0"))
                .Default(false);
        }
    }
}

internal sealed class EspressifPmConfigurationMenu : Menu
{
    public Config<bool> EspressifAutoSleep { get; private set; } = null!;
    public Config<bool> PmExt1Wakeup { get; private set; } = null!;
    public EspressifPmExt1WakeupSourcesMenu PmExt1WakeupSources { get; private set; } = null!;
    public Config<bool> PmExt0Wakeup { get; private set; } = null!;
    public EspressifPmExt0WakeupSourcesMenu PmExt0WakeupSources { get; private set; } = null!;
    public Config<bool> PmUlpWakeup { get; private set; } = null!;
    public Config<bool> PmGpioWakeup { get; private set; } = null!;
    public EspressifPmGpioWakeupSourcesMenu PmGpioWakeupSources { get; private set; } = null!;
    public Config<bool> PmUartWakeup { get; private set; } = null!;
    public EspressifPmUartWakeupSourcesMenu PmUartWakeupSources { get; private set; } = null!;
    public Config<int> PmAlarmSec { get; private set; } = null!;
    public Config<int> PmAlarmNsec { get; private set; } = null!;
    public Config<int> PmSleepWakeupSec { get; private set; } = null!;
    public Config<int> PmSleepWakeupNsec { get; private set; } = null!;

    internal EspressifPmConfigurationMenu() : base("PM Configuration")
    {
        if (!Symbols.ArchChipEsp32h2.Value)
        {
            EspressifAutoSleep = this.Config<bool>("ESPRESSIF_AUTO_SLEEP")
                .Prompt("Auto-sleep")
                .Default(false)
                .Help("Enable Auto-sleep");
            if (Symbols.EspressifAutoSleep.Value)
            {
                Symbols.Pm.Value = true;
                Symbols.EspressifHrTimer.Value = true;
                if (Symbols.ArchChipEsp32.Value)
                {
                    Symbols.Esp32Tickless.Value = true;
                }
            }
        }

        if (Symbols.Pm.Value)
        {
            PmExt1Wakeup = this.Config<bool>("PM_EXT1_WAKEUP")
                .Prompt("PM EXT1 Wakeup")
                .Default(false)
                .Help("Enable EXT1 wakeup functionality.\nThis allows the system to wake up from PM_STANDBY or PM_SLEEP\nwhen a GPIO pin configured as an EXT1 wakeup source is triggered.");

            if (PmExt1Wakeup.Value)
            {
                PmExt1WakeupSources = this.Add(new EspressifPmExt1WakeupSourcesMenu());
            }

            PmExt0Wakeup = this.Config<bool>("PM_EXT0_WAKEUP")
                .Prompt("PM EXT0 Wakeup")
                .Default(false)
                .Help("Enable EXT0 wakeup functionality.\nThis allows the system to wake up from PM_STANDBY or PM_SLEEP\nwhen a GPIO pin configured as an EXT0 wakeup source is triggered.");

            if (PmExt0Wakeup.Value)
            {
                PmExt0WakeupSources = this.Add(new EspressifPmExt0WakeupSourcesMenu());
            }

            if (!Symbols.ArchChipEsp32.Value)
            {
                PmUlpWakeup = this.Config<bool>("PM_ULP_WAKEUP")
                    .Prompt("PM ULP Wakeup")
                    .Default(false)
                    .Help("Enable ULP coprocessor wakeup functionality.\nThis allows the system to wake up from PM_STANDBY or PM_SLEEP\nwhen ULP app triggers HP core to wakeup with \"ulp_lp_core_wakeup_main_processor\"\ncall on ULP app.");
            }

            PmGpioWakeup = this.Config<bool>("PM_GPIO_WAKEUP")
                .Prompt("PM GPIO Wakeup")
                .Default(false)
                .Help("Enable GPIO wakeup functionality.\nThis allows the system to wake up from PM_STANDBY\nwhen a GPIO pin configured as wakeup source is triggered.");

            if (PmGpioWakeup.Value)
            {
                PmGpioWakeupSources = this.Add(new EspressifPmGpioWakeupSourcesMenu());
            }

            if (Symbols.Esp32Uart0.Value || Symbols.Esp32Uart1.Value || Symbols.Esp32s3Uart0.Value || Symbols.Esp32s3Uart1.Value)
            {
                PmUartWakeup = this.Config<bool>("PM_UART_WAKEUP")
                    .Prompt("PM UART Wakeup")
                    .Default(false)
                    .Help("Enable UART wakeup functionality.\nThis allows the system to wake up from PM_STANDBY\nwhen a UART configured as an UART wakeup source is triggered.");
            }

            if (PmUartWakeup.Value)
            {
                PmUartWakeupSources = this.Add(new EspressifPmUartWakeupSourcesMenu());
            }

            PmAlarmSec = this.Config<int>("PM_ALARM_SEC")
                .Prompt("PM_STANDBY delay (seconds)")
                .Default(15)
                .Help("Number of seconds to wait in PM_STANDBY mode.");

            PmAlarmNsec = this.Config<int>("PM_ALARM_NSEC")
                .Prompt("PM_STANDBY delay (nanoseconds)")
                .Default(0)
                .Help("Number of additional nanoseconds to wait in PM_STANDBY mode.");

            PmSleepWakeupSec = this.Config<int>("PM_SLEEP_WAKEUP_SEC")
                .Prompt("PM_SLEEP delay (seconds)")
                .Default(20)
                .Help("Number of seconds to wait in PM_SLEEP.");

            PmSleepWakeupNsec = this.Config<int>("PM_SLEEP_WAKEUP_NSEC")
                .Prompt("PM_SLEEP delay (nanoseconds)")
                .Default(0)
                .Help("Number of additional nanoseconds to wait in PM_SLEEP.");
        }
    }
}

internal sealed class EspressifPulseCounterPcntConfigurationMenu : Menu
{
    public Config<bool> EspPcntTestMode { get; private set; } = null!;
    public Config<int> EspPcntHighLimit { get; private set; } = null!;
    public Config<int> EspPcntLowLimit { get; private set; } = null!;
    public Config<bool> EspPcntAsQe { get; private set; } = null!;
    public Config<bool> EspPcntU0 { get; private set; } = null!;
    public Config<bool> EspPcntU0Qe { get; private set; } = null!;
    public Config<int> EspPcntU0Ch0EdgePin { get; private set; } = null!;
    public Config<int> EspPcntU0Ch0LevelPin { get; private set; } = null!;
    public Config<int> EspPcntU0Ch1EdgePin { get; private set; } = null!;
    public Config<int> EspPcntU0Ch1LevelPin { get; private set; } = null!;
    public Config<bool> EspPcntU0FilterEn { get; private set; } = null!;
    public Config<int> EspPcntU0FilterThres { get; private set; } = null!;
    public Config<bool> EspPcntU1 { get; private set; } = null!;
    public Config<bool> EspPcntU1Qe { get; private set; } = null!;
    public Config<int> EspPcntU1Ch0EdgePin { get; private set; } = null!;
    public Config<int> EspPcntU1Ch0LevelPin { get; private set; } = null!;
    public Config<int> EspPcntU1Ch1EdgePin { get; private set; } = null!;
    public Config<int> EspPcntU1Ch1LevelPin { get; private set; } = null!;
    public Config<bool> EspPcntU1FilterEn { get; private set; } = null!;
    public Config<int> EspPcntU1FilterThres { get; private set; } = null!;
    public Config<bool> EspPcntU2 { get; private set; } = null!;
    public Config<bool> EspPcntU2Qe { get; private set; } = null!;
    public Config<int> EspPcntU2Ch0EdgePin { get; private set; } = null!;
    public Config<int> EspPcntU2Ch0LevelPin { get; private set; } = null!;
    public Config<int> EspPcntU2Ch1EdgePin { get; private set; } = null!;
    public Config<int> EspPcntU2Ch1LevelPin { get; private set; } = null!;
    public Config<bool> EspPcntU2FilterEn { get; private set; } = null!;
    public Config<int> EspPcntU2FilterThres { get; private set; } = null!;
    public Config<bool> EspPcntU3 { get; private set; } = null!;
    public Config<bool> EspPcntU3Qe { get; private set; } = null!;
    public Config<int> EspPcntU3Ch0EdgePin { get; private set; } = null!;
    public Config<int> EspPcntU3Ch0LevelPin { get; private set; } = null!;
    public Config<int> EspPcntU3Ch1EdgePin { get; private set; } = null!;
    public Config<int> EspPcntU3Ch1LevelPin { get; private set; } = null!;
    public Config<bool> EspPcntU3FilterEn { get; private set; } = null!;
    public Config<int> EspPcntU3FilterThres { get; private set; } = null!;

    internal EspressifPulseCounterPcntConfigurationMenu() : base("Pulse Counter (PCNT) Configuration")
    {
        EspPcntTestMode = this.Config<bool>("ESP_PCNT_TEST_MODE")
            .Prompt("Pulse Counter character driver loopback test mode (for testing only)")
            .Default(false)
            .Help("This enables a loopback test mode that attaches the transmitter\nto the receiver internally, being able to test the PCNT\nperipheral without any external connection.");

        EspPcntHighLimit = this.Config<int>("ESP_PCNT_HIGH_LIMIT")
            .Prompt("PCNT high limit value")
            .Default(1024)
            .Range(static () => RuleValue.From("1"), static () => RuleValue.From("32767"))
            .Help("This sets thr_h_lim value for all units. When pulse_cnt reaches\nthis value, the counter will be cleared.");

        EspPcntLowLimit = this.Config<int>("ESP_PCNT_LOW_LIMIT")
            .Prompt("PCNT low limit value")
            .Default(-1024)
            .Range(static () => RuleValue.From("-32768"), static () => RuleValue.From("-1"))
            .Help("This sets thr_l_lim value for all units. When pulse_cnt reaches\nthis value, the counter will be cleared.");

        EspPcntAsQe = this.Config<bool>("ESP_PCNT_AS_QE")
            .Default(false);
        if (Symbols.EspPcntAsQe.Value)
        {
            Symbols.Sensors.Value = true;
            Symbols.SensorsQencoder.Value = true;
        }

        EspPcntU0 = this.Config<bool>("ESP_PCNT_U0")
            .Prompt("Enable PCNT Unit 0")
            .Default(false);

        if (EspPcntU0.Value)
        {
            EspPcntU0Qe = this.Config<bool>("ESP_PCNT_U0_QE")
                .Prompt("Use this PCNT Unit as Quadrature Encoder")
                .Default(false);
            if (Symbols.EspPcntU0Qe.Value)
            {
                Symbols.EspPcntAsQe.Value = true;
            }

            EspPcntU0Ch0EdgePin = this.Config<int>("ESP_PCNT_U0_CH0_EDGE_PIN")
                .Prompt("PCNT_U0 CH0 Edge/Pulse Pin Number")
                .Default(0)
                .Range(static () => RuleValue.From("-1"), static () => RuleValue.From("39"));

            if (!EspPcntU0Qe.Value)
            {
                EspPcntU0Ch0LevelPin = this.Config<int>("ESP_PCNT_U0_CH0_LEVEL_PIN")
                    .Prompt("PCNT_U0 CH0 Level/Control Pin Number")
                    .Default(4)
                    .Range(static () => RuleValue.From("-1"), static () => RuleValue.From("39"));
            }

            if (!EspPcntU0Qe.Value)
            {
                EspPcntU0Ch1EdgePin = this.Config<int>("ESP_PCNT_U0_CH1_EDGE_PIN")
                    .Prompt("PCNT_U0 CH1 Edge/Pulse Pin Number")
                    .Default(0)
                    .Range(static () => RuleValue.From("-1"), static () => RuleValue.From("39"));
            }

            EspPcntU0Ch1LevelPin = this.Config<int>("ESP_PCNT_U0_CH1_LEVEL_PIN")
                .Prompt("PCNT_U0 CH1 Level/Control Pin Number")
                .Default(4)
                .Range(static () => RuleValue.From("-1"), static () => RuleValue.From("39"));

            EspPcntU0FilterEn = this.Config<bool>("ESP_PCNT_U0_FILTER_EN")
                .Prompt("Enable Glitch Filter for this PCNT Unit")
                .Default(false);

            if (EspPcntU0FilterEn.Value)
            {
                EspPcntU0FilterThres = this.Config<int>("ESP_PCNT_U0_FILTER_THRES")
                    .Prompt("PCNT_U0 Filter Threshold value")
                    .Default(5)
                    .Help("If a pulse is shorter than this number of APB_CLK clock cycles\nthen it will not be considered as a valid pulse.");
            }
        }

        if (EspPcntU0.Value)
        {
            EspPcntU1 = this.Config<bool>("ESP_PCNT_U1")
                .Prompt("Enable PCNT Unit 1")
                .Default(false);
        }

        if (EspPcntU1.Value)
        {
            EspPcntU1Qe = this.Config<bool>("ESP_PCNT_U1_QE")
                .Prompt("Use this PCNT Unit as Quadrature Encoder")
                .Default(false);
            if (Symbols.EspPcntU1Qe.Value)
            {
                Symbols.EspPcntAsQe.Value = true;
            }

            EspPcntU1Ch0EdgePin = this.Config<int>("ESP_PCNT_U1_CH0_EDGE_PIN")
                .Prompt("PCNT_U1 CH0 Edge/Pulse Pin Number")
                .Default(0)
                .Range(static () => RuleValue.From("-1"), static () => RuleValue.From("39"));

            if (!EspPcntU1Qe.Value)
            {
                EspPcntU1Ch0LevelPin = this.Config<int>("ESP_PCNT_U1_CH0_LEVEL_PIN")
                    .Prompt("PCNT_U1 CH0 Level/Control Pin Number")
                    .Default(4)
                    .Range(static () => RuleValue.From("-1"), static () => RuleValue.From("39"));
            }

            if (!EspPcntU1Qe.Value)
            {
                EspPcntU1Ch1EdgePin = this.Config<int>("ESP_PCNT_U1_CH1_EDGE_PIN")
                    .Prompt("PCNT_U1 CH1 Edge/Pulse Pin Number")
                    .Default(0)
                    .Range(static () => RuleValue.From("-1"), static () => RuleValue.From("39"));
            }

            EspPcntU1Ch1LevelPin = this.Config<int>("ESP_PCNT_U1_CH1_LEVEL_PIN")
                .Prompt("PCNT_U1 CH1 Level/Control Pin Number")
                .Default(4)
                .Range(static () => RuleValue.From("-1"), static () => RuleValue.From("39"));

            EspPcntU1FilterEn = this.Config<bool>("ESP_PCNT_U1_FILTER_EN")
                .Prompt("Enable Glitch Filter for this PCNT Unit")
                .Default(false);

            if (EspPcntU1FilterEn.Value)
            {
                EspPcntU1FilterThres = this.Config<int>("ESP_PCNT_U1_FILTER_THRES")
                    .Prompt("PCNT_U1 Filter Threshold value")
                    .Default(5)
                    .Help("If a pulse is shorter than this number of APB_CLK clock cycles\nthen it will not be considered as a valid pulse.");
            }
        }

        if (EspPcntU1.Value)
        {
            EspPcntU2 = this.Config<bool>("ESP_PCNT_U2")
                .Prompt("Enable PCNT Unit 2")
                .Default(false);
        }

        if (EspPcntU2.Value)
        {
            EspPcntU2Qe = this.Config<bool>("ESP_PCNT_U2_QE")
                .Prompt("Use this PCNT Unit as Quadrature Encoder")
                .Default(false);
            if (Symbols.EspPcntU2Qe.Value)
            {
                Symbols.EspPcntAsQe.Value = true;
            }

            EspPcntU2Ch0EdgePin = this.Config<int>("ESP_PCNT_U2_CH0_EDGE_PIN")
                .Prompt("PCNT_U2 CH0 Edge/Pulse Pin Number")
                .Default(0)
                .Range(static () => RuleValue.From("-1"), static () => RuleValue.From("39"));

            if (!EspPcntU2Qe.Value)
            {
                EspPcntU2Ch0LevelPin = this.Config<int>("ESP_PCNT_U2_CH0_LEVEL_PIN")
                    .Prompt("PCNT_U2 CH0 Level/Control Pin Number")
                    .Default(4)
                    .Range(static () => RuleValue.From("-1"), static () => RuleValue.From("39"));
            }

            if (!EspPcntU2Qe.Value)
            {
                EspPcntU2Ch1EdgePin = this.Config<int>("ESP_PCNT_U2_CH1_EDGE_PIN")
                    .Prompt("PCNT_U2 CH1 Edge/Pulse Pin Number")
                    .Default(0)
                    .Range(static () => RuleValue.From("-1"), static () => RuleValue.From("39"));
            }

            EspPcntU2Ch1LevelPin = this.Config<int>("ESP_PCNT_U2_CH1_LEVEL_PIN")
                .Prompt("PCNT_U2 CH1 Level/Control Pin Number")
                .Default(4)
                .Range(static () => RuleValue.From("-1"), static () => RuleValue.From("39"));

            EspPcntU2FilterEn = this.Config<bool>("ESP_PCNT_U2_FILTER_EN")
                .Prompt("Enable Glitch Filter for this PCNT Unit")
                .Default(false);

            if (EspPcntU2FilterEn.Value)
            {
                EspPcntU2FilterThres = this.Config<int>("ESP_PCNT_U2_FILTER_THRES")
                    .Prompt("PCNT_U2 Filter Threshold value")
                    .Default(5)
                    .Help("If a pulse is shorter than this number of APB_CLK clock cycles\nthen it will not be considered as a valid pulse.");
            }
        }

        if (EspPcntU2.Value)
        {
            EspPcntU3 = this.Config<bool>("ESP_PCNT_U3")
                .Prompt("Enable PCNT Unit 3")
                .Default(false);
        }

        if (EspPcntU3.Value)
        {
            EspPcntU3Qe = this.Config<bool>("ESP_PCNT_U3_QE")
                .Prompt("Use this PCNT Unit as Quadrature Encoder")
                .Default(false);
            if (Symbols.EspPcntU3Qe.Value)
            {
                Symbols.EspPcntAsQe.Value = true;
            }

            EspPcntU3Ch0EdgePin = this.Config<int>("ESP_PCNT_U3_CH0_EDGE_PIN")
                .Prompt("PCNT_U3 CH0 Edge/Pulse Pin Number")
                .Default(0)
                .Range(static () => RuleValue.From("-1"), static () => RuleValue.From("39"));

            if (!EspPcntU3Qe.Value)
            {
                EspPcntU3Ch0LevelPin = this.Config<int>("ESP_PCNT_U3_CH0_LEVEL_PIN")
                    .Prompt("PCNT_U3 CH0 Level/Control Pin Number")
                    .Default(4)
                    .Range(static () => RuleValue.From("-1"), static () => RuleValue.From("39"));
            }

            if (!EspPcntU3Qe.Value)
            {
                EspPcntU3Ch1EdgePin = this.Config<int>("ESP_PCNT_U3_CH1_EDGE_PIN")
                    .Prompt("PCNT_U3 CH1 Edge/Pulse Pin Number")
                    .Default(0)
                    .Range(static () => RuleValue.From("-1"), static () => RuleValue.From("39"));
            }

            EspPcntU3Ch1LevelPin = this.Config<int>("ESP_PCNT_U3_CH1_LEVEL_PIN")
                .Prompt("PCNT_U3 CH1 Level/Control Pin Number")
                .Default(4)
                .Range(static () => RuleValue.From("-1"), static () => RuleValue.From("39"));

            EspPcntU3FilterEn = this.Config<bool>("ESP_PCNT_U3_FILTER_EN")
                .Prompt("Enable Glitch Filter for this PCNT Unit")
                .Default(false);

            if (EspPcntU3FilterEn.Value)
            {
                EspPcntU3FilterThres = this.Config<int>("ESP_PCNT_U3_FILTER_THRES")
                    .Prompt("PCNT_U3 Filter Threshold value")
                    .Default(5)
                    .Help("If a pulse is shorter than this number of APB_CLK clock cycles\nthen it will not be considered as a valid pulse.");
            }
        }
    }
}

internal sealed class EspressifInternalTemperatureSensorConfigurationMenu : Menu
{
    public Config<bool> EspressifTempUorb { get; private set; } = null!;
    public Config<string> EspressifTempPath { get; private set; } = null!;
    public Config<int> EspressifTempPathDevno { get; private set; } = null!;
    public Config<bool> EspressifTempUorbPoll { get; private set; } = null!;
    public Config<int> EspressifTempUorbPollInterval { get; private set; } = null!;
    public Config<int> EspressifTempThreadStacksize { get; private set; } = null!;

    internal EspressifInternalTemperatureSensorConfigurationMenu() : base("Internal Temperature Sensor Configuration")
    {
        EspressifTempUorb = this.Config<bool>("ESPRESSIF_TEMP_UORB")
            .Prompt("Internal Temperature Sensor UORB Interface")
            .Default(false)
            .Help("Enables work with the UORB or Character Device interface.\nIf not set, the Character Device is used by default.");

        if (!EspressifTempUorb.Value)
        {
            EspressifTempPath = this.Config<string>("ESPRESSIF_TEMP_PATH")
                .Prompt("Internal Temperature Sensor Path")
                .Default("dev/temp");
        }

        if (EspressifTempUorb.Value)
        {
            EspressifTempPathDevno = this.Config<int>("ESPRESSIF_TEMP_PATH_DEVNO")
                .Prompt("Internal Temperature Sensor Path Device Number")
                .Default(0);
        }

        if (EspressifTempUorb.Value)
        {
            EspressifTempUorbPoll = this.Config<bool>("ESPRESSIF_TEMP_UORB_POLL")
                .Prompt("Enables polling sensor data")
                .Default(false)
                .Help("Enables polling of sensor.");
        }

        if (EspressifTempUorbPoll.Value)
        {
            EspressifTempUorbPollInterval = this.Config<int>("ESPRESSIF_TEMP_UORB_POLL_INTERVAL")
                .Prompt("Polling interval in microseconds, default 1 sec")
                .Default(1000000)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("4294967295"))
                .Help("The interval until a new sensor measurement will be triggered.");
        }

        if (EspressifTempUorbPoll.Value)
        {
            EspressifTempThreadStacksize = this.Config<int>("ESPRESSIF_TEMP_THREAD_STACKSIZE")
                .Prompt("Worker thread stack size")
                .Default(1024)
                .Help("The stack size for the worker thread.");
        }
    }
}

internal sealed class EspressifI2sConfigurationMenu : Menu
{
    public enum EspressifI2s0Role { Master, Slave }
    public enum EspressifI2s0DataBitWidth { Value8bit, Value16bit, Value24bit, Value32bit }
    public enum EspressifI2s1Role { Master, Slave }
    public enum EspressifI2s1DataBitWidth { Value8bit, Value16bit, Value24bit, Value32bit }
    public Config<int> EspressifI2sMaxinflight { get; private set; } = null!;
    public Config<bool> EspressifI2s0Rx { get; private set; } = null!;
    public Config<bool> EspressifI2s0Tx { get; private set; } = null!;
    public Choice<EspressifI2s0Role> SelectedEspressifI2s0Role { get; private set; } = null!;
    public Choice<EspressifI2s0DataBitWidth> SelectedEspressifI2s0DataBitWidth { get; private set; } = null!;
    public Config<int> EspressifI2s0SampleRate { get; private set; } = null!;
    public Config<int> EspressifI2s0Bclkpin { get; private set; } = null!;
    public Config<int> EspressifI2s0Wspin { get; private set; } = null!;
    public Config<int> EspressifI2s0Dinpin { get; private set; } = null!;
    public Config<int> EspressifI2s0Doutpin { get; private set; } = null!;
    public Config<bool> EspressifI2s0Mclk { get; private set; } = null!;
    public Config<int> EspressifI2s0Mclkpin { get; private set; } = null!;
    public Config<bool> EspressifI2s1Rx { get; private set; } = null!;
    public Config<bool> EspressifI2s1Tx { get; private set; } = null!;
    public Choice<EspressifI2s1Role> SelectedEspressifI2s1Role { get; private set; } = null!;
    public Choice<EspressifI2s1DataBitWidth> SelectedEspressifI2s1DataBitWidth { get; private set; } = null!;
    public Config<int> EspressifI2s1SampleRate { get; private set; } = null!;
    public Config<int> EspressifI2s1Bclkpin { get; private set; } = null!;
    public Config<int> EspressifI2s1Wspin { get; private set; } = null!;
    public Config<int> EspressifI2s1Dinpin { get; private set; } = null!;
    public Config<int> EspressifI2s1Doutpin { get; private set; } = null!;
    public Config<bool> EspressifI2s1Mclk { get; private set; } = null!;
    public Config<int> EspressifI2s1Mclkpin { get; private set; } = null!;
    public Config<int> I2sDmadescNum { get; private set; } = null!;

    internal EspressifI2sConfigurationMenu() : base("I2S Configuration")
    {
        EspressifI2sMaxinflight = this.Config<int>("ESPRESSIF_I2S_MAXINFLIGHT")
            .Prompt("I2S queue size")
            .Default(static () => Symbols.Esp32s3I2sMaxinflight.Raw, when: static () => Symbols.Esp32s3I2s.Value)
            .Default(4)
            .Help("This is the total number of transfers, both RX and TX, that can be\nenqueued before the caller is required to wait.  This setting\ndetermines the number certain queue data structures that will be\npre-allocated.");

        if (Symbols.EspressifI2s0.Value)
        {
            EspressifI2s0Rx = this.Config<bool>("ESPRESSIF_I2S0_RX")
                .Prompt("Enable I2S receiver")
                .Default(static () => Symbols.Esp32I2s0Rx.Value, when: static () => Symbols.Esp32I2s0.Value)
                .Default(static () => Symbols.Esp32s2I2sRx.Value, when: static () => Symbols.Esp32s2I2s.Value)
                .Default(static () => Symbols.Esp32s3I2s0Rx.Value, when: static () => Symbols.Esp32s3I2s0.Value)
                .Default(true)
                .Help("Enable I2S receiver (port 0)");

            EspressifI2s0Tx = this.Config<bool>("ESPRESSIF_I2S0_TX")
                .Prompt("Enable I2S transmitter")
                .Default(static () => Symbols.Esp32I2s0Tx.Value, when: static () => Symbols.Esp32I2s0.Value)
                .Default(static () => Symbols.Esp32s2I2sTx.Value, when: static () => Symbols.Esp32s2I2s.Value)
                .Default(static () => Symbols.Esp32s3I2s0Tx.Value, when: static () => Symbols.Esp32s3I2s0.Value)
                .Default(true)
                .Help("Enable I2S transmitter (port 0)");

            SelectedEspressifI2s0Role = this.Choice<EspressifI2s0Role>("ESPRESSIF_I2S0_ROLE", choice =>
            {
                choice.Prompt("I2S0 role");
                choice.Default(EspressifI2s0Role.Master, when: static () => Symbols.Esp32I2s0RoleMaster.Value || Symbols.Esp32s2I2sRoleMaster.Value || Symbols.Esp32s3I2s0RoleMaster.Value);
                choice.Default(EspressifI2s0Role.Slave, when: static () => Symbols.Esp32I2s0RoleSlave.Value || Symbols.Esp32s2I2sRoleSlave.Value || Symbols.Esp32s3I2s0RoleSlave.Value);
                choice.Default(EspressifI2s0Role.Master);
                choice.Help("Selects the operation role of the I2S0.");

                choice.Option(EspressifI2s0Role.Master, "ESPRESSIF_I2S0_ROLE_MASTER", "Master");

                choice.Option(EspressifI2s0Role.Slave, "ESPRESSIF_I2S0_ROLE_SLAVE", "Slave");
            });

            SelectedEspressifI2s0DataBitWidth = this.Choice<EspressifI2s0DataBitWidth>("ESPRESSIF_I2S0_DATA_BIT_WIDTH", choice =>
            {
                choice.Prompt("Bit width");
                choice.Default(EspressifI2s0DataBitWidth.Value8bit, when: static () => Symbols.Esp32I2s0DataBitWidth8Bit.Value || Symbols.Esp32s2I2sDataBitWidth8Bit.Value || Symbols.Esp32s3I2s0DataBitWidth8Bit.Value);
                choice.Default(EspressifI2s0DataBitWidth.Value16bit, when: static () => Symbols.Esp32I2s0DataBitWidth16Bit.Value || Symbols.Esp32s2I2sDataBitWidth16Bit.Value || Symbols.Esp32s3I2s0DataBitWidth16Bit.Value);
                choice.Default(EspressifI2s0DataBitWidth.Value24bit, when: static () => Symbols.Esp32I2s0DataBitWidth24Bit.Value || Symbols.Esp32s2I2sDataBitWidth24Bit.Value || Symbols.Esp32s3I2s0DataBitWidth24Bit.Value);
                choice.Default(EspressifI2s0DataBitWidth.Value32bit, when: static () => Symbols.Esp32I2s0DataBitWidth32Bit.Value || Symbols.Esp32s2I2sDataBitWidth32Bit.Value || Symbols.Esp32s3I2s0DataBitWidth32Bit.Value);
                choice.Default(EspressifI2s0DataBitWidth.Value16bit);
                choice.Help("Selects the valid data bits per sample.\nNote that this option may be overwritten by the audio\naccording to the bit width of the file being played");

                choice.Option(EspressifI2s0DataBitWidth.Value8bit, "ESPRESSIF_I2S0_DATA_BIT_WIDTH_8BIT", "8 bits");

                choice.Option(EspressifI2s0DataBitWidth.Value16bit, "ESPRESSIF_I2S0_DATA_BIT_WIDTH_16BIT", "16 bits");

                choice.Option(EspressifI2s0DataBitWidth.Value24bit, "ESPRESSIF_I2S0_DATA_BIT_WIDTH_24BIT", "24 bits");

                choice.Option(EspressifI2s0DataBitWidth.Value32bit, "ESPRESSIF_I2S0_DATA_BIT_WIDTH_32BIT", "32 bits");
            });

            EspressifI2s0SampleRate = this.Config<int>("ESPRESSIF_I2S0_SAMPLE_RATE")
                .Prompt("I2S0 sample rate")
                .Default(static () => Symbols.Esp32I2s0SampleRate.Raw, when: static () => Symbols.Esp32I2s.Value)
                .Default(static () => Symbols.Esp32s2I2sSampleRate.Raw, when: static () => Symbols.Esp32s2I2s.Value)
                .Default(static () => Symbols.Esp32s3I2s0SampleRate.Raw, when: static () => Symbols.Esp32s3I2s.Value)
                .Default(44100)
                .Range(static () => RuleValue.From("8000"), static () => RuleValue.From("48000"))
                .Help("Selects the sample rate.\nNote that this option may be overwritten by the audio\naccording to the bit width of the file being played");

            EspressifI2s0Bclkpin = this.Config<int>("ESPRESSIF_I2S0_BCLKPIN")
                .Prompt("I2S0 BCLK pin")
                .Default(static () => Symbols.Esp32I2s0Bclkpin.Raw, when: static () => Symbols.Esp32I2s.Value)
                .Default(static () => Symbols.Esp32s2I2sBclkpin.Raw, when: static () => Symbols.Esp32s2I2s.Value)
                .Default(static () => Symbols.Esp32s3I2s0Bclkpin.Raw, when: static () => Symbols.Esp32s3I2s.Value)
                .Default(4, when: static () => Symbols.ArchChipEsp32s3.Value || Symbols.ArchChipEsp32.Value)
                .Default(35, when: static () => Symbols.ArchChipEsp32s2.Value)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("45"), when: () => Symbols.ArchChipEsp32s2.Value && SelectedEspressifI2s0Role.Is(EspressifI2s0Role.Master))
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("46"), when: () => Symbols.ArchChipEsp32s2.Value && SelectedEspressifI2s0Role.Is(EspressifI2s0Role.Slave))
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("33"), when: () => Symbols.ArchChipEsp32.Value && SelectedEspressifI2s0Role.Is(EspressifI2s0Role.Master))
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("39"), when: () => Symbols.ArchChipEsp32.Value && SelectedEspressifI2s0Role.Is(EspressifI2s0Role.Slave))
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("48"), when: static () => Symbols.ArchChipEsp32s3.Value);

            EspressifI2s0Wspin = this.Config<int>("ESPRESSIF_I2S0_WSPIN")
                .Prompt("I2S0 WS pin")
                .Default(static () => Symbols.Esp32I2s0Wspin.Raw, when: static () => Symbols.Esp32I2s.Value)
                .Default(static () => Symbols.Esp32s2I2sWspin.Raw, when: static () => Symbols.Esp32s2I2s.Value)
                .Default(static () => Symbols.Esp32s3I2s0Wspin.Raw, when: static () => Symbols.Esp32s3I2s.Value)
                .Default(5, when: static () => Symbols.ArchChipEsp32s3.Value || Symbols.ArchChipEsp32.Value)
                .Default(34, when: static () => Symbols.ArchChipEsp32s2.Value)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("45"), when: () => Symbols.ArchChipEsp32s2.Value && SelectedEspressifI2s0Role.Is(EspressifI2s0Role.Master))
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("46"), when: () => Symbols.ArchChipEsp32s2.Value && SelectedEspressifI2s0Role.Is(EspressifI2s0Role.Slave))
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("33"), when: () => Symbols.ArchChipEsp32.Value && SelectedEspressifI2s0Role.Is(EspressifI2s0Role.Master))
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("39"), when: () => Symbols.ArchChipEsp32.Value && SelectedEspressifI2s0Role.Is(EspressifI2s0Role.Slave))
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("48"), when: static () => Symbols.ArchChipEsp32s3.Value);

            if (EspressifI2s0Rx.Value)
            {
                EspressifI2s0Dinpin = this.Config<int>("ESPRESSIF_I2S0_DINPIN")
                    .Prompt("I2S0 DIN pin")
                    .Default(static () => Symbols.Esp32I2s0Dinpin.Raw, when: static () => Symbols.Esp32I2s0Rx.Value)
                    .Default(static () => Symbols.Esp32s2I2sDinpin.Raw, when: static () => Symbols.Esp32s2I2sRx.Value)
                    .Default(static () => Symbols.Esp32s3I2s0Dinpin.Raw, when: static () => Symbols.Esp32s3I2s0Rx.Value)
                    .Default(37, when: static () => Symbols.ArchChipEsp32s2.Value)
                    .Default(19, when: static () => Symbols.ArchChipEsp32s3.Value || Symbols.ArchChipEsp32.Value)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("46"), when: static () => Symbols.ArchChipEsp32s2.Value)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("48"), when: static () => Symbols.ArchChipEsp32s3.Value)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("39"), when: static () => Symbols.ArchChipEsp32.Value);
            }

            if (EspressifI2s0Tx.Value)
            {
                EspressifI2s0Doutpin = this.Config<int>("ESPRESSIF_I2S0_DOUTPIN")
                    .Prompt("I2S0 DOUT pin")
                    .Default(static () => Symbols.Esp32I2s0Doutpin.Raw, when: static () => Symbols.Esp32I2s0Tx.Value)
                    .Default(static () => Symbols.Esp32s2I2sDoutpin.Raw, when: static () => Symbols.Esp32s2I2sTx.Value)
                    .Default(static () => Symbols.Esp32s3I2s0Doutpin.Raw, when: static () => Symbols.Esp32s3I2s0Tx.Value)
                    .Default(18, when: static () => Symbols.ArchChipEsp32s3.Value || Symbols.ArchChipEsp32.Value)
                    .Default(36, when: static () => Symbols.ArchChipEsp32s2.Value)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("46"), when: static () => Symbols.ArchChipEsp32s2.Value)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("48"), when: static () => Symbols.ArchChipEsp32s3.Value)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("33"), when: static () => Symbols.ArchChipEsp32.Value);
            }

            if (SelectedEspressifI2s0Role.Is(EspressifI2s0Role.Master))
            {
                EspressifI2s0Mclk = this.Config<bool>("ESPRESSIF_I2S0_MCLK")
                    .Prompt("Enable I2S Master Clock")
                    .Default(static () => Symbols.Esp32I2s0Mclk.Value, when: static () => Symbols.Esp32I2s0.Value)
                    .Default(static () => Symbols.Esp32s2I2sMclk.Value, when: static () => Symbols.Esp32s2I2s.Value)
                    .Default(static () => Symbols.Esp32s3I2s0Mclk.Value, when: static () => Symbols.Esp32s3I2s0.Value)
                    .Default(false)
                    .Help("Enable I2S master clock");
            }

            if (EspressifI2s0Mclk.Value)
            {
                EspressifI2s0Mclkpin = this.Config<int>("ESPRESSIF_I2S0_MCLKPIN")
                    .Prompt("I2S MCLK pin")
                    .Default(static () => Symbols.Esp32I2s0Mclkpin.Raw, when: static () => Symbols.Esp32I2s0Mclk.Value)
                    .Default(static () => Symbols.Esp32s2I2sMclkpin.Raw, when: static () => Symbols.Esp32s2I2sMclk.Value)
                    .Default(static () => Symbols.Esp32s3I2s0Mclkpin.Raw, when: static () => Symbols.Esp32s3I2s0Mclk.Value)
                    .Default(0, when: static () => Symbols.ArchChipEsp32s3.Value || Symbols.ArchChipEsp32.Value)
                    .Default(33, when: static () => Symbols.ArchChipEsp32s2.Value)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("45"), when: static () => Symbols.ArchChipEsp32s2.Value)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("48"), when: static () => Symbols.ArchChipEsp32s3.Value)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("3"), when: static () => Symbols.ArchChipEsp32.Value);
            }
        }

        if (Symbols.EspressifI2s1.Value)
        {
            EspressifI2s1Rx = this.Config<bool>("ESPRESSIF_I2S1_RX")
                .Prompt("Enable I2S receiver")
                .Default(static () => Symbols.Esp32I2s1Rx.Value, when: static () => Symbols.Esp32I2s1.Value)
                .Default(static () => Symbols.Esp32s3I2s1Rx.Value, when: static () => Symbols.Esp32s3I2s1.Value)
                .Default(true)
                .Help("Enable I2S receiver (port 1)");

            EspressifI2s1Tx = this.Config<bool>("ESPRESSIF_I2S1_TX")
                .Prompt("Enable I2S transmitter")
                .Default(static () => Symbols.Esp32I2s1Tx.Value, when: static () => Symbols.Esp32I2s1.Value)
                .Default(static () => Symbols.Esp32s3I2s1Tx.Value, when: static () => Symbols.Esp32s3I2s1.Value)
                .Default(true)
                .Help("Enable I2S transmitter (port 1)");

            SelectedEspressifI2s1Role = this.Choice<EspressifI2s1Role>("ESPRESSIF_I2S1_ROLE", choice =>
            {
                choice.Prompt("I2S1 role");
                choice.Default(EspressifI2s1Role.Master, when: static () => Symbols.Esp32I2s1RoleMaster.Value || Symbols.Esp32s3I2s1RoleMaster.Value);
                choice.Default(EspressifI2s1Role.Slave, when: static () => Symbols.Esp32I2s1RoleSlave.Value || Symbols.Esp32s3I2s1RoleSlave.Value);
                choice.Default(EspressifI2s1Role.Master);
                choice.Help("Selects the operation role of the I2S0.");

                choice.Option(EspressifI2s1Role.Master, "ESPRESSIF_I2S1_ROLE_MASTER", "Master");

                choice.Option(EspressifI2s1Role.Slave, "ESPRESSIF_I2S1_ROLE_SLAVE", "Slave");
            });

            SelectedEspressifI2s1DataBitWidth = this.Choice<EspressifI2s1DataBitWidth>("ESPRESSIF_I2S1_DATA_BIT_WIDTH", choice =>
            {
                choice.Prompt("Bit width");
                choice.Default(EspressifI2s1DataBitWidth.Value8bit, when: static () => Symbols.Esp32I2s1DataBitWidth8Bit.Value || Symbols.Esp32s3I2s1DataBitWidth8Bit.Value);
                choice.Default(EspressifI2s1DataBitWidth.Value16bit, when: static () => Symbols.Esp32I2s1DataBitWidth16Bit.Value || Symbols.Esp32s3I2s1DataBitWidth16Bit.Value);
                choice.Default(EspressifI2s1DataBitWidth.Value24bit, when: static () => Symbols.Esp32I2s1DataBitWidth24Bit.Value || Symbols.Esp32s3I2s1DataBitWidth24Bit.Value);
                choice.Default(EspressifI2s1DataBitWidth.Value32bit, when: static () => Symbols.Esp32I2s1DataBitWidth32Bit.Value || Symbols.Esp32s3I2s1DataBitWidth32Bit.Value);
                choice.Default(EspressifI2s1DataBitWidth.Value16bit);
                choice.Help("Selects the valid data bits per sample.\nNote that this option may be overwritten by the audio\naccording to the bit width of the file being played");

                choice.Option(EspressifI2s1DataBitWidth.Value8bit, "ESPRESSIF_I2S1_DATA_BIT_WIDTH_8BIT", "8 bits");

                choice.Option(EspressifI2s1DataBitWidth.Value16bit, "ESPRESSIF_I2S1_DATA_BIT_WIDTH_16BIT", "16 bits");

                choice.Option(EspressifI2s1DataBitWidth.Value24bit, "ESPRESSIF_I2S1_DATA_BIT_WIDTH_24BIT", "24 bits");

                choice.Option(EspressifI2s1DataBitWidth.Value32bit, "ESPRESSIF_I2S1_DATA_BIT_WIDTH_32BIT", "32 bits");
            });

            EspressifI2s1SampleRate = this.Config<int>("ESPRESSIF_I2S1_SAMPLE_RATE")
                .Prompt("I2S1 sample rate")
                .Default(static () => Symbols.Esp32I2s1SampleRate.Raw, when: static () => Symbols.Esp32I2s.Value)
                .Default(static () => Symbols.Esp32s3I2s1SampleRate.Raw, when: static () => Symbols.Esp32s3I2s.Value)
                .Default(44100)
                .Range(static () => RuleValue.From("8000"), static () => RuleValue.From("48000"))
                .Help("Selects the sample rate.\nNote that this option may be overwritten by the audio\naccording to the bit width of the file being played");

            EspressifI2s1Bclkpin = this.Config<int>("ESPRESSIF_I2S1_BCLKPIN")
                .Prompt("I2S1 BCLK pin")
                .Default(static () => Symbols.Esp32I2s1Bclkpin.Raw, when: static () => Symbols.Esp32I2s.Value)
                .Default(static () => Symbols.Esp32s3I2s1Bclkpin.Raw, when: static () => Symbols.Esp32s3I2s.Value)
                .Default(22)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("33"), when: () => Symbols.ArchChipEsp32.Value && SelectedEspressifI2s0Role.Is(EspressifI2s0Role.Master))
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("39"), when: () => Symbols.ArchChipEsp32.Value && SelectedEspressifI2s0Role.Is(EspressifI2s0Role.Slave))
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("48"), when: static () => Symbols.ArchChipEsp32s3.Value);

            EspressifI2s1Wspin = this.Config<int>("ESPRESSIF_I2S1_WSPIN")
                .Prompt("I2S1 WS pin")
                .Default(static () => Symbols.Esp32I2s1Wspin.Raw, when: static () => Symbols.Esp32I2s.Value)
                .Default(static () => Symbols.Esp32s3I2s1Wspin.Raw, when: static () => Symbols.Esp32s3I2s.Value)
                .Default(23)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("33"), when: () => Symbols.ArchChipEsp32.Value && SelectedEspressifI2s0Role.Is(EspressifI2s0Role.Master))
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("39"), when: () => Symbols.ArchChipEsp32.Value && SelectedEspressifI2s0Role.Is(EspressifI2s0Role.Slave))
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("48"), when: static () => Symbols.ArchChipEsp32s3.Value);

            if (EspressifI2s1Rx.Value)
            {
                EspressifI2s1Dinpin = this.Config<int>("ESPRESSIF_I2S1_DINPIN")
                    .Prompt("I2S1 DIN pin")
                    .Default(static () => Symbols.Esp32I2s1Dinpin.Raw, when: static () => Symbols.Esp32I2s1Rx.Value)
                    .Default(static () => Symbols.Esp32s3I2s1Dinpin.Raw, when: static () => Symbols.Esp32s3I2s1Rx.Value)
                    .Default(26)
                    .Default(static () => Symbols.Esp32I2s1Dinpin.Raw, when: static () => Symbols.Esp32I2s1Rx.Value)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("39"), when: static () => Symbols.ArchChipEsp32.Value)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("48"), when: static () => Symbols.ArchChipEsp32s3.Value);
            }

            if (EspressifI2s1Tx.Value)
            {
                EspressifI2s1Doutpin = this.Config<int>("ESPRESSIF_I2S1_DOUTPIN")
                    .Prompt("I2S1 DOUT pin")
                    .Default(static () => Symbols.Esp32I2s1Doutpin.Raw, when: static () => Symbols.Esp32I2s1Tx.Value)
                    .Default(static () => Symbols.Esp32s3I2s1Doutpin.Raw, when: static () => Symbols.Esp32s3I2s1Tx.Value)
                    .Default(25)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("39"), when: static () => Symbols.ArchChipEsp32.Value)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("48"), when: static () => Symbols.ArchChipEsp32s3.Value);
            }

            if (SelectedEspressifI2s1Role.Is(EspressifI2s1Role.Master))
            {
                EspressifI2s1Mclk = this.Config<bool>("ESPRESSIF_I2S1_MCLK")
                    .Prompt("Enable I2S Master Clock")
                    .Default(static () => Symbols.Esp32I2s1Mclk.Value, when: static () => Symbols.Esp32I2s1.Value)
                    .Default(static () => Symbols.Esp32s3I2s1Mclk.Value, when: static () => Symbols.Esp32s3I2s1.Value)
                    .Default(false)
                    .Help("Enable I2S master clock");
            }

            if (EspressifI2s1Mclk.Value)
            {
                EspressifI2s1Mclkpin = this.Config<int>("ESPRESSIF_I2S1_MCLKPIN")
                    .Prompt("I2S1 MCLK pin")
                    .Default(static () => Symbols.Esp32I2s1Mclkpin.Raw, when: static () => Symbols.Esp32I2s1Mclk.Value)
                    .Default(static () => Symbols.Esp32s3I2s1Mclkpin.Raw, when: static () => Symbols.Esp32s3I2s1Mclk.Value)
                    .Default(1, when: static () => Symbols.ArchChipEsp32s3.Value)
                    .Default(0, when: static () => Symbols.ArchChipEsp32.Value)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("48"), when: static () => Symbols.ArchChipEsp32s3.Value)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("3"), when: static () => Symbols.ArchChipEsp32.Value);
            }
        }

        I2sDmadescNum = this.Config<int>("I2S_DMADESC_NUM")
            .Prompt("I2S DMA maximum number of descriptors")
            .Default(2)
            .Help("Configure the maximum number of out-link/in-link descriptors to\nbe chained for a I2S DMA transfer.");
    }
}

internal sealed class EspressifI2cBitbangConfigurationMenu : Menu
{
    public Config<int> EspressifI2cBitbangSclpin { get; private set; } = null!;
    public Config<int> EspressifI2cBitbangSdapin { get; private set; } = null!;

    internal EspressifI2cBitbangConfigurationMenu() : base("I2C bitbang configuration")
    {
        EspressifI2cBitbangSclpin = this.Config<int>("ESPRESSIF_I2C_BITBANG_SCLPIN")
            .Prompt("I2C Bitbang SCL Pin")
            .Default(0)
            .Range(static () => RuleValue.From("0"), static () => RuleValue.From("21"));

        EspressifI2cBitbangSdapin = this.Config<int>("ESPRESSIF_I2C_BITBANG_SDAPIN")
            .Prompt("I2C Bitbang SDA Pin")
            .Default(1)
            .Range(static () => RuleValue.From("0"), static () => RuleValue.From("21"));
    }
}

internal sealed class EspressifSpiBitbangConfigurationMenu : Menu
{
    public enum EspressifSpiBitbangMode { Mode0, Mode1, Mode2, Mode3 }
    public Config<int> EspressifSpiBitbangCspin { get; private set; } = null!;
    public Config<int> EspressifSpiBitbangClkpin { get; private set; } = null!;
    public Config<int> EspressifSpiBitbangMosipin { get; private set; } = null!;
    public Config<int> EspressifSpiBitbangMisopin { get; private set; } = null!;
    public Choice<EspressifSpiBitbangMode> SelectedEspressifSpiBitbangMode { get; private set; } = null!;

    internal EspressifSpiBitbangConfigurationMenu() : base("SPI bitbang configuration")
    {
        EspressifSpiBitbangCspin = this.Config<int>("ESPRESSIF_SPI_BITBANG_CSPIN")
            .Prompt("SPI Bitbang CS Pin")
            .Default(0)
            .Range(static () => RuleValue.From("0"), static () => RuleValue.From("21"));

        EspressifSpiBitbangClkpin = this.Config<int>("ESPRESSIF_SPI_BITBANG_CLKPIN")
            .Prompt("SPI Bitbang CLK Pin")
            .Default(1)
            .Range(static () => RuleValue.From("0"), static () => RuleValue.From("21"));

        EspressifSpiBitbangMosipin = this.Config<int>("ESPRESSIF_SPI_BITBANG_MOSIPIN")
            .Prompt("SPI Bitbang MOSI Pin")
            .Default(2)
            .Range(static () => RuleValue.From("0"), static () => RuleValue.From("21"));

        EspressifSpiBitbangMisopin = this.Config<int>("ESPRESSIF_SPI_BITBANG_MISOPIN")
            .Prompt("SPI Bitbang MISO Pin")
            .Default(3)
            .Range(static () => RuleValue.From("0"), static () => RuleValue.From("21"));

        SelectedEspressifSpiBitbangMode = this.Choice<EspressifSpiBitbangMode>("ESPRESSIF_SPI_BITBANG_MODE", choice =>
        {
            choice.Prompt("SPI Bitbang mode");
            choice.Default(EspressifSpiBitbangMode.Mode0);

            choice.Option(EspressifSpiBitbangMode.Mode0, "ESPRESSIF_SPI_BITBANG_MODE0", "SPI MODE0");

            choice.Option(EspressifSpiBitbangMode.Mode1, "ESPRESSIF_SPI_BITBANG_MODE1", "SPI MODE1");

            choice.Option(EspressifSpiBitbangMode.Mode2, "ESPRESSIF_SPI_BITBANG_MODE2", "SPI MODE2");

            choice.Option(EspressifSpiBitbangMode.Mode3, "ESPRESSIF_SPI_BITBANG_MODE3", "SPI MODE3");
        });
    }
}

internal sealed class EspressifSpiFlashConfigurationMenu : Menu
{
    public enum EspressifFlashMode { Dio, Dout, Qio, Qout }
    public enum EspressifFlashFreq { Value120m, Value80m, Value40m, Value26m, Value20m }
    public Choice<EspressifFlashMode> SelectedEspressifFlashMode { get; private set; } = null!;
    public Choice<EspressifFlashFreq> SelectedEspressifFlashFreq { get; private set; } = null!;
    public Config<string> EspressifFlashFreq2 { get; private set; } = null!;
    public Config<Hex> EspressifOtaPrimarySlotOffset { get; private set; } = null!;
    public Config<string> EspressifOtaPrimarySlotDevpath { get; private set; } = null!;
    public Config<Hex> EspressifOtaSecondarySlotOffset { get; private set; } = null!;
    public Config<string> EspressifOtaSecondarySlotDevpath { get; private set; } = null!;
    public Config<Hex> EspressifOtaSlotSize { get; private set; } = null!;
    public Config<Hex> EspressifOtaScratchOffset { get; private set; } = null!;
    public Config<Hex> EspressifOtaScratchSize { get; private set; } = null!;
    public Config<string> EspressifOtaScratchDevpath { get; private set; } = null!;
    public Config<bool> EspressifMtd { get; private set; } = null!;
    public Config<int> EspressifSpiflashMtdBlksize { get; private set; } = null!;
    public Config<bool> EspressifStorageMtdDebug { get; private set; } = null!;
    public Config<Hex> EspressifStorageMtdOffset { get; private set; } = null!;
    public Config<Hex> EspressifStorageMtdSize { get; private set; } = null!;

    internal EspressifSpiFlashConfigurationMenu() : base("SPI Flash Configuration")
    {
        SelectedEspressifFlashMode = this.Choice<EspressifFlashMode>("ESPRESSIF_FLASH_MODE", choice =>
        {
            choice.Prompt("SPI Flash mode");
            choice.Default(EspressifFlashMode.Dio);
            choice.Help("These options control how many I/O pins are used for communication\nwith the attached SPI Flash chip.\nThe option selected here is then used by esptool when flashing.");

            choice.Option(EspressifFlashMode.Dio, "ESPRESSIF_FLASH_MODE_DIO", "Dual IO (DIO)");

            choice.Option(EspressifFlashMode.Dout, "ESPRESSIF_FLASH_MODE_DOUT", "Dual Output (DOUT)");

            choice.Option(EspressifFlashMode.Qio, "ESPRESSIF_FLASH_MODE_QIO", "Quad IO (QIO)");

            choice.Option(EspressifFlashMode.Qout, "ESPRESSIF_FLASH_MODE_QOUT", "Quad Output (QOUT)");
        });

        SelectedEspressifFlashFreq = this.Choice<EspressifFlashFreq>("ESPRESSIF_FLASH_FREQ", choice =>
        {
            choice.Prompt("SPI Flash frequency");
            choice.Default(EspressifFlashFreq.Value120m, when: static () => Symbols.Esp32s3FlashFreq120M.Value);
            choice.Default(EspressifFlashFreq.Value80m, when: static () => Symbols.Esp32FlashFreq80M.Value || Symbols.ArchChipEsp32s2.Value || Symbols.Esp32s3FlashFreq80M.Value);
            choice.Default(EspressifFlashFreq.Value40m, when: static () => Symbols.Esp32FlashFreq40M.Value || Symbols.Esp32s3FlashFreq40M.Value);
            choice.Default(EspressifFlashFreq.Value26m, when: static () => Symbols.Esp32FlashFreq26M.Value);
            choice.Default(EspressifFlashFreq.Value20m, when: static () => Symbols.Esp32FlashFreq20M.Value || Symbols.Esp32s3FlashFreq20M.Value);
            choice.Default(EspressifFlashFreq.Value20m);
            choice.Help("SPI Flash frequency.");

            if (Symbols.Esp32s3FlashFreq120M.Value)
            {
                choice.Option(EspressifFlashFreq.Value120m, "ESPRESSIF_FLASH_FREQ_120M", "120 MHz");
            }

            if (Symbols.Esp32FlashFreq80M.Value || Symbols.ArchChipEsp32s2.Value || Symbols.Esp32s3FlashFreq80M.Value)
            {
                choice.Option(EspressifFlashFreq.Value80m, "ESPRESSIF_FLASH_FREQ_80M", "80 MHz");
            }

            if (Symbols.Esp32FlashFreq40M.Value || Symbols.ArchChipEsp32s2.Value || Symbols.Esp32s3FlashFreq40M.Value)
            {
                choice.Option(EspressifFlashFreq.Value40m, "ESPRESSIF_FLASH_FREQ_40M", "40 MHz");
            }

            if (Symbols.Esp32FlashFreq26M.Value || Symbols.ArchChipEsp32s2.Value)
            {
                choice.Option(EspressifFlashFreq.Value26m, "ESPRESSIF_FLASH_FREQ_26M", "26 MHz");
            }

            if (Symbols.Esp32FlashFreq20M.Value || Symbols.ArchChipEsp32s2.Value || Symbols.Esp32s3FlashFreq20M.Value)
            {
                choice.Option(EspressifFlashFreq.Value20m, "ESPRESSIF_FLASH_FREQ_20M", "20 MHz");
            }
        });

        EspressifFlashFreq2 = this.Config<string>("ESPRESSIF_FLASH_FREQ")
            .Default("80m", when: () => SelectedEspressifFlashFreq.Is(EspressifFlashFreq.Value120m))
            .Default("80m", when: () => SelectedEspressifFlashFreq.Is(EspressifFlashFreq.Value80m))
            .Default("60m", when: static () => Symbols.EspressifFlashFreq60M.Raw)
            .Default("48m", when: static () => Symbols.EspressifFlashFreq64M.Value)
            .Default("48m", when: static () => Symbols.EspressifFlashFreq48M.Raw)
            .Default("24m", when: static () => Symbols.EspressifFlashFreq32M.Raw)
            .Default("30m", when: static () => Symbols.EspressifFlashFreq30M.Raw)
            .Default("24m", when: static () => Symbols.EspressifFlashFreq24M.Raw)
            .Default("40m", when: () => SelectedEspressifFlashFreq.Is(EspressifFlashFreq.Value40m))
            .Default("26m", when: () => SelectedEspressifFlashFreq.Is(EspressifFlashFreq.Value26m))
            .Default("20m", when: () => SelectedEspressifFlashFreq.Is(EspressifFlashFreq.Value20m))
            .Default("12m", when: static () => Symbols.EspressifFlashFreq16M.Raw)
            .Default("20m");

        if (Symbols.EspressifHaveOtaPartition.Value)
        {
            this.Comment("Application Image OTA Update support");

            EspressifOtaPrimarySlotOffset = this.Config<Hex>("ESPRESSIF_OTA_PRIMARY_SLOT_OFFSET")
                .Prompt("Application image primary slot offset")
                .Default(static () => RuleValue.From("0x20000"));

            EspressifOtaPrimarySlotDevpath = this.Config<string>("ESPRESSIF_OTA_PRIMARY_SLOT_DEVPATH")
                .Prompt("Application image primary slot device path")
                .Default("/dev/ota0");

            EspressifOtaSecondarySlotOffset = this.Config<Hex>("ESPRESSIF_OTA_SECONDARY_SLOT_OFFSET")
                .Prompt("Application image secondary slot offset")
                .Default(static () => RuleValue.From("0x120000"));

            EspressifOtaSecondarySlotDevpath = this.Config<string>("ESPRESSIF_OTA_SECONDARY_SLOT_DEVPATH")
                .Prompt("Application image secondary slot device path")
                .Default("/dev/ota1");

            EspressifOtaSlotSize = this.Config<Hex>("ESPRESSIF_OTA_SLOT_SIZE")
                .Prompt("Application image slot size (in bytes)")
                .Default(static () => RuleValue.From("0x100000"));

            EspressifOtaScratchOffset = this.Config<Hex>("ESPRESSIF_OTA_SCRATCH_OFFSET")
                .Prompt("Scratch partition offset")
                .Default(static () => RuleValue.From("0x220000"));

            EspressifOtaScratchSize = this.Config<Hex>("ESPRESSIF_OTA_SCRATCH_SIZE")
                .Prompt("Scratch partition size")
                .Default(static () => RuleValue.From("0x40000"));

            EspressifOtaScratchDevpath = this.Config<string>("ESPRESSIF_OTA_SCRATCH_DEVPATH")
                .Prompt("Scratch partition device path")
                .Default("/dev/otascratch");
        }

        if (Symbols.EspressifSpiflash.Value)
        {
            this.Comment("User Storage MTD Configuration");

            if (!Symbols.Esp32PartitionTable.Value && !Symbols.Esp32s3PartitionTable.Value && !Symbols.Esp32s3Spiram.Value)
            {
                EspressifMtd = this.Config<bool>("ESPRESSIF_MTD")
                    .Prompt("MTD driver")
                    .Default(true)
                    .Help("Initialize an MTD driver for the ESP32-S2 SPI Flash, which will\nadd an entry at /dev for application access from userspace.\nWhen using partition table on SPIRAM, legacy drivers for SPI Flash\nused instead, making this option not available.");
                if (Symbols.EspressifMtd.Value)
                {
                    Symbols.Mtd.Value = true;
                    Symbols.MtdByteWrite.Value = true;
                    Symbols.MtdPartition.Value = true;
                }
            }

            if (EspressifMtd.Value)
            {
                EspressifSpiflashMtdBlksize = this.Config<int>("ESPRESSIF_SPIFLASH_MTD_BLKSIZE")
                    .Prompt("Storage MTD block size")
                    .Default(64);
            }

            if (EspressifMtd.Value && Symbols.DebugFsInfo.Value)
            {
                EspressifStorageMtdDebug = this.Config<bool>("ESPRESSIF_STORAGE_MTD_DEBUG")
                    .Prompt("Storage MTD Debug")
                    .Default(false)
                    .Help("If this option is enabled, Storage MTD driver read and write functions\nwill output input parameters and return values (if applicable).");
            }

            if (Symbols.ArchChipEsp32s2.Value)
            {
                if (EspressifMtd.Value)
                {
                    EspressifStorageMtdOffset = this.Config<Hex>("ESPRESSIF_STORAGE_MTD_OFFSET")
                        .Prompt("Storage MTD base address in SPI Flash")
                        .Default(static () => RuleValue.From("0x180000"), when: static () => !Symbols.EspressifBootloaderMcuboot.Value)
                        .Default(static () => RuleValue.From("0x260000"), when: static () => Symbols.EspressifBootloaderMcuboot.Value)
                        .Help("MTD base address in SPI Flash.");
                }

                if (EspressifMtd.Value)
                {
                    EspressifStorageMtdSize = this.Config<Hex>("ESPRESSIF_STORAGE_MTD_SIZE")
                        .Prompt("Storage MTD size in SPI Flash")
                        .Default(static () => RuleValue.From("0x100000"))
                        .Help("MTD size in SPI Flash.");
                }
            }
        }
    }
}

internal sealed class EspressifWiFiConfigurationMenu : Menu
{
    public enum EspressifWifiMode { Station, Softap, StationSoftap }
    public enum EspressifWifiMgmtRxBuffer { StaticRxMgmtBuffer, DynamicRxMgmtBuffer }
    public enum EspressifWifiTxBuffer { StaticTxBuffer, DynamicTxBuffer }
    public enum EspressifPowerSaveMode { None, MinModem, MaxModem }
    public EspressifEspWpaSupplicantMenu EspWpaSupplicant { get; private set; } = null!;
    public Choice<EspressifWifiMode> SelectedEspressifWifiMode { get; private set; } = null!;
    public EspressifSoftAPConfigurationMenu SoftAPConfiguration { get; private set; } = null!;
    public Config<bool> EspressifWifiEnableWpa3Sae { get; private set; } = null!;
    public Config<bool> EspressifWifiEnableSaePk { get; private set; } = null!;
    public Config<bool> EspressifWifiEnableSaeH2e { get; private set; } = null!;
    public Config<bool> EspressifWifiSoftapSaeSupport { get; private set; } = null!;
    public Config<bool> EspressifWifiEnableWpa3OweSta { get; private set; } = null!;
    public Choice<EspressifWifiMgmtRxBuffer> SelectedEspressifWifiMgmtRxBuffer { get; private set; } = null!;
    public Config<int> EspressifWifiDynamicRxMgmtBufferType { get; private set; } = null!;
    public Config<int> EspressifWifiStaticRxBufferNum { get; private set; } = null!;
    public Config<int> EspressifWifiDynamicRxBufferNum { get; private set; } = null!;
    public Choice<EspressifWifiTxBuffer> SelectedEspressifWifiTxBuffer { get; private set; } = null!;
    public Config<int> EspressifWifiTxBufferType { get; private set; } = null!;
    public Config<int> EspressifWifiStaticTxBufferNum { get; private set; } = null!;
    public Config<int> EspressifWifiDynamicTxBufferNum { get; private set; } = null!;
    public Config<int> EspressifWifiRxMgmtBufNumDef { get; private set; } = null!;
    public Config<bool> EspressifWifiAmpduTxEnabled { get; private set; } = null!;
    public Config<int> EspressifWifiTxBaWin { get; private set; } = null!;
    public Config<bool> EspressifWifiAmpduRxEnabled { get; private set; } = null!;
    public Config<int> EspressifWifiRxBaWin { get; private set; } = null!;
    public Config<bool> EspressifWifiGcmpSupport { get; private set; } = null!;
    public Config<bool> EspressifWifiGmacSupport { get; private set; } = null!;
    public Config<int> EspressifWifiConnectTimeout { get; private set; } = null!;
    public Config<int> EspressifWifiScanResultSize { get; private set; } = null!;
    public Config<bool> EspressifWifiStaDisconnectPm { get; private set; } = null!;
    public Choice<EspressifPowerSaveMode> SelectedEspressifPowerSaveMode { get; private set; } = null!;
    public Config<int> EspressifWifiListenInterval { get; private set; } = null!;

    internal EspressifWiFiConfigurationMenu() : base("Wi-Fi Configuration")
    {
        EspWpaSupplicant = this.Add(new EspressifEspWpaSupplicantMenu());

        SelectedEspressifWifiMode = this.Choice<EspressifWifiMode>("ESPRESSIF_WIFI_MODE", choice =>
        {
            choice.Prompt("ESP Wi-Fi mode");
            choice.Default(EspressifWifiMode.Station);

            choice.Option(EspressifWifiMode.Station, "ESPRESSIF_WIFI_STATION", "Station mode");

            choice.Option(EspressifWifiMode.Softap, "ESPRESSIF_WIFI_SOFTAP", "SoftAP mode");

            choice.Option(EspressifWifiMode.StationSoftap, "ESPRESSIF_WIFI_STATION_SOFTAP", "Station + SoftAP");
        });

        if (SelectedEspressifWifiMode.Is(EspressifWifiMode.Softap) || SelectedEspressifWifiMode.Is(EspressifWifiMode.StationSoftap))
        {
            SoftAPConfiguration = this.Add(new EspressifSoftAPConfigurationMenu());
        }

        EspressifWifiEnableWpa3Sae = this.Config<bool>("ESPRESSIF_WIFI_ENABLE_WPA3_SAE")
            .Prompt("Enable WPA3-Personal")
            .Default(true)
            .Help("Select this option to allow the device to establish a WPA3-Personal connection with eligible AP's.\nPMF (Protected Management Frames) is a prerequisite feature for a WPA3 connection, it needs to be\nexplicitly configured before attempting connection. Please refer to the Wi-Fi Driver API Guide for details.");

        if (EspressifWifiEnableWpa3Sae.Value)
        {
            EspressifWifiEnableSaePk = this.Config<bool>("ESPRESSIF_WIFI_ENABLE_SAE_PK")
                .Prompt("Enable SAE-PK")
                .Default(true)
                .Help("Select this option to enable SAE-PK");
        }

        EspressifWifiEnableSaeH2e = this.Config<bool>("ESPRESSIF_WIFI_ENABLE_SAE_H2E")
            .Prompt("Enable SAE-H2E")
            .Default(true)
            .Help("Select this option to enable SAE-H2E");

        if (EspressifWifiEnableWpa3Sae.Value)
        {
            if (SelectedEspressifWifiMode.Is(EspressifWifiMode.Softap) || SelectedEspressifWifiMode.Is(EspressifWifiMode.StationSoftap))
            {
                EspressifWifiSoftapSaeSupport = this.Config<bool>("ESPRESSIF_WIFI_SOFTAP_SAE_SUPPORT")
                    .Prompt("Enable WPA3 Personal(SAE) SoftAP")
                    .Default(true)
                    .Help("Select this option to enable SAE support in softAP mode.");
            }
        }

        EspressifWifiEnableWpa3OweSta = this.Config<bool>("ESPRESSIF_WIFI_ENABLE_WPA3_OWE_STA")
            .Prompt("Enable OWE STA")
            .Default(true)
            .Help("Select this option to allow the device to establish OWE connection with eligible AP's.\nPMF (Protected Management Frames) is a prerequisite feature for a WPA3 connection, it needs to be\nexplicitly configured before attempting connection. Please refer to the Wi-Fi Driver API Guide for details.");

        SelectedEspressifWifiMgmtRxBuffer = this.Choice<EspressifWifiMgmtRxBuffer>("ESPRESSIF_WIFI_MGMT_RX_BUFFER", choice =>
        {
            choice.Prompt("Type of WiFi RX MGMT buffers");
            choice.Default(EspressifWifiMgmtRxBuffer.StaticRxMgmtBuffer);
            choice.Help("Select type of WiFi RX MGMT buffers:\n\nIf \"Static\" is selected, WiFi RX MGMT buffers are allocated when WiFi is initialized and released\nwhen WiFi is de-initialized. The size of each static RX MGMT buffer is fixed to about 500 Bytes.\n\nIf \"Dynamic\" is selected, each WiFi RX MGMT buffer is allocated as needed when a MGMT data frame is\nreceived. The MGMT buffer is freed after the MGMT data frame has been processed by the WiFi driver.");

            choice.Option(EspressifWifiMgmtRxBuffer.StaticRxMgmtBuffer, "ESPRESSIF_WIFI_STATIC_RX_MGMT_BUFFER", "Static");

            choice.Option(EspressifWifiMgmtRxBuffer.DynamicRxMgmtBuffer, "ESPRESSIF_WIFI_DYNAMIC_RX_MGMT_BUFFER", "Dynamic");
        });

        EspressifWifiDynamicRxMgmtBufferType = this.Config<int>("ESPRESSIF_WIFI_DYNAMIC_RX_MGMT_BUFFER_TYPE")
            .Default(0, when: () => SelectedEspressifWifiMgmtRxBuffer.Is(EspressifWifiMgmtRxBuffer.StaticRxMgmtBuffer))
            .Default(1, when: () => SelectedEspressifWifiMgmtRxBuffer.Is(EspressifWifiMgmtRxBuffer.DynamicRxMgmtBuffer));

        EspressifWifiStaticRxBufferNum = this.Config<int>("ESPRESSIF_WIFI_STATIC_RX_BUFFER_NUM")
            .Prompt("Max number of WiFi static RX buffers")
            .Range(static () => RuleValue.From("2"), static () => RuleValue.From("25"))
            .Default(10)
            .Help("Set the number of WiFi static RX buffers. Each buffer takes approximately 1.6KB of RAM.\nThe static rx buffers are allocated when esp_wifi_init is called, they are not freed\nuntil esp_wifi_deinit is called.\n\nWiFi hardware use these buffers to receive all 802.11 frames.\nA higher number may allow higher throughput but increases memory use. If ESPRESSIF_WIFI_AMPDU_RX_ENABLED\nis enabled, this value is recommended to set equal or bigger than ESPRESSIF_WIFI_RX_BA_WIN in order to\nachieve better throughput and compatibility with both stations and APs.");

        EspressifWifiDynamicRxBufferNum = this.Config<int>("ESPRESSIF_WIFI_DYNAMIC_RX_BUFFER_NUM")
            .Prompt("Max number of WiFi dynamic RX buffers")
            .Default(32)
            .Help("Set the number of WiFi dynamic RX buffers, 0 means unlimited RX buffers will be allocated\n(provided sufficient free RAM). The size of each dynamic RX buffer depends on the size of\nthe received data frame.\n\nFor each received data frame, the WiFi driver makes a copy to an RX buffer and then delivers\nit to the high layer TCP/IP stack. The dynamic RX buffer is freed after the higher layer has\nsuccessfully received the data frame.\n\nFor some applications, WiFi data frames may be received faster than the application can\nprocess them. In these cases we may run out of memory if RX buffer number is unlimited (0).\n\nIf a dynamic RX buffer limit is set, it should be at least the number of static RX buffers.");

        SelectedEspressifWifiTxBuffer = this.Choice<EspressifWifiTxBuffer>("ESPRESSIF_WIFI_TX_BUFFER", choice =>
        {
            choice.Prompt("Type of WiFi TX buffers");
            choice.Default(EspressifWifiTxBuffer.DynamicTxBuffer);
            choice.Help("Select type of WiFi TX buffers:\n\nIf \"Static\" is selected, WiFi TX buffers are allocated when WiFi is initialized and released\nwhen WiFi is de-initialized. The size of each static TX buffer is fixed to about 1.6KB.\n\nIf \"Dynamic\" is selected, each WiFi TX buffer is allocated as needed when a data frame is\ndelivered to the Wifi driver from the TCP/IP stack. The buffer is freed after the data frame\nhas been sent by the WiFi driver. The size of each dynamic TX buffer depends on the length\nof each data frame sent by the TCP/IP layer.\n\nIf PSRAM is enabled, \"Static\" should be selected to guarantee enough WiFi TX buffers.\nIf PSRAM is disabled, \"Dynamic\" should be selected to improve the utilization of RAM.\n\nTODO: There is a special dependency for Dynamic if SPIRAM is enabled.");

            choice.Option(EspressifWifiTxBuffer.StaticTxBuffer, "ESPRESSIF_WIFI_STATIC_TX_BUFFER", "Static");

            choice.Option(EspressifWifiTxBuffer.DynamicTxBuffer, "ESPRESSIF_WIFI_DYNAMIC_TX_BUFFER", "Dynamic");
        });

        EspressifWifiTxBufferType = this.Config<int>("ESPRESSIF_WIFI_TX_BUFFER_TYPE")
            .Default(0, when: () => SelectedEspressifWifiTxBuffer.Is(EspressifWifiTxBuffer.StaticTxBuffer))
            .Default(1, when: () => SelectedEspressifWifiTxBuffer.Is(EspressifWifiTxBuffer.DynamicTxBuffer));

        EspressifWifiStaticTxBufferNum = this.Config<int>("ESPRESSIF_WIFI_STATIC_TX_BUFFER_NUM")
            .Prompt("Max number of WiFi static TX buffers")
            .Range(static () => RuleValue.From("2"), static () => RuleValue.From("64"))
            .Default(16)
            .Help("Set the number of WiFi static TX buffers. Each buffer takes approximately 1.6KB of RAM.\nThe static RX buffers are allocated when esp_wifi_init() is called, they are not released\nuntil esp_wifi_deinit() is called.\n\nThis value might be reduced to save memory if the application does not need to send\nframes at a high rate.\n\nFor each transmitted data frame from the higher layer TCP/IP stack, the WiFi driver makes a\ncopy of it in a TX buffer.  For some applications especially UDP applications, the upper\nlayer can deliver frames faster than WiFi layer can transmit. In these cases, we may run out\nof TX buffers.");

        EspressifWifiDynamicTxBufferNum = this.Config<int>("ESPRESSIF_WIFI_DYNAMIC_TX_BUFFER_NUM")
            .Prompt("Max number of WiFi dynamic TX buffers")
            .Range(static () => RuleValue.From("1"), static () => RuleValue.From("128"))
            .Default(32)
            .Help("Set the number of WiFi dynamic TX buffers. The size of each dynamic TX buffer is not fixed,\nit depends on the size of each transmitted data frame.\n\nFor each transmitted frame from the higher layer TCP/IP stack, the WiFi driver makes a copy\nof it in a TX buffer. For some applications, especially UDP applications, the upper layer\ncan deliver frames faster than WiFi layer can transmit. In these cases, we may run out of TX\nbuffers.");

        EspressifWifiRxMgmtBufNumDef = this.Config<int>("ESPRESSIF_WIFI_RX_MGMT_BUF_NUM_DEF")
            .Prompt("Max number of WiFi RX MGMT buffers")
            .Range(static () => RuleValue.From("1"), static () => RuleValue.From("10"))
            .Default(5)
            .Help("Set the number of WiFi RX_MGMT buffers.\nFor Management buffers, the number of dynamic and static management buffers is the same.");

        EspressifWifiAmpduTxEnabled = this.Config<bool>("ESPRESSIF_WIFI_AMPDU_TX_ENABLED")
            .Prompt("Wi-Fi TX AMPDU")
            .Default(true)
            .Help("Select this option to enable AMPDU TX feature");

        if (EspressifWifiAmpduTxEnabled.Value)
        {
            EspressifWifiTxBaWin = this.Config<int>("ESPRESSIF_WIFI_TX_BA_WIN")
                .Prompt("WiFi AMPDU TX BA window size")
                .Range(static () => RuleValue.From("2"), static () => RuleValue.From("32"))
                .Default(6);
        }

        EspressifWifiAmpduRxEnabled = this.Config<bool>("ESPRESSIF_WIFI_AMPDU_RX_ENABLED")
            .Prompt("WiFi AMPDU RX")
            .Default(true)
            .Help("Select this option to enable AMPDU RX feature");

        if (EspressifWifiAmpduRxEnabled.Value)
        {
            EspressifWifiRxBaWin = this.Config<int>("ESPRESSIF_WIFI_RX_BA_WIN")
                .Prompt("WiFi AMPDU RX BA window size")
                .Range(static () => RuleValue.From("2"), static () => RuleValue.From("32"))
                .Default(6)
                .Help("Set the size of WiFi Block Ack RX window. Generally a bigger value means higher throughput and better\ncompatibility but more memory. Most of time we should NOT change the default value unless special\nreason, e.g. test the maximum UDP RX throughput with iperf etc. For iperf test in shieldbox, the\nrecommended value is 9~12. If PSRAM is used and WiFi memory is preferred to allocate in PSRAM first,\nthe default and minimum value should be 16 to achieve better throughput and compatibility with both\nstations and APs.");
        }

        EspressifWifiGcmpSupport = this.Config<bool>("ESPRESSIF_WIFI_GCMP_SUPPORT")
            .Prompt("WiFi GCMP Support(GCMP128 and GCMP256)")
            .Default(false)
            .Help("Select this option to enable GCMP support. GCMP support is compulsory for WiFi Suite-B support.");

        EspressifWifiGmacSupport = this.Config<bool>("ESPRESSIF_WIFI_GMAC_SUPPORT")
            .Prompt("WiFi GMAC Support(GMAC128 and GMAC256)")
            .Default(false)
            .Help("Select this option to enable GMAC support. GMAC support is compulsory for WiFi 192-bit certification.");

        EspressifWifiConnectTimeout = this.Config<int>("ESPRESSIF_WIFI_CONNECT_TIMEOUT")
            .Prompt("Connect timeout in second")
            .Default(10)
            .Help("Max waiting time of connecting to AP.");

        EspressifWifiScanResultSize = this.Config<int>("ESPRESSIF_WIFI_SCAN_RESULT_SIZE")
            .Prompt("Scan result buffer")
            .Default(4096)
            .Help("Maximum scan result buffer size.");

        EspressifWifiStaDisconnectPm = this.Config<bool>("ESPRESSIF_WIFI_STA_DISCONNECT_PM")
            .Prompt("Power Management for station when disconnected")
            .Default(true)
            .Help("Select this option to enable power management for station when disconnected.\nChip will do modem-sleep when RF module is not in use anymore.");

        SelectedEspressifPowerSaveMode = this.Choice<EspressifPowerSaveMode>("ESPRESSIF_POWER_SAVE_MODE", choice =>
        {
            choice.Prompt("Wi-Fi Power save mode");
            choice.Default(EspressifPowerSaveMode.None);
            choice.Help("Wi-Fi supports the Modem-sleep mode which refers to the legacy power-saving mode in the IEEE 802.11 protocol.\nModem-sleep mode works in station-only mode and the station must connect to the AP first. If the Modem-sleep\nmode is enabled, station will switch between active and sleep state periodically. In sleep state, RF, PHY and\nBB are turned off in order to reduce power consumption. Station can keep connection with AP in modem-sleep mode.\n\nModem-sleep mode includes minimum and maximum power-saving modes.\n\nIn minimum power-saving mode, station wakes\nup every DTIM to receive beacon. Broadcast data will not be lost because it is transmitted after DTIM.\nHowever, it cannot save much more power if DTIM is short for DTIM is determined by AP.\n\nIn maximum power-saving mode, station wakes up in every listen interval to receive beacon. This listen interval\ncan be set to be longer than the AP DTIM period. Broadcast data may be lost because station may be in sleep\nstate at DTIM time. If listen interval is longer, more power is saved, but broadcast data is more easy to lose.\nListen interval can be configured by setting ESPRESSIF_WIFI_LISTEN_INTERVAL.\n\nESPRESSIF_POWER_SAVE_NONE disables Modem-sleep mode entirely. Disabling it increases power consumption, but\nminimizes the delay in receiving Wi-Fi data in real time. When Modem-sleep mode is enabled, the delay in\nreceiving Wi-Fi data may be the same as the DTIM cycle (minimum power-saving mode) or the listening interval\n(maximum power-saving mode). Setting ESPRESSIF_POWER_SAVE_NONE is suitable when high throughput is required.");

            choice.Option(EspressifPowerSaveMode.None, "ESPRESSIF_POWER_SAVE_NONE", "No power save");

            choice.Option(EspressifPowerSaveMode.MinModem, "ESPRESSIF_POWER_SAVE_MIN_MODEM", "Minimum modem power saving.");

            choice.Option(EspressifPowerSaveMode.MaxModem, "ESPRESSIF_POWER_SAVE_MAX_MODEM", "Maximum modem power saving");
        });

        if (SelectedEspressifPowerSaveMode.Is(EspressifPowerSaveMode.MaxModem))
        {
            EspressifWifiListenInterval = this.Config<int>("ESPRESSIF_WIFI_LISTEN_INTERVAL")
                .Prompt("Wi-Fi listen interval")
                .Default(3)
                .Help("Interval for station to listen to beacon from AP. The unit of listen interval is one beacon interval.\nFor example, if beacon interval is 100 ms and listen interval is 3, the interval for station to listen\nto beacon is 300 ms.");
        }
    }
}

internal sealed class EspressifBleConfigurationMenu : Menu
{
    public Config<int> EspressifBleTaskStackSize { get; private set; } = null!;
    public Config<int> EspressifBleTaskPriority { get; private set; } = null!;
    public Config<int> EspressifBleInterruptSaveStatus { get; private set; } = null!;

    internal EspressifBleConfigurationMenu() : base("BLE Configuration")
    {
        EspressifBleTaskStackSize = this.Config<int>("ESPRESSIF_BLE_TASK_STACK_SIZE")
            .Prompt("Controller task stack size")
            .Default(4096);

        EspressifBleTaskPriority = this.Config<int>("ESPRESSIF_BLE_TASK_PRIORITY")
            .Prompt("Controller task priority")
            .Default(253);

        EspressifBleInterruptSaveStatus = this.Config<int>("ESPRESSIF_BLE_INTERRUPT_SAVE_STATUS")
            .Prompt("Number of interrupt save status")
            .Default(3)
            .Help("Number of interrupt save status variables to keep track. Increase it if any related bug is found.");
    }
}

internal sealed class EspressifPmExt1WakeupSourcesMenu : Menu
{
    public enum PmExt1WakeupTriggerMode { Low, High }
    public Config<bool> PmExt1WakeupRtcGpio0 { get; private set; } = null!;
    public Config<bool> PmExt1WakeupRtcGpio1 { get; private set; } = null!;
    public Config<bool> PmExt1WakeupRtcGpio2 { get; private set; } = null!;
    public Config<bool> PmExt1WakeupRtcGpio3 { get; private set; } = null!;
    public Config<bool> PmExt1WakeupRtcGpio4 { get; private set; } = null!;
    public Config<bool> PmExt1WakeupRtcGpio5 { get; private set; } = null!;
    public Config<bool> PmExt1WakeupRtcGpio6 { get; private set; } = null!;
    public Config<bool> PmExt1WakeupRtcGpio7 { get; private set; } = null!;
    public Config<bool> PmExt1WakeupRtcGpio8 { get; private set; } = null!;
    public Config<bool> PmExt1WakeupRtcGpio9 { get; private set; } = null!;
    public Config<bool> PmExt1WakeupRtcGpio10 { get; private set; } = null!;
    public Config<bool> PmExt1WakeupRtcGpio11 { get; private set; } = null!;
    public Config<bool> PmExt1WakeupRtcGpio12 { get; private set; } = null!;
    public Config<bool> PmExt1WakeupRtcGpio13 { get; private set; } = null!;
    public Config<bool> PmExt1WakeupRtcGpio14 { get; private set; } = null!;
    public Config<bool> PmExt1WakeupRtcGpio15 { get; private set; } = null!;
    public Config<bool> PmExt1WakeupRtcGpio16 { get; private set; } = null!;
    public Config<bool> PmExt1WakeupRtcGpio17 { get; private set; } = null!;
    public Config<bool> PmExt1WakeupRtcGpio18 { get; private set; } = null!;
    public Config<bool> PmExt1WakeupRtcGpio19 { get; private set; } = null!;
    public Config<bool> PmExt1WakeupRtcGpio20 { get; private set; } = null!;
    public Config<bool> PmExt1WakeupRtcGpio21 { get; private set; } = null!;
    public Choice<PmExt1WakeupTriggerMode> SelectedPmExt1WakeupTriggerMode { get; private set; } = null!;

    internal EspressifPmExt1WakeupSourcesMenu() : base("PM EXT1 Wakeup Sources")
    {
        PmExt1WakeupRtcGpio0 = this.Config<bool>("PM_EXT1_WAKEUP_RTC_GPIO0")
            .Prompt("RTC_GPIO0")
            .Default(false)
            .Help("Enable RTC GPIO0 as an EXT1 wakeup source.");

        PmExt1WakeupRtcGpio1 = this.Config<bool>("PM_EXT1_WAKEUP_RTC_GPIO1")
            .Prompt("RTC_GPIO1")
            .Default(false)
            .Help("Enable RTC GPIO1 as an EXT1 wakeup source.");

        PmExt1WakeupRtcGpio2 = this.Config<bool>("PM_EXT1_WAKEUP_RTC_GPIO2")
            .Prompt("RTC_GPIO2")
            .Default(false)
            .Help("Enable RTC GPIO2 as an EXT1 wakeup source.");

        PmExt1WakeupRtcGpio3 = this.Config<bool>("PM_EXT1_WAKEUP_RTC_GPIO3")
            .Prompt("RTC_GPIO3")
            .Default(false)
            .Help("Enable RTC GPIO3 as an EXT1 wakeup source.");

        PmExt1WakeupRtcGpio4 = this.Config<bool>("PM_EXT1_WAKEUP_RTC_GPIO4")
            .Prompt("RTC_GPIO4")
            .Default(false)
            .Help("Enable RTC GPIO4 as an EXT1 wakeup source.");

        PmExt1WakeupRtcGpio5 = this.Config<bool>("PM_EXT1_WAKEUP_RTC_GPIO5")
            .Prompt("RTC_GPIO5")
            .Default(false)
            .Help("Enable RTC GPIO5 as an EXT1 wakeup source.");

        PmExt1WakeupRtcGpio6 = this.Config<bool>("PM_EXT1_WAKEUP_RTC_GPIO6")
            .Prompt("RTC_GPIO6")
            .Default(false)
            .Help("Enable RTC GPIO6 as an EXT1 wakeup source.");

        PmExt1WakeupRtcGpio7 = this.Config<bool>("PM_EXT1_WAKEUP_RTC_GPIO7")
            .Prompt("RTC_GPIO7")
            .Default(false)
            .Help("Enable RTC GPIO7 as an EXT1 wakeup source.");

        PmExt1WakeupRtcGpio8 = this.Config<bool>("PM_EXT1_WAKEUP_RTC_GPIO8")
            .Prompt("RTC_GPIO8")
            .Default(false)
            .Help("Enable RTC GPIO8 as an EXT1 wakeup source.");

        PmExt1WakeupRtcGpio9 = this.Config<bool>("PM_EXT1_WAKEUP_RTC_GPIO9")
            .Prompt("RTC_GPIO9")
            .Default(false)
            .Help("Enable RTC GPIO9 as an EXT1 wakeup source.");

        PmExt1WakeupRtcGpio10 = this.Config<bool>("PM_EXT1_WAKEUP_RTC_GPIO10")
            .Prompt("RTC_GPIO10")
            .Default(false)
            .Help("Enable RTC GPIO10 as an EXT1 wakeup source.");

        PmExt1WakeupRtcGpio11 = this.Config<bool>("PM_EXT1_WAKEUP_RTC_GPIO11")
            .Prompt("RTC_GPIO11")
            .Default(false)
            .Help("Enable RTC GPIO11 as an EXT1 wakeup source.");

        PmExt1WakeupRtcGpio12 = this.Config<bool>("PM_EXT1_WAKEUP_RTC_GPIO12")
            .Prompt("RTC_GPIO12")
            .Default(false)
            .Help("Enable RTC GPIO12 as an EXT1 wakeup source.");

        PmExt1WakeupRtcGpio13 = this.Config<bool>("PM_EXT1_WAKEUP_RTC_GPIO13")
            .Prompt("RTC_GPIO13")
            .Default(false)
            .Help("Enable RTC GPIO13 as an EXT1 wakeup source.");

        PmExt1WakeupRtcGpio14 = this.Config<bool>("PM_EXT1_WAKEUP_RTC_GPIO14")
            .Prompt("RTC_GPIO14")
            .Default(false)
            .Help("Enable RTC GPIO14 as an EXT1 wakeup source.");

        PmExt1WakeupRtcGpio15 = this.Config<bool>("PM_EXT1_WAKEUP_RTC_GPIO15")
            .Prompt("RTC_GPIO15")
            .Default(false)
            .Help("Enable RTC GPIO15 as an EXT1 wakeup source.");

        PmExt1WakeupRtcGpio16 = this.Config<bool>("PM_EXT1_WAKEUP_RTC_GPIO16")
            .Prompt("RTC_GPIO16")
            .Default(false)
            .Help("Enable RTC GPIO16 as an EXT1 wakeup source.");

        PmExt1WakeupRtcGpio17 = this.Config<bool>("PM_EXT1_WAKEUP_RTC_GPIO17")
            .Prompt("RTC_GPIO17")
            .Default(false)
            .Help("Enable RTC GPIO17 as an EXT1 wakeup source.");

        if (Symbols.ArchChipEsp32s2.Value || Symbols.ArchChipEsp32s3.Value)
        {
            PmExt1WakeupRtcGpio18 = this.Config<bool>("PM_EXT1_WAKEUP_RTC_GPIO18")
                .Prompt("RTC_GPIO18")
                .Default(false)
                .Help("Enable RTC GPIO18 as an EXT1 wakeup source.");
        }

        if (Symbols.ArchChipEsp32s2.Value || Symbols.ArchChipEsp32s3.Value)
        {
            PmExt1WakeupRtcGpio19 = this.Config<bool>("PM_EXT1_WAKEUP_RTC_GPIO19")
                .Prompt("RTC_GPIO19")
                .Default(false)
                .Help("Enable RTC GPIO19 as an EXT1 wakeup source.");
        }

        if (Symbols.ArchChipEsp32s2.Value || Symbols.ArchChipEsp32s3.Value)
        {
            PmExt1WakeupRtcGpio20 = this.Config<bool>("PM_EXT1_WAKEUP_RTC_GPIO20")
                .Prompt("RTC_GPIO20")
                .Default(false)
                .Help("Enable RTC GPIO20 as an EXT1 wakeup source.");
        }

        if (Symbols.ArchChipEsp32s2.Value || Symbols.ArchChipEsp32s3.Value)
        {
            PmExt1WakeupRtcGpio21 = this.Config<bool>("PM_EXT1_WAKEUP_RTC_GPIO21")
                .Prompt("RTC_GPIO21")
                .Default(false)
                .Help("Enable RTC GPIO20 as an EXT1 wakeup source.");
        }

        SelectedPmExt1WakeupTriggerMode = this.Choice<PmExt1WakeupTriggerMode>("PM_EXT1_WAKEUP_TRIGGER_MODE", choice =>
        {
            choice.Prompt("PM EXT1 Wakeup Trigger Mode");
            choice.Default(PmExt1WakeupTriggerMode.Low);

            choice.Option(PmExt1WakeupTriggerMode.Low, "PM_EXT1_WAKEUP_TRIGGER_ANY_LOW", "Wake the chip when any of the selected GPIOs go low");

            choice.Option(PmExt1WakeupTriggerMode.High, "PM_EXT1_WAKEUP_TRIGGER_ANY_HIGH", "Wake the chip when any of the selected GPIOs go high");
        });
    }
}

internal sealed class EspressifPmExt0WakeupSourcesMenu : Menu
{
    public enum PmExt0WakeupTriggerMode { Low, High }
    public Config<int> PmExt0WakeupGpio { get; private set; } = null!;
    public Choice<PmExt0WakeupTriggerMode> SelectedPmExt0WakeupTriggerMode { get; private set; } = null!;

    internal EspressifPmExt0WakeupSourcesMenu() : base("PM EXT0 Wakeup Sources")
    {
        if (Symbols.PmExt0Wakeup.Value)
        {
            PmExt0WakeupGpio = this.Config<int>("PM_EXT0_WAKEUP_GPIO")
                .Prompt("EXT0 Wakeup GPIO")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("17"), when: static () => Symbols.ArchChipEsp32.Value)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("21"), when: static () => Symbols.ArchChipEsp32s2.Value || Symbols.ArchChipEsp32s3.Value)
                .Help("GPIO to wake the device up from PM_STANDBY or PM_SLEEP using as EXT0 wakeup GPIO");
        }

        SelectedPmExt0WakeupTriggerMode = this.Choice<PmExt0WakeupTriggerMode>("PM_EXT0_WAKEUP_TRIGGER_MODE", choice =>
        {
            choice.Prompt("PM EXT0 Wakeup Trigger Mode");
            choice.Default(PmExt0WakeupTriggerMode.Low);

            choice.Option(PmExt0WakeupTriggerMode.Low, "PM_EXT0_WAKEUP_TRIGGER_LOW", "Wake the chip when the selected GPIO go low");

            choice.Option(PmExt0WakeupTriggerMode.High, "PM_EXT0_WAKEUP_TRIGGER_HIGH", "Wake the chip when the selected GPIO go high");
        });
    }
}

internal sealed class EspressifPmGpioWakeupSourcesMenu : Menu
{
    public enum PmGpioWakeupTriggerMode { Low, High }
    public Config<bool> PmGpioWakeupGpio0 { get; private set; } = null!;
    public Config<bool> PmGpioWakeupGpio1 { get; private set; } = null!;
    public Config<bool> PmGpioWakeupGpio2 { get; private set; } = null!;
    public Config<bool> PmGpioWakeupGpio3 { get; private set; } = null!;
    public Config<bool> PmGpioWakeupGpio4 { get; private set; } = null!;
    public Config<bool> PmGpioWakeupGpio5 { get; private set; } = null!;
    public Config<bool> PmGpioWakeupGpio6 { get; private set; } = null!;
    public Config<bool> PmGpioWakeupGpio7 { get; private set; } = null!;
    public Config<bool> PmGpioWakeupGpio8 { get; private set; } = null!;
    public Config<bool> PmGpioWakeupGpio9 { get; private set; } = null!;
    public Config<bool> PmGpioWakeupGpio10 { get; private set; } = null!;
    public Config<bool> PmGpioWakeupGpio11 { get; private set; } = null!;
    public Config<bool> PmGpioWakeupGpio12 { get; private set; } = null!;
    public Config<bool> PmGpioWakeupGpio13 { get; private set; } = null!;
    public Config<bool> PmGpioWakeupGpio14 { get; private set; } = null!;
    public Config<bool> PmGpioWakeupGpio15 { get; private set; } = null!;
    public Config<bool> PmGpioWakeupGpio16 { get; private set; } = null!;
    public Config<bool> PmGpioWakeupGpio17 { get; private set; } = null!;
    public Config<bool> PmGpioWakeupGpio18 { get; private set; } = null!;
    public Config<bool> PmGpioWakeupGpio19 { get; private set; } = null!;
    public Config<bool> PmGpioWakeupGpio20 { get; private set; } = null!;
    public Config<bool> PmGpioWakeupGpio21 { get; private set; } = null!;
    public Config<bool> PmGpioWakeupGpio22 { get; private set; } = null!;
    public Config<bool> PmGpioWakeupGpio23 { get; private set; } = null!;
    public Config<bool> PmGpioWakeupGpio24 { get; private set; } = null!;
    public Config<bool> PmGpioWakeupGpio25 { get; private set; } = null!;
    public Config<bool> PmGpioWakeupGpio26 { get; private set; } = null!;
    public Config<bool> PmGpioWakeupGpio27 { get; private set; } = null!;
    public Config<bool> PmGpioWakeupGpio28 { get; private set; } = null!;
    public Config<bool> PmGpioWakeupGpio29 { get; private set; } = null!;
    public Config<bool> PmGpioWakeupGpio30 { get; private set; } = null!;
    public Config<bool> PmGpioWakeupGpio31 { get; private set; } = null!;
    public Config<bool> PmGpioWakeupGpio32 { get; private set; } = null!;
    public Config<bool> PmGpioWakeupGpio33 { get; private set; } = null!;
    public Config<bool> PmGpioWakeupGpio34 { get; private set; } = null!;
    public Config<bool> PmGpioWakeupGpio35 { get; private set; } = null!;
    public Config<bool> PmGpioWakeupGpio36 { get; private set; } = null!;
    public Config<bool> PmGpioWakeupGpio37 { get; private set; } = null!;
    public Config<bool> PmGpioWakeupGpio38 { get; private set; } = null!;
    public Config<bool> PmGpioWakeupGpio39 { get; private set; } = null!;
    public Config<bool> PmGpioWakeupGpio40 { get; private set; } = null!;
    public Config<bool> PmGpioWakeupGpio41 { get; private set; } = null!;
    public Config<bool> PmGpioWakeupGpio42 { get; private set; } = null!;
    public Config<bool> PmGpioWakeupGpio43 { get; private set; } = null!;
    public Config<bool> PmGpioWakeupGpio44 { get; private set; } = null!;
    public Config<bool> PmGpioWakeupGpio45 { get; private set; } = null!;
    public Config<bool> PmGpioWakeupGpio46 { get; private set; } = null!;
    public Config<bool> PmGpioWakeupGpio47 { get; private set; } = null!;
    public Config<bool> PmGpioWakeupGpio48 { get; private set; } = null!;
    public Choice<PmGpioWakeupTriggerMode> SelectedPmGpioWakeupTriggerMode { get; private set; } = null!;

    internal EspressifPmGpioWakeupSourcesMenu() : base("PM GPIO Wakeup Sources")
    {
        PmGpioWakeupGpio0 = this.Config<bool>("PM_GPIO_WAKEUP_GPIO0")
            .Prompt("GPIO0")
            .Default(false)
            .Help("Enable GPIO0 as an GPIO wakeup source.");

        PmGpioWakeupGpio1 = this.Config<bool>("PM_GPIO_WAKEUP_GPIO1")
            .Prompt("GPIO1")
            .Default(false)
            .Help("Enable GPIO1 as an GPIO wakeup source.");

        PmGpioWakeupGpio2 = this.Config<bool>("PM_GPIO_WAKEUP_GPIO2")
            .Prompt("GPIO2")
            .Default(false)
            .Help("Enable GPIO2 as an GPIO wakeup source.");

        PmGpioWakeupGpio3 = this.Config<bool>("PM_GPIO_WAKEUP_GPIO3")
            .Prompt("GPIO3")
            .Default(false)
            .Help("Enable GPIO3 as an GPIO wakeup source.");

        PmGpioWakeupGpio4 = this.Config<bool>("PM_GPIO_WAKEUP_GPIO4")
            .Prompt("GPIO4")
            .Default(false)
            .Help("Enable GPIO4 as an GPIO wakeup source.");

        PmGpioWakeupGpio5 = this.Config<bool>("PM_GPIO_WAKEUP_GPIO5")
            .Prompt("GPIO5")
            .Default(false)
            .Help("Enable GPIO5 as an GPIO wakeup source.");

        PmGpioWakeupGpio6 = this.Config<bool>("PM_GPIO_WAKEUP_GPIO6")
            .Prompt("GPIO6")
            .Default(false)
            .Help("Enable GPIO6 as an GPIO wakeup source.");

        PmGpioWakeupGpio7 = this.Config<bool>("PM_GPIO_WAKEUP_GPIO7")
            .Prompt("GPIO7")
            .Default(false)
            .Help("Enable GPIO7 as an GPIO wakeup source.");

        PmGpioWakeupGpio8 = this.Config<bool>("PM_GPIO_WAKEUP_GPIO8")
            .Prompt("GPIO8")
            .Default(false)
            .Help("Enable GPIO8 as an GPIO wakeup source.");

        PmGpioWakeupGpio9 = this.Config<bool>("PM_GPIO_WAKEUP_GPIO9")
            .Prompt("GPIO9")
            .Default(false)
            .Help("Enable GPIO9 as an GPIO wakeup source.");

        PmGpioWakeupGpio10 = this.Config<bool>("PM_GPIO_WAKEUP_GPIO10")
            .Prompt("GPIO10")
            .Default(false)
            .Help("Enable GPIO10 as an GPIO wakeup source.");

        PmGpioWakeupGpio11 = this.Config<bool>("PM_GPIO_WAKEUP_GPIO11")
            .Prompt("GPIO11")
            .Default(false)
            .Help("Enable GPIO11 as an GPIO wakeup source.");

        PmGpioWakeupGpio12 = this.Config<bool>("PM_GPIO_WAKEUP_GPIO12")
            .Prompt("GPIO12")
            .Default(false)
            .Help("Enable GPIO12 as an GPIO wakeup source.");

        PmGpioWakeupGpio13 = this.Config<bool>("PM_GPIO_WAKEUP_GPIO13")
            .Prompt("GPIO13")
            .Default(false)
            .Help("Enable GPIO13 as an GPIO wakeup source.");

        PmGpioWakeupGpio14 = this.Config<bool>("PM_GPIO_WAKEUP_GPIO14")
            .Prompt("GPIO14")
            .Default(false)
            .Help("Enable GPIO14 as an GPIO wakeup source.");

        PmGpioWakeupGpio15 = this.Config<bool>("PM_GPIO_WAKEUP_GPIO15")
            .Prompt("GPIO15")
            .Default(false)
            .Help("Enable GPIO15 as an GPIO wakeup source.");

        PmGpioWakeupGpio16 = this.Config<bool>("PM_GPIO_WAKEUP_GPIO16")
            .Prompt("GPIO16")
            .Default(false)
            .Help("Enable GPIO16 as an GPIO wakeup source.");

        PmGpioWakeupGpio17 = this.Config<bool>("PM_GPIO_WAKEUP_GPIO17")
            .Prompt("GPIO17")
            .Default(false)
            .Help("Enable GPIO17 as an GPIO wakeup source.");

        PmGpioWakeupGpio18 = this.Config<bool>("PM_GPIO_WAKEUP_GPIO18")
            .Prompt("GPIO18")
            .Default(false)
            .Help("Enable GPIO18 as an GPIO wakeup source.");

        PmGpioWakeupGpio19 = this.Config<bool>("PM_GPIO_WAKEUP_GPIO19")
            .Prompt("GPIO19")
            .Default(false)
            .Help("Enable GPIO19 as an GPIO wakeup source.");

        PmGpioWakeupGpio20 = this.Config<bool>("PM_GPIO_WAKEUP_GPIO20")
            .Prompt("GPIO20")
            .Default(false)
            .Help("Enable GPIO20 as an GPIO wakeup source.");

        PmGpioWakeupGpio21 = this.Config<bool>("PM_GPIO_WAKEUP_GPIO21")
            .Prompt("GPIO21")
            .Default(false)
            .Help("Enable GPIO21 as an GPIO wakeup source.");

        PmGpioWakeupGpio22 = this.Config<bool>("PM_GPIO_WAKEUP_GPIO22")
            .Prompt("GPIO22")
            .Default(false)
            .Help("Enable GPIO22 as an GPIO wakeup source.");

        PmGpioWakeupGpio23 = this.Config<bool>("PM_GPIO_WAKEUP_GPIO23")
            .Prompt("GPIO23")
            .Default(false)
            .Help("Enable GPIO23 as an GPIO wakeup source.");

        PmGpioWakeupGpio24 = this.Config<bool>("PM_GPIO_WAKEUP_GPIO24")
            .Prompt("GPIO24")
            .Default(false)
            .Help("Enable GPIO24 as an GPIO wakeup source.");

        PmGpioWakeupGpio25 = this.Config<bool>("PM_GPIO_WAKEUP_GPIO25")
            .Prompt("GPIO25")
            .Default(false)
            .Help("Enable GPIO25 as an GPIO wakeup source.");

        PmGpioWakeupGpio26 = this.Config<bool>("PM_GPIO_WAKEUP_GPIO26")
            .Prompt("GPIO26")
            .Default(false)
            .Help("Enable GPIO26 as an GPIO wakeup source.");

        PmGpioWakeupGpio27 = this.Config<bool>("PM_GPIO_WAKEUP_GPIO27")
            .Prompt("GPIO27")
            .Default(false)
            .Help("Enable GPIO27 as an GPIO wakeup source.");

        PmGpioWakeupGpio28 = this.Config<bool>("PM_GPIO_WAKEUP_GPIO28")
            .Prompt("GPIO28")
            .Default(false)
            .Help("Enable GPIO28 as an GPIO wakeup source.");

        PmGpioWakeupGpio29 = this.Config<bool>("PM_GPIO_WAKEUP_GPIO29")
            .Prompt("GPIO29")
            .Default(false)
            .Help("Enable GPIO29 as an GPIO wakeup source.");

        PmGpioWakeupGpio30 = this.Config<bool>("PM_GPIO_WAKEUP_GPIO30")
            .Prompt("GPIO30")
            .Default(false)
            .Help("Enable GPIO30 as an GPIO wakeup source.");

        PmGpioWakeupGpio31 = this.Config<bool>("PM_GPIO_WAKEUP_GPIO31")
            .Prompt("GPIO31")
            .Default(false)
            .Help("Enable GPIO31 as an GPIO wakeup source.");

        PmGpioWakeupGpio32 = this.Config<bool>("PM_GPIO_WAKEUP_GPIO32")
            .Prompt("GPIO32")
            .Default(false)
            .Help("Enable GPIO32 as an GPIO wakeup source.");

        PmGpioWakeupGpio33 = this.Config<bool>("PM_GPIO_WAKEUP_GPIO33")
            .Prompt("GPIO33")
            .Default(false)
            .Help("Enable GPIO33 as an GPIO wakeup source.");

        PmGpioWakeupGpio34 = this.Config<bool>("PM_GPIO_WAKEUP_GPIO34")
            .Prompt("GPIO34")
            .Default(false)
            .Help("Enable GPIO34 as an GPIO wakeup source.");

        PmGpioWakeupGpio35 = this.Config<bool>("PM_GPIO_WAKEUP_GPIO35")
            .Prompt("GPIO35")
            .Default(false)
            .Help("Enable GPIO35 as an GPIO wakeup source.");

        PmGpioWakeupGpio36 = this.Config<bool>("PM_GPIO_WAKEUP_GPIO36")
            .Prompt("GPIO36")
            .Default(false)
            .Help("Enable GPIO36 as an GPIO wakeup source.");

        PmGpioWakeupGpio37 = this.Config<bool>("PM_GPIO_WAKEUP_GPIO37")
            .Prompt("GPIO37")
            .Default(false)
            .Help("Enable GPIO37 as an GPIO wakeup source.");

        PmGpioWakeupGpio38 = this.Config<bool>("PM_GPIO_WAKEUP_GPIO38")
            .Prompt("GPIO38")
            .Default(false)
            .Help("Enable GPIO38 as an GPIO wakeup source.");

        PmGpioWakeupGpio39 = this.Config<bool>("PM_GPIO_WAKEUP_GPIO39")
            .Prompt("GPIO39")
            .Default(false)
            .Help("Enable GPIO39 as an GPIO wakeup source.");

        if (Symbols.ArchChipEsp32s2.Value || Symbols.ArchChipEsp32s3.Value)
        {
            PmGpioWakeupGpio40 = this.Config<bool>("PM_GPIO_WAKEUP_GPIO40")
                .Prompt("GPIO40")
                .Default(false)
                .Help("Enable GPIO40 as an GPIO wakeup source.");
        }

        if (Symbols.ArchChipEsp32s2.Value || Symbols.ArchChipEsp32s3.Value)
        {
            PmGpioWakeupGpio41 = this.Config<bool>("PM_GPIO_WAKEUP_GPIO41")
                .Prompt("GPIO41")
                .Default(false)
                .Help("Enable GPIO41 as an GPIO wakeup source.");
        }

        if (Symbols.ArchChipEsp32s2.Value || Symbols.ArchChipEsp32s3.Value)
        {
            PmGpioWakeupGpio42 = this.Config<bool>("PM_GPIO_WAKEUP_GPIO42")
                .Prompt("GPIO42")
                .Default(false)
                .Help("Enable GPIO42 as an GPIO wakeup source.");
        }

        if (Symbols.ArchChipEsp32s2.Value || Symbols.ArchChipEsp32s3.Value)
        {
            PmGpioWakeupGpio43 = this.Config<bool>("PM_GPIO_WAKEUP_GPIO43")
                .Prompt("GPIO43")
                .Default(false)
                .Help("Enable GPIO43 as an GPIO wakeup source.");
        }

        if (Symbols.ArchChipEsp32s2.Value || Symbols.ArchChipEsp32s3.Value)
        {
            PmGpioWakeupGpio44 = this.Config<bool>("PM_GPIO_WAKEUP_GPIO44")
                .Prompt("GPIO44")
                .Default(false)
                .Help("Enable GPIO44 as an GPIO wakeup source.");
        }

        if (Symbols.ArchChipEsp32s2.Value || Symbols.ArchChipEsp32s3.Value)
        {
            PmGpioWakeupGpio45 = this.Config<bool>("PM_GPIO_WAKEUP_GPIO45")
                .Prompt("GPIO45")
                .Default(false)
                .Help("Enable GPIO45 as an GPIO wakeup source.");
        }

        if (Symbols.ArchChipEsp32s2.Value || Symbols.ArchChipEsp32s3.Value)
        {
            PmGpioWakeupGpio46 = this.Config<bool>("PM_GPIO_WAKEUP_GPIO46")
                .Prompt("GPIO46")
                .Default(false)
                .Help("Enable GPIO46 as an GPIO wakeup source.");
        }

        if (Symbols.ArchChipEsp32s3.Value)
        {
            PmGpioWakeupGpio47 = this.Config<bool>("PM_GPIO_WAKEUP_GPIO47")
                .Prompt("GPIO47")
                .Default(false)
                .Help("Enable GPIO47 as an GPIO wakeup source.");
        }

        if (Symbols.ArchChipEsp32s3.Value)
        {
            PmGpioWakeupGpio48 = this.Config<bool>("PM_GPIO_WAKEUP_GPIO48")
                .Prompt("GPIO48")
                .Default(false)
                .Help("Enable GPIO48 as an GPIO wakeup source.");
        }

        SelectedPmGpioWakeupTriggerMode = this.Choice<PmGpioWakeupTriggerMode>("PM_GPIO_WAKEUP_TRIGGER_MODE", choice =>
        {
            choice.Prompt("PM GPIO Wakeup Trigger Mode");
            choice.Default(PmGpioWakeupTriggerMode.Low);

            choice.Option(PmGpioWakeupTriggerMode.Low, "PM_GPIO_WAKEUP_TRIGGER_ANY_LOW", "Wake the chip when any of the selected GPIOs go low");

            choice.Option(PmGpioWakeupTriggerMode.High, "PM_GPIO_WAKEUP_TRIGGER_ANY_HIGH", "Wake the chip when any of the selected GPIOs go high");
        });
    }
}

internal sealed class EspressifPmUartWakeupSourcesMenu : Menu
{
    public enum PmUartWakeupUartNum { Uart0, Uart1 }
    public Choice<PmUartWakeupUartNum> SelectedPmUartWakeupUartNum { get; private set; } = null!;
    public Config<int> PmUartWakeupActiveEdgeThreshold { get; private set; } = null!;

    internal EspressifPmUartWakeupSourcesMenu() : base("PM UART Wakeup Sources")
    {
        SelectedPmUartWakeupUartNum = this.Choice<PmUartWakeupUartNum>("PM_UART_WAKEUP_UART_NUM", choice =>
        {
            choice.Prompt("PM UART Wakeup UART Number");
            choice.Default(PmUartWakeupUartNum.Uart0, when: static () => Symbols.Esp32Uart0.Value);
            choice.Default(PmUartWakeupUartNum.Uart1, when: static () => Symbols.Esp32Uart1.Value);
            choice.Default(PmUartWakeupUartNum.Uart0, when: static () => Symbols.Esp32s3Uart0.Value);
            choice.Default(PmUartWakeupUartNum.Uart1, when: static () => Symbols.Esp32s3Uart1.Value);

            if (Symbols.Esp32Uart0.Value || Symbols.Esp32s3Uart0.Value)
            {
                choice.Option(PmUartWakeupUartNum.Uart0, "PM_UART_WAKEUP_UART0", "Wake the chip up when UART0 gets a data");
            }

            if (Symbols.Esp32Uart1.Value || Symbols.Esp32s3Uart1.Value)
            {
                choice.Option(PmUartWakeupUartNum.Uart1, "PM_UART_WAKEUP_UART1", "Wake the chip up when UART1 gets a data");
            }
        });

        PmUartWakeupActiveEdgeThreshold = this.Config<int>("PM_UART_WAKEUP_ACTIVE_EDGE_THRESHOLD")
            .Prompt("Number of RXD edge changes to to trigger wake-up")
            .Default(3);
    }
}

internal sealed class EspressifEspWpaSupplicantMenu : Menu
{
    public Config<bool> WpaWapiPsk { get; private set; } = null!;
    public Config<bool> WpaSuiteB192 { get; private set; } = null!;
    public Config<bool> EspWpaDebugPrint { get; private set; } = null!;

    internal EspressifEspWpaSupplicantMenu() : base("ESP WPA-Supplicant")
    {
        WpaWapiPsk = this.Config<bool>("WPA_WAPI_PSK")
            .Prompt("Enable WAPI PSK support")
            .Default(false)
            .Help("Select this option to enable WAPI-PSK\nwhich is a Chinese National Standard Encryption for Wireless LANs (GB 15629.11-2003).");

        WpaSuiteB192 = this.Config<bool>("WPA_SUITE_B_192")
            .Prompt("Enable NSA suite B support with 192-bit key")
            .Default(false)
            .Help("Select this option to enable 192-bit NSA suite-B.\nThis is necessary to support WPA3 192-bit security.");
        if (Symbols.WpaSuiteB192.Value)
        {
            Symbols.EspressifWifiGcmpSupport.Value = true;
            Symbols.EspressifWifiGmacSupport.Value = true;
        }

        EspWpaDebugPrint = this.Config<bool>("ESP_WPA_DEBUG_PRINT")
            .Prompt("Print debug messages from Espressif's WPA Supplicant")
            .Default(false)
            .Help("Select this option to print logging information from WPA supplicant,\nthis includes handshake information and key hex dumps depending\non the project logging level.\n\nEnabling this could increase the build size ~60kb\ndepending on the project logging level.");
    }
}

internal sealed class EspressifSoftAPConfigurationMenu : Menu
{
    public Config<string> EspressifWifiSoftapDefaultSsid { get; private set; } = null!;
    public Config<string> EspressifWifiSoftapDefaultPassword { get; private set; } = null!;
    public Config<int> EspressifWifiSoftapMaxConnections { get; private set; } = null!;
    public Config<int> EspressifWifiSoftapChannel { get; private set; } = null!;

    internal EspressifSoftAPConfigurationMenu() : base("SoftAP Configuration")
    {
        EspressifWifiSoftapDefaultSsid = this.Config<string>("ESPRESSIF_WIFI_SOFTAP_DEFAULT_SSID")
            .Prompt("SoftAP default SSID")
            .Default("NuttX")
            .Help("Represents the default SSID configured for the SoftAP when the device is started.");

        EspressifWifiSoftapDefaultPassword = this.Config<string>("ESPRESSIF_WIFI_SOFTAP_DEFAULT_PASSWORD")
            .Prompt("SoftAP default password")
            .Default("nuttx12345")
            .Help("Represents the default password configured for the SoftAP when the device is started.");

        EspressifWifiSoftapMaxConnections = this.Config<int>("ESPRESSIF_WIFI_SOFTAP_MAX_CONNECTIONS")
            .Prompt("SoftAP max connections")
            .Default(3)
            .Help("Maximum number of stations connected to the SoftAP.");

        EspressifWifiSoftapChannel = this.Config<int>("ESPRESSIF_WIFI_SOFTAP_CHANNEL")
            .Prompt("SoftAP channel")
            .Default(1)
            .Help("Channel number for the SoftAP.");
    }
}
