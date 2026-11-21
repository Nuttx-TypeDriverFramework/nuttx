using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Arch.RiscV.Src.Esp32c3Legacy;

internal sealed class Esp32c3LegacyMenu : Menu
{
    public enum Esp32C3ChipSelection { Esp32c3x, Esp32c3fx4, Esp32c3mini1, Esp32c3wroom02 }
    public enum Esp32c3CpuFreq { Value40, Value80, Value160 }
    public Choice<Esp32C3ChipSelection> SelectedEsp32C3ChipSelection { get; private set; } = null!;
    public Config<bool> Esp32c3SingleCpu { get; private set; } = null!;
    public Config<bool> Esp32c3DualCpu { get; private set; } = null!;
    public Config<bool> Esp32c3Esp32c3xxx { get; private set; } = null!;
    public Config<bool> Esp32c3Flash2m { get; private set; } = null!;
    public Config<bool> Esp32c3Flash4m { get; private set; } = null!;
    public Config<bool> Esp32c3Flash8m { get; private set; } = null!;
    public Config<bool> Esp32c3Flash16m { get; private set; } = null!;
    public Config<bool> Esp32c3EsptoolpyNoStub { get; private set; } = null!;
    public Config<bool> Esp32c3FlashDetect { get; private set; } = null!;
    public Choice<Esp32c3CpuFreq> SelectedEsp32c3CpuFreq { get; private set; } = null!;
    public Config<int> Esp32c3CpuFreqMhz { get; private set; } = null!;
    public Config<bool> Esp32c3RegionProtection { get; private set; } = null!;
    public Config<bool> Esp32c3RtTimer { get; private set; } = null!;
    public Config<bool> Esp32c3RtcHeap { get; private set; } = null!;
    public Config<bool> Esp32c3ExceptionEnableCache { get; private set; } = null!;
    public Esp32c3LegacyEsp32C3PeripheralSupportMenu Esp32C3PeripheralSupport { get; private set; } = null!;
    public Config<bool> Esp32c3WifiBtCoexist { get; private set; } = null!;
    public Esp32c3LegacyI2cConfigurationMenu I2cConfiguration { get; private set; } = null!;
    public Esp32c3LegacyTwaiDriverOptionsMenu TwaiDriverOptions { get; private set; } = null!;
    public Esp32c3LegacySpiConfigurationMenu SpiConfiguration { get; private set; } = null!;
    public Esp32c3LegacyICE40ConfigurationMenu ICE40Configuration { get; private set; } = null!;
    public Esp32c3LegacyUartConfigurationMenu UartConfiguration { get; private set; } = null!;
    public Esp32c3LegacyRealTimeTimerMenu RealTimeTimer { get; private set; } = null!;
    public Esp32c3LegacyTimerCounterConfigurationMenu TimerCounterConfiguration { get; private set; } = null!;
    public Esp32c3LegacyLedcConfigurationMenu LedcConfiguration { get; private set; } = null!;
    public Esp32c3LegacyAdcConfigurationMenu AdcConfiguration { get; private set; } = null!;
    public Esp32c3LegacyWiFiConfigurationMenu WiFiConfiguration { get; private set; } = null!;
    public Esp32c3LegacyBleConfigurationMenu BleConfiguration { get; private set; } = null!;
    public Esp32c3LegacySpiFlashConfigurationMenu SpiFlashConfiguration { get; private set; } = null!;
    public Esp32c3LegacyGdmaConfigurationMenu GdmaConfiguration { get; private set; } = null!;
    public Config<bool> Esp32c3AutoSleep { get; private set; } = null!;
    public Config<bool> Esp32c3Tickless { get; private set; } = null!;
    public Config<bool> Esp32c3HaveOtaPartition { get; private set; } = null!;
    public Esp32c3LegacyBootloaderAndImageConfigurationMenu BootloaderAndImageConfiguration { get; private set; } = null!;
    public Esp32c3LegacyBrownoutDetectConfigurationMenu BrownoutDetectConfiguration { get; private set; } = null!;

    internal Esp32c3LegacyMenu()
    {
        if (Symbols.ArchChipEsp32c3Legacy.Value)
        {
            this.Comment("ESP32-C3 Configuration Options");

            SelectedEsp32C3ChipSelection = this.Choice<Esp32C3ChipSelection>(choice =>
            {
                choice.Prompt("ESP32-C3 Chip Selection");
                choice.Default(Esp32C3ChipSelection.Esp32c3wroom02);

                choice.Option(Esp32C3ChipSelection.Esp32c3x, "ARCH_CHIP_ESP32C3X", "ESP32-C3")
                    .Help("ESP32-C3 chip with a single RISC-V IMC core, no embedded Flash memory");
                if (choice.Is(Esp32C3ChipSelection.Esp32c3x))
                {
                    Symbols.Esp32c3Esp32c3xxx.Value = true;
                }

                choice.Option(Esp32C3ChipSelection.Esp32c3fx4, "ARCH_CHIP_ESP32C3FX4", "ESP32-C3Fx4")
                    .Help("ESP32-C3 chip with a single RISC-V IMC core, 4 MB of in-package Flash memory");
                if (choice.Is(Esp32C3ChipSelection.Esp32c3fx4))
                {
                    Symbols.Esp32c3Esp32c3xxx.Value = true;
                    Symbols.Esp32c3Flash4M.Value = true;
                }

                choice.Option(Esp32C3ChipSelection.Esp32c3mini1, "ARCH_CHIP_ESP32C3MINI1", "ESP32-C3-MINI-1")
                    .Help("Generic module with an embedded ESP32-C3Fx4 chip");
                if (choice.Is(Esp32C3ChipSelection.Esp32c3mini1))
                {
                    Symbols.Esp32c3Esp32c3xxx.Value = true;
                    Symbols.Esp32c3Flash4M.Value = true;
                }

                choice.Option(Esp32C3ChipSelection.Esp32c3wroom02, "ARCH_CHIP_ESP32C3WROOM02", "ESP32-C3-WROOM-02")
                    .Help("Generic module with an embedded ESP32-C3 chip, 4 MB of Flash memory");
                if (choice.Is(Esp32C3ChipSelection.Esp32c3wroom02))
                {
                    Symbols.Esp32c3Esp32c3xxx.Value = true;
                    Symbols.Esp32c3Flash4M.Value = true;
                }
            });

            Esp32c3SingleCpu = this.Config<bool>("ESP32C3_SINGLE_CPU")
                .Default(false);

            Esp32c3DualCpu = this.Config<bool>("ESP32C3_DUAL_CPU")
                .Default(false);

            Esp32c3Esp32c3xxx = this.Config<bool>("ESP32C3_ESP32C3XXX")
                .Default(false);
            if (Symbols.Esp32c3Esp32c3xxx.Value)
            {
                Symbols.Esp32c3SingleCpu.Value = true;
                Symbols.ArchHaveI2creset.Value = true;
            }

            Esp32c3Flash2m = this.Config<bool>("ESP32C3_FLASH_2M")
                .Default(false);

            Esp32c3Flash4m = this.Config<bool>("ESP32C3_FLASH_4M")
                .Default(false);

            Esp32c3Flash8m = this.Config<bool>("ESP32C3_FLASH_8M")
                .Default(false);

            Esp32c3Flash16m = this.Config<bool>("ESP32C3_FLASH_16M")
                .Default(false);

            Esp32c3EsptoolpyNoStub = this.Config<bool>("ESP32C3_ESPTOOLPY_NO_STUB")
                .Prompt("Disable download stub")
                .Default(false)
                .Help("The flasher tool sends a precompiled download stub first by default.\nThat stub allows things like compressed downloads and more.\nUsually you should not need to disable that feature.\nIt is only required to be disabled in certain scenarios when either\nSecure Boot V2 or Flash Encryption is enabled.");

            Esp32c3FlashDetect = this.Config<bool>("ESP32C3_FLASH_DETECT")
                .Prompt("Auto-detect FLASH size")
                .Default(false)
                .Help("Auto detect flash size when flashing.");

            SelectedEsp32c3CpuFreq = this.Choice<Esp32c3CpuFreq>("ESP32C3_CPU_FREQ", choice =>
            {
                choice.Prompt("CPU frequency");
                choice.Default(Esp32c3CpuFreq.Value160);
                choice.Help("CPU frequency to be set on application startup.");

                choice.Option(Esp32c3CpuFreq.Value40, "ESP32C3_CPU_FREQ_40", "40 MHz")
                    .Help("Set the CPU to 40 MHz. This frequency is obtained from the XTAL.");

                choice.Option(Esp32c3CpuFreq.Value80, "ESP32C3_CPU_FREQ_80", "80 MHz")
                    .Help("Set the CPU to 80 MHz. This frequency is obtained from the 480 MHz PLL.");

                choice.Option(Esp32c3CpuFreq.Value160, "ESP32C3_CPU_FREQ_160", "160 MHz")
                    .Help("Set the CPU to 160 MHz. This frequency is obtained from the 480 MHz PLL.");
            });

            Esp32c3CpuFreqMhz = this.Config<int>("ESP32C3_CPU_FREQ_MHZ")
                .Default(40, when: () => SelectedEsp32c3CpuFreq.Is(Esp32c3CpuFreq.Value40))
                .Default(80, when: () => SelectedEsp32c3CpuFreq.Is(Esp32c3CpuFreq.Value80))
                .Default(160, when: () => SelectedEsp32c3CpuFreq.Is(Esp32c3CpuFreq.Value160));

            Esp32c3RegionProtection = this.Config<bool>("ESP32C3_REGION_PROTECTION")
                .Prompt("Enable region protection")
                .Default(true)
                .Help("Configure the MPU to disable access to invalid memory regions.");
            if (Symbols.Esp32c3RegionProtection.Value)
            {
                Symbols.ArchUseMpu.Value = true;
            }

            Esp32c3RtTimer = this.Config<bool>("ESP32C3_RT_TIMER")
                .Prompt("Real-time Timer")
                .Default(false)
                .Help("Real-time Timer is relying upon the Systimer 1.");
            if (Symbols.Esp32c3RtTimer.Value)
            {
                Symbols.Esp32c3Timer.Value = true;
            }

            Esp32c3RtcHeap = this.Config<bool>("ESP32C3_RTC_HEAP")
                .Prompt("Use the RTC memory as a separate heap")
                .Default(false);
            if (Symbols.Esp32c3RtcHeap.Value)
            {
                Symbols.ArchHaveExtraHeaps.Value = true;
            }

            if (Symbols.Esp32c3Spiflash.Value)
            {
                Esp32c3ExceptionEnableCache = this.Config<bool>("ESP32C3_EXCEPTION_ENABLE_CACHE")
                    .Default(true)
                    .Help("When exception triggers, panic function enables SPI Flash cache to\nlet functions be able to call functions which locate in SPI Flash.");
            }

            Esp32C3PeripheralSupport = this.Add(new Esp32c3LegacyEsp32C3PeripheralSupportMenu());

            if (Symbols.Esp32c3Wifi.Value && Symbols.Esp32c3Ble.Value)
            {
                Esp32c3WifiBtCoexist = this.Config<bool>("ESP32C3_WIFI_BT_COEXIST", isMenu: true)
                    .Prompt("Wi-Fi and BT coexist")
                    .Default(false);
            }

            if (Symbols.Esp32c3I2c.Value)
            {
                I2cConfiguration = this.Add(new Esp32c3LegacyI2cConfigurationMenu());
            }

            if (Symbols.Esp32c3Twai.Value)
            {
                TwaiDriverOptions = this.Add(new Esp32c3LegacyTwaiDriverOptionsMenu());
            }

            if (Symbols.Esp32c3Spi.Value)
            {
                SpiConfiguration = this.Add(new Esp32c3LegacySpiConfigurationMenu());
            }

            if (Symbols.SpiIce40.Value)
            {
                ICE40Configuration = this.Add(new Esp32c3LegacyICE40ConfigurationMenu());
            }

            if (Symbols.Esp32c3Uart.Value)
            {
                UartConfiguration = this.Add(new Esp32c3LegacyUartConfigurationMenu());
            }

            if (Esp32c3RtTimer.Value)
            {
                RealTimeTimer = this.Add(new Esp32c3LegacyRealTimeTimerMenu());
            }

            if (Symbols.Esp32c3Timer.Value)
            {
                TimerCounterConfiguration = this.Add(new Esp32c3LegacyTimerCounterConfigurationMenu());
            }

            if (Symbols.Esp32c3Ledc.Value)
            {
                LedcConfiguration = this.Add(new Esp32c3LegacyLedcConfigurationMenu());
            }

            if (Symbols.Esp32c3Adc.Value)
            {
                AdcConfiguration = this.Add(new Esp32c3LegacyAdcConfigurationMenu());
            }

            if (Symbols.Esp32c3Wifi.Value)
            {
                WiFiConfiguration = this.Add(new Esp32c3LegacyWiFiConfigurationMenu());
            }

            if (Symbols.Esp32c3Ble.Value)
            {
                BleConfiguration = this.Add(new Esp32c3LegacyBleConfigurationMenu());
            }

            SpiFlashConfiguration = this.Add(new Esp32c3LegacySpiFlashConfigurationMenu());

            if (Symbols.Esp32c3Dma.Value)
            {
                GdmaConfiguration = this.Add(new Esp32c3LegacyGdmaConfigurationMenu());
            }

            Esp32c3AutoSleep = this.Config<bool>("ESP32C3_AUTO_SLEEP")
                .Prompt("Auto-sleep")
                .Default(false)
                .Help("Enable ESP32-C3 Auto-sleep");
            if (Symbols.Esp32c3AutoSleep.Value)
            {
                Symbols.Pm.Value = true;
                Symbols.Esp32c3RtTimer.Value = true;
                Symbols.Esp32c3Tickless.Value = true;
            }

            Esp32c3Tickless = this.Config<bool>("ESP32C3_TICKLESS")
                .Prompt("Enable ESP32-C3 tickless OS")
                .Default(false);
            if (Symbols.Esp32c3Tickless.Value)
            {
                Symbols.ArchHaveTickless.Value = true;
                Symbols.SchedTickless.Value = true;
            }

            Esp32c3HaveOtaPartition = this.Config<bool>("ESP32C3_HAVE_OTA_PARTITION")
                .Default(false);

            BootloaderAndImageConfiguration = this.Add(new Esp32c3LegacyBootloaderAndImageConfigurationMenu());

            if (Symbols.Esp32c3BrownoutDet.Value)
            {
                BrownoutDetectConfiguration = this.Add(new Esp32c3LegacyBrownoutDetectConfigurationMenu());
            }
        }
    }
}

internal sealed class Esp32c3LegacyEsp32C3PeripheralSupportMenu : Menu
{
    public Config<bool> Esp32c3Adc { get; private set; } = null!;
    public Config<bool> Esp32c3Uart { get; private set; } = null!;
    public Config<bool> Esp32c3I2c { get; private set; } = null!;
    public Config<bool> Esp32c3Twai { get; private set; } = null!;
    public Config<bool> Esp32c3Timer { get; private set; } = null!;
    public Config<bool> Esp32c3Wdt { get; private set; } = null!;
    public Config<bool> Esp32c3Efuse { get; private set; } = null!;
    public Config<bool> Esp32c3Spi { get; private set; } = null!;
    public Config<bool> Esp32c3Ledc { get; private set; } = null!;
    public Config<bool> Esp32c3GpioIrq { get; private set; } = null!;
    public Config<bool> Esp32c3RtcioIrq { get; private set; } = null!;
    public Config<bool> Esp32c3Uart0 { get; private set; } = null!;
    public Config<bool> Esp32c3Uart1 { get; private set; } = null!;
    public Config<bool> Esp32c3Usbserial { get; private set; } = null!;
    public Config<bool> Esp32c3I2c0 { get; private set; } = null!;
    public Config<bool> Esp32c3Twai0 { get; private set; } = null!;
    public Config<bool> Esp32c3Rng { get; private set; } = null!;
    public Config<bool> Esp32c3Timer0 { get; private set; } = null!;
    public Config<bool> Esp32c3Timer1 { get; private set; } = null!;
    public Config<bool> Esp32c3Spiflash { get; private set; } = null!;
    public Config<bool> Esp32c3Spi2 { get; private set; } = null!;
    public Config<bool> Esp32c3Dma { get; private set; } = null!;
    public Config<bool> Esp32c3Mwdt0 { get; private set; } = null!;
    public Config<bool> Esp32c3Mwdt1 { get; private set; } = null!;
    public Config<bool> Esp32c3Rwdt { get; private set; } = null!;
    public Config<bool> Esp32c3Adc1 { get; private set; } = null!;
    public Config<bool> Esp32c3Wireless { get; private set; } = null!;
    public Config<bool> Esp32c3AesAccelerator { get; private set; } = null!;
    public Config<bool> Esp32c3ShaAccelerator { get; private set; } = null!;
    public Config<bool> Esp32c3BignumAccelerator { get; private set; } = null!;
    public Config<bool> Esp32c3RsaAccelerator { get; private set; } = null!;
    public Config<bool> Esp32c3Wifi { get; private set; } = null!;
    public Config<bool> Esp32c3Ble { get; private set; } = null!;
    public Config<bool> Esp32c3BrownoutDet { get; private set; } = null!;

    internal Esp32c3LegacyEsp32C3PeripheralSupportMenu() : base("ESP32-C3 Peripheral Support")
    {
        Esp32c3Adc = this.Config<bool>("ESP32C3_ADC")
            .Default(false);
        if (Symbols.Esp32c3Adc.Value)
        {
            Symbols.Analog.Value = true;
            Symbols.Adc.Value = true;
        }

        Esp32c3Uart = this.Config<bool>("ESP32C3_UART")
            .Default(false);

        Esp32c3I2c = this.Config<bool>("ESP32C3_I2C")
            .Default(false);

        Esp32c3Twai = this.Config<bool>("ESP32C3_TWAI")
            .Default(false);
        if (Symbols.Esp32c3Twai.Value)
        {
            Symbols.Can.Value = true;
        }

        Esp32c3Timer = this.Config<bool>("ESP32C3_TIMER")
            .Default(false);

        Esp32c3Wdt = this.Config<bool>("ESP32C3_WDT")
            .Default(false);

        Esp32c3Efuse = this.Config<bool>("ESP32C3_EFUSE")
            .Prompt("EFUSE support")
            .Default(false)
            .Help("Enable ESP32-C3 efuse support.");

        Esp32c3Spi = this.Config<bool>("ESP32C3_SPI")
            .Default(false);

        Esp32c3Ledc = this.Config<bool>("ESP32C3_LEDC")
            .Prompt("LEDC (PWM)")
            .Default(false);
        if (Symbols.Esp32c3Ledc.Value)
        {
            Symbols.Pwm.Value = true;
        }

        Esp32c3GpioIrq = this.Config<bool>("ESP32C3_GPIO_IRQ")
            .Prompt("GPIO pin interrupts")
            .Default(false)
            .Help("Enable support for interrupting GPIO pins");

        Esp32c3RtcioIrq = this.Config<bool>("ESP32C3_RTCIO_IRQ")
            .Prompt("RTC IO interrupts")
            .Default(false)
            .Help("Enable support for RTC peripherals interrupts.");

        Esp32c3Uart0 = this.Config<bool>("ESP32C3_UART0")
            .Prompt("UART0")
            .Default(true);
        if (Symbols.Esp32c3Uart0.Value)
        {
            Symbols.Esp32c3Uart.Value = true;
            Symbols.Uart0Serialdriver.Value = true;
            Symbols.ArchHaveSerialTermios.Value = true;
        }

        Esp32c3Uart1 = this.Config<bool>("ESP32C3_UART1")
            .Prompt("UART1")
            .Default(false);
        if (Symbols.Esp32c3Uart1.Value)
        {
            Symbols.Esp32c3Uart.Value = true;
            Symbols.Uart1Serialdriver.Value = true;
            Symbols.ArchHaveSerialTermios.Value = true;
        }

        Esp32c3Usbserial = this.Config<bool>("ESP32C3_USBSERIAL")
            .Prompt("USB-Serial Driver")
            .Default(false);
        if (Symbols.Esp32c3Usbserial.Value)
        {
            Symbols.OtherUartSerialdriver.Value = true;
            Symbols.ArchHaveSerialTermios.Value = true;
        }

        Esp32c3I2c0 = this.Config<bool>("ESP32C3_I2C0")
            .Prompt("I2C 0")
            .Default(false);
        if (Symbols.Esp32c3I2c0.Value)
        {
            Symbols.Esp32c3I2c.Value = true;
        }

        Esp32c3Twai0 = this.Config<bool>("ESP32C3_TWAI0")
            .Prompt("TWAI (CAN) 0")
            .Default(false);
        if (Symbols.Esp32c3Twai0.Value)
        {
            Symbols.Esp32c3Twai.Value = true;
        }

        Esp32c3Rng = this.Config<bool>("ESP32C3_RNG")
            .Prompt("Random Number Generator (RNG)")
            .Default(false)
            .Help("ESP32-C3 supports an RNG that passed on Dieharder test suite.");
        if (Symbols.Esp32c3Rng.Value)
        {
            Symbols.ArchHaveRng.Value = true;
        }

        Esp32c3Timer0 = this.Config<bool>("ESP32C3_TIMER0")
            .Prompt("54-bit Timer 0 (Group 0 Timer 0)")
            .Default(false)
            .Help("Enables Timer 0");
        if (Symbols.Esp32c3Timer0.Value)
        {
            Symbols.Esp32c3Timer.Value = true;
        }

        Esp32c3Timer1 = this.Config<bool>("ESP32C3_TIMER1")
            .Prompt("54-bit Timer 0 (Group 1 Timer 0)")
            .Default(false)
            .Help("Enables Timer 1");
        if (Symbols.Esp32c3Timer1.Value)
        {
            Symbols.Esp32c3Timer.Value = true;
        }

        Esp32c3Spiflash = this.Config<bool>("ESP32C3_SPIFLASH")
            .Prompt("SPI Flash")
            .Default(false);

        Esp32c3Spi2 = this.Config<bool>("ESP32C3_SPI2")
            .Prompt("SPI 2")
            .Default(false);
        if (Symbols.Esp32c3Spi2.Value)
        {
            Symbols.Esp32c3Spi.Value = true;
            Symbols.Spi.Value = true;
        }

        Esp32c3Dma = this.Config<bool>("ESP32C3_DMA")
            .Prompt("General DMA (GDMA)")
            .Default(false);
        if (Symbols.Esp32c3Dma.Value)
        {
            Symbols.ArchDma.Value = true;
        }

        Esp32c3Mwdt0 = this.Config<bool>("ESP32C3_MWDT0")
            .Prompt("Main System Watchdog Timer (Group 0)")
            .Default(false)
            .Help("Includes MWDT0. This watchdog timer is part of the Group 0\ntimer submodule.");
        if (Symbols.Esp32c3Mwdt0.Value)
        {
            Symbols.Esp32c3Wdt.Value = true;
        }

        Esp32c3Mwdt1 = this.Config<bool>("ESP32C3_MWDT1")
            .Prompt("Main System Watchdog Timer (Group 1)")
            .Default(false)
            .Help("Includes MWDT1. This watchdog timer is part of the Group 0\ntimer submodule.");
        if (Symbols.Esp32c3Mwdt1.Value)
        {
            Symbols.Esp32c3Wdt.Value = true;
        }

        Esp32c3Rwdt = this.Config<bool>("ESP32C3_RWDT")
            .Prompt("RTC Watchdog Timer")
            .Default(false)
            .Help("Includes RWDT. This watchdog timer is from the RTC module.\nWhen it is selected, if the developer sets it to reset on expiration\nit will reset Main System and the RTC module. If you don't want\nto have the RTC module reset, please, use the Timers' Module WDTs.\nThey will only reset Main System.");
        if (Symbols.Esp32c3Rwdt.Value)
        {
            Symbols.Esp32c3Wdt.Value = true;
            Symbols.Esp32c3RtcioIrq.Value = true;
        }

        Esp32c3Adc1 = this.Config<bool>("ESP32C3_ADC1")
            .Prompt("ADC1")
            .Default(false);
        if (Symbols.Esp32c3Adc1.Value)
        {
            Symbols.Esp32c3Adc.Value = true;
        }

        Esp32c3Wireless = this.Config<bool>("ESP32C3_WIRELESS")
            .Default(false)
            .Help("Enable Wireless support");
        if (Symbols.Esp32c3Wireless.Value)
        {
            Symbols.Net.Value = true;
            Symbols.ArchPhyInterrupt.Value = true;
            Symbols.Esp32c3RtTimer.Value = true;
        }

        Esp32c3AesAccelerator = this.Config<bool>("ESP32C3_AES_ACCELERATOR")
            .Prompt("AES Accelerator")
            .Default(false);

        Esp32c3ShaAccelerator = this.Config<bool>("ESP32C3_SHA_ACCELERATOR")
            .Prompt("SHA Accelerator")
            .Default(false)
            .Help("Enable ESP32-C3 SHA accelerator support.");

        Esp32c3BignumAccelerator = this.Config<bool>("ESP32C3_BIGNUM_ACCELERATOR")
            .Prompt("BIGNUM Accelerator")
            .Default(false)
            .Help("Enable ESP32-C3 BIGNUM accelerator support.");

        Esp32c3RsaAccelerator = this.Config<bool>("ESP32C3_RSA_ACCELERATOR")
            .Prompt("RSA Accelerator")
            .Default(false)
            .Help("Enable ESP32-C3 RSA accelerator support.");

        Esp32c3Wifi = this.Config<bool>("ESP32C3_WIFI")
            .Prompt("Wi-Fi")
            .Default(false)
            .Help("Enable Wi-Fi support");
        if (Symbols.Esp32c3Wifi.Value)
        {
            Symbols.Esp32c3Wireless.Value = true;
        }

        Esp32c3Ble = this.Config<bool>("ESP32C3_BLE")
            .Prompt("BLE")
            .Default(false)
            .Help("Enable BLE support");
        if (Symbols.Esp32c3Ble.Value)
        {
            Symbols.Esp32c3Wireless.Value = true;
        }

        Esp32c3BrownoutDet = this.Config<bool>("ESP32C3_BROWNOUT_DET")
            .Prompt("Brownout Detect")
            .Default(true)
            .Help("The ESP32-C3 has a built-in brownout detector which can detect if the voltage is lower than\na specific value. If this happens, it will reset the chip in order to prevent unintended\nbehaviour.");
    }
}

internal sealed class Esp32c3LegacyI2cConfigurationMenu : Menu
{
    public Config<int> Esp32c3I2c0Sclpin { get; private set; } = null!;
    public Config<int> Esp32c3I2c0Sdapin { get; private set; } = null!;
    public Config<int> Esp32c3I2ctimeosec { get; private set; } = null!;
    public Config<int> Esp32c3I2ctimeoms { get; private set; } = null!;

    internal Esp32c3LegacyI2cConfigurationMenu() : base("I2C Configuration")
    {
        if (Symbols.Esp32c3I2c0.Value)
        {
            Esp32c3I2c0Sclpin = this.Config<int>("ESP32C3_I2C0_SCLPIN")
                .Prompt("I2C0 SCL Pin")
                .Default(6)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("21"));

            Esp32c3I2c0Sdapin = this.Config<int>("ESP32C3_I2C0_SDAPIN")
                .Prompt("I2C0 SDA Pin")
                .Default(5)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("21"));
        }

        Esp32c3I2ctimeosec = this.Config<int>("ESP32C3_I2CTIMEOSEC")
            .Prompt("Timeout seconds")
            .Default(0);

        Esp32c3I2ctimeoms = this.Config<int>("ESP32C3_I2CTIMEOMS")
            .Prompt("Timeout milliseconds")
            .Default(500);
    }
}

internal sealed class Esp32c3LegacyTwaiDriverOptionsMenu : Menu
{
    public Config<int> Esp32c3Twai0Txpin { get; private set; } = null!;
    public Config<int> Esp32c3Twai0Rxpin { get; private set; } = null!;
    public Config<int> Esp32c3Twai0Bitrate { get; private set; } = null!;
    public Config<int> Esp32c3Twai0Samplep { get; private set; } = null!;
    public Config<int> Esp32c3Twai0Sjw { get; private set; } = null!;
    public Config<bool> Esp32c3Twai0Sam { get; private set; } = null!;
    public Config<bool> Esp32c3TwaiRegdebug { get; private set; } = null!;

    internal Esp32c3LegacyTwaiDriverOptionsMenu() : base("TWAI driver options")
    {
        if (Symbols.Esp32c3Twai0.Value)
        {
            Esp32c3Twai0Txpin = this.Config<int>("ESP32C3_TWAI0_TXPIN")
                .Prompt("TWAI0 TX Pin")
                .Default(2);

            Esp32c3Twai0Rxpin = this.Config<int>("ESP32C3_TWAI0_RXPIN")
                .Prompt("TWAI0 RX Pin")
                .Default(3);

            Esp32c3Twai0Bitrate = this.Config<int>("ESP32C3_TWAI0_BITRATE")
                .Prompt("TWAI0 bitrate")
                .Default(1000000)
                .Help("TWAI0 bit rate.  Required if ESP32C3_TWAI0 is defined.");

            Esp32c3Twai0Samplep = this.Config<int>("ESP32C3_TWAI0_SAMPLEP")
                .Prompt("TWAI0 sample point")
                .Default(80)
                .Help("TWAI0 sample point location as a percent value.  Required\nif ESP32C3_TWAI0 is defined.");

            Esp32c3Twai0Sjw = this.Config<int>("ESP32C3_TWAI0_SJW")
                .Prompt("TWAI0 synchronization jump width")
                .Default(3)
                .Help("SJW limits the number of Time Quanta corrections during bit\nResynchronization. Default: 3");

            Esp32c3Twai0Sam = this.Config<bool>("ESP32C3_TWAI0_SAM")
                .Prompt("TWAI0 sampling")
                .Default(false)
                .Help("The bus is sampled 3 times (recommended for low to medium speed buses\nto spikes on the bus-line).");
        }

        if (Symbols.DebugCanInfo.Value)
        {
            Esp32c3TwaiRegdebug = this.Config<bool>("ESP32C3_TWAI_REGDEBUG")
                .Prompt("TWAI register level debug")
                .Default(false)
                .Help("Output detailed register-level TWAI debug information. Requires also\nCONFIG_DEBUG_CAN_INFO.");
        }
    }
}

internal sealed class Esp32c3LegacySpiConfigurationMenu : Menu
{
    public Config<bool> Esp32c3SpiSwcs { get; private set; } = null!;
    public Config<bool> Esp32c3SpiUdcs { get; private set; } = null!;
    public Config<bool> Esp32c3Spi2Slave { get; private set; } = null!;
    public Config<bool> Esp32c3Spi2Dma { get; private set; } = null!;
    public Config<int> Esp32c3Spi2DmadescNum { get; private set; } = null!;
    public Config<int> Esp32c3Spi2Dmathreshold { get; private set; } = null!;
    public Config<int> Esp32c3Spi2SlaveBufsize { get; private set; } = null!;
    public Config<int> Esp32c3Spi2Cspin { get; private set; } = null!;
    public Config<int> Esp32c3Spi2Clkpin { get; private set; } = null!;
    public Config<int> Esp32c3Spi2Mosipin { get; private set; } = null!;
    public Config<int> Esp32c3Spi2Misopin { get; private set; } = null!;

    internal Esp32c3LegacySpiConfigurationMenu() : base("SPI configuration")
    {
        Esp32c3SpiSwcs = this.Config<bool>("ESP32C3_SPI_SWCS")
            .Prompt("SPI software CS")
            .Default(false)
            .Help("Use SPI software CS.");

        if (Esp32c3SpiSwcs.Value)
        {
            Esp32c3SpiUdcs = this.Config<bool>("ESP32C3_SPI_UDCS")
                .Prompt("User defined CS")
                .Default(false)
                .Help("Use user-defined CS.");
        }

        if (Symbols.Esp32c3Spi2.Value)
        {
            if (Symbols.SpiSlave.Value)
            {
                Esp32c3Spi2Slave = this.Config<bool>("ESP32C3_SPI2_SLAVE")
                    .Prompt("SPI2 Slave mode")
                    .Default(false)
                    .Help("Configure SPI2 to operate in Slave mode.");
                if (Symbols.Esp32c3Spi2Slave.Value)
                {
                    Symbols.Esp32c3GpioIrq.Value = true;
                }
            }

            if (Symbols.Esp32c3Dma.Value)
            {
                Esp32c3Spi2Dma = this.Config<bool>("ESP32C3_SPI2_DMA")
                    .Prompt("SPI2 use GDMA")
                    .Default(false)
                    .Help("Enable support for transfers using the GDMA engine.");
            }

            if (Esp32c3Spi2Dma.Value)
            {
                Esp32c3Spi2DmadescNum = this.Config<int>("ESP32C3_SPI2_DMADESC_NUM")
                    .Prompt("SPI2 Master GDMA maximum number of descriptors")
                    .Default(2)
                    .Help("Configure the maximum number of out-link/in-link descriptors to\nbe chained for a GDMA transfer.");
            }

            if (Esp32c3Spi2Dma.Value)
            {
                Esp32c3Spi2Dmathreshold = this.Config<int>("ESP32C3_SPI2_DMATHRESHOLD")
                    .Prompt("SPI2 Master GDMA threshold")
                    .Default(64)
                    .Help("When SPI GDMA is enabled, GDMA transfers whose size are below the\ndefined threshold will be performed by polling logic.");
            }

            if (Esp32c3Spi2Slave.Value)
            {
                Esp32c3Spi2SlaveBufsize = this.Config<int>("ESP32C3_SPI2_SLAVE_BUFSIZE")
                    .Prompt("SPI2 Slave buffer size")
                    .Default(2048)
                    .Help("Configure the size of SPI2 Slave controller's internal buffers.");
            }

            Esp32c3Spi2Cspin = this.Config<int>("ESP32C3_SPI2_CSPIN")
                .Prompt("SPI2 CS Pin")
                .Default(10)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("21"));

            Esp32c3Spi2Clkpin = this.Config<int>("ESP32C3_SPI2_CLKPIN")
                .Prompt("SPI2 CLK Pin")
                .Default(6)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("21"));

            Esp32c3Spi2Mosipin = this.Config<int>("ESP32C3_SPI2_MOSIPIN")
                .Prompt("SPI2 MOSI Pin")
                .Default(7)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("21"));

            Esp32c3Spi2Misopin = this.Config<int>("ESP32C3_SPI2_MISOPIN")
                .Prompt("SPI2 MISO Pin")
                .Default(2)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("21"));
        }
    }
}

internal sealed class Esp32c3LegacyICE40ConfigurationMenu : Menu
{
    public Config<int> Esp32c3Ice40Cspin { get; private set; } = null!;
    public Config<int> Esp32c3Ice40Cdonepin { get; private set; } = null!;
    public Config<int> Esp32c3Ice40Crstpin { get; private set; } = null!;
    public Config<int> Esp32c3Ice40SpiPort { get; private set; } = null!;

    internal Esp32c3LegacyICE40ConfigurationMenu() : base("iCE40 Configuration")
    {
        Esp32c3Ice40Cspin = this.Config<int>("ESP32C3_ICE40_CSPIN")
            .Prompt("iCE40 CS Pin")
            .Default(6)
            .Range(static () => RuleValue.From("0"), static () => RuleValue.From("21"));

        Esp32c3Ice40Cdonepin = this.Config<int>("ESP32C3_ICE40_CDONEPIN")
            .Prompt("iCE40 CDONE Pin")
            .Default(0)
            .Range(static () => RuleValue.From("0"), static () => RuleValue.From("21"));

        Esp32c3Ice40Crstpin = this.Config<int>("ESP32C3_ICE40_CRSTPIN")
            .Prompt("iCE40 CRST Pin")
            .Default(1)
            .Range(static () => RuleValue.From("0"), static () => RuleValue.From("21"));

        Esp32c3Ice40SpiPort = this.Config<int>("ESP32C3_ICE40_SPI_PORT")
            .Prompt("iCE40 SPI port number")
            .Default(2)
            .Range(static () => RuleValue.From("0"), static () => RuleValue.From("5"));
    }
}

internal sealed class Esp32c3LegacyUartConfigurationMenu : Menu
{
    public Config<int> Esp32c3Uart0Txpin { get; private set; } = null!;
    public Config<int> Esp32c3Uart0Rxpin { get; private set; } = null!;
    public Config<int> Esp32c3Uart0Rtspin { get; private set; } = null!;
    public Config<int> Esp32c3Uart0Ctspin { get; private set; } = null!;
    public Config<int> Esp32c3Uart1Txpin { get; private set; } = null!;
    public Config<int> Esp32c3Uart1Rxpin { get; private set; } = null!;
    public Config<int> Esp32c3Uart1Rtspin { get; private set; } = null!;
    public Config<int> Esp32c3Uart1Ctspin { get; private set; } = null!;

    internal Esp32c3LegacyUartConfigurationMenu() : base("UART configuration")
    {
        if (Symbols.Esp32c3Uart0.Value)
        {
            Esp32c3Uart0Txpin = this.Config<int>("ESP32C3_UART0_TXPIN")
                .Prompt("UART0 TX Pin")
                .Default(21);

            Esp32c3Uart0Rxpin = this.Config<int>("ESP32C3_UART0_RXPIN")
                .Prompt("UART0 RX Pin")
                .Default(20);

            if (Symbols.SerialIflowcontrol.Value)
            {
                Esp32c3Uart0Rtspin = this.Config<int>("ESP32C3_UART0_RTSPIN")
                    .Prompt("UART0 RTS Pin")
                    .Default(16)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("21"));
            }

            if (Symbols.SerialOflowcontrol.Value)
            {
                Esp32c3Uart0Ctspin = this.Config<int>("ESP32C3_UART0_CTSPIN")
                    .Prompt("UART0 CTS Pin")
                    .Default(15)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("21"));
            }
        }

        if (Symbols.Esp32c3Uart1.Value)
        {
            Esp32c3Uart1Txpin = this.Config<int>("ESP32C3_UART1_TXPIN")
                .Prompt("UART1 TX Pin")
                .Default(8);

            Esp32c3Uart1Rxpin = this.Config<int>("ESP32C3_UART1_RXPIN")
                .Prompt("UART1 RX Pin")
                .Default(9);

            if (Symbols.SerialIflowcontrol.Value)
            {
                Esp32c3Uart1Rtspin = this.Config<int>("ESP32C3_UART1_RTSPIN")
                    .Prompt("UART1 RTS Pin")
                    .Default(1)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("21"));
            }

            if (Symbols.SerialOflowcontrol.Value)
            {
                Esp32c3Uart1Ctspin = this.Config<int>("ESP32C3_UART1_CTSPIN")
                    .Prompt("UART1 CTS Pin")
                    .Default(2)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("21"));
            }
        }
    }
}

internal sealed class Esp32c3LegacyRealTimeTimerMenu : Menu
{
    public Config<string> Esp32c3RtTimerTaskName { get; private set; } = null!;
    public Config<int> Esp32c3RtTimerTaskPriority { get; private set; } = null!;
    public Config<int> Esp32c3RtTimerTaskStackSize { get; private set; } = null!;

    internal Esp32c3LegacyRealTimeTimerMenu() : base("Real-Time Timer")
    {
        Esp32c3RtTimerTaskName = this.Config<string>("ESP32C3_RT_TIMER_TASK_NAME")
            .Prompt("Timer task name")
            .Default("rt_timer");

        Esp32c3RtTimerTaskPriority = this.Config<int>("ESP32C3_RT_TIMER_TASK_PRIORITY")
            .Prompt("Timer task priority")
            .Default(223)
            .Help("Priority level of the RT Timer task.\nMust be lower than the SCHED_HPWORKPRIORITY.");

        Esp32c3RtTimerTaskStackSize = this.Config<int>("ESP32C3_RT_TIMER_TASK_STACK_SIZE")
            .Prompt("Timer task stack size")
            .Default(2048);
    }
}

internal sealed class Esp32c3LegacyTimerCounterConfigurationMenu : Menu
{
    public Config<bool> Esp32c3Oneshot { get; private set; } = null!;
    public Config<bool> Esp32c3Freerun { get; private set; } = null!;

    internal Esp32c3LegacyTimerCounterConfigurationMenu() : base("Timer/counter Configuration")
    {
        Esp32c3Oneshot = this.Config<bool>("ESP32C3_ONESHOT")
            .Prompt("One-shot wrapper")
            .Default(false)
            .Help("Enable a wrapper around the low level timer/counter functions to\nsupport one-shot timer.");

        Esp32c3Freerun = this.Config<bool>("ESP32C3_FREERUN")
            .Prompt("TIM free-running wrapper")
            .Default(false)
            .Help("Enable a wrapper around the low level timer/counter functions to\nsupport a free-running timer.");
    }
}

internal sealed class Esp32c3LegacyLedcConfigurationMenu : Menu
{
    public Config<bool> Esp32c3LedcTim0 { get; private set; } = null!;
    public Config<int> Esp32c3LedcTim0Channels { get; private set; } = null!;
    public Config<bool> Esp32c3LedcTim1 { get; private set; } = null!;
    public Config<int> Esp32c3LedcTim1Channels { get; private set; } = null!;
    public Config<bool> Esp32c3LedcTim2 { get; private set; } = null!;
    public Config<int> Esp32c3LedcTim2Channels { get; private set; } = null!;
    public Config<int> Esp32c3LedcChannel0Pin { get; private set; } = null!;
    public Config<int> Esp32c3LedcChannel1Pin { get; private set; } = null!;
    public Config<int> Esp32c3LedcChannel2Pin { get; private set; } = null!;
    public Config<int> Esp32c3LedcChannel3Pin { get; private set; } = null!;
    public Config<int> Esp32c3LedcChannel4Pin { get; private set; } = null!;
    public Config<int> Esp32c3LedcChannel5Pin { get; private set; } = null!;

    internal Esp32c3LegacyLedcConfigurationMenu() : base("LEDC configuration")
    {
        Esp32c3LedcTim0 = this.Config<bool>("ESP32C3_LEDC_TIM0", isMenu: true)
            .Prompt("Timer 0")
            .Default(false);

        if (Esp32c3LedcTim0.Value)
        {
            Esp32c3LedcTim0Channels = this.Config<int>("ESP32C3_LEDC_TIM0_CHANNELS")
                .Prompt("Number of Timer 0 channels")
                .Default(2);
        }

        Esp32c3LedcTim1 = this.Config<bool>("ESP32C3_LEDC_TIM1", isMenu: true)
            .Prompt("Timer 1")
            .Default(false);

        if (Esp32c3LedcTim1.Value)
        {
            Esp32c3LedcTim1Channels = this.Config<int>("ESP32C3_LEDC_TIM1_CHANNELS")
                .Prompt("Number of Timer 1 channels")
                .Default(2);
        }

        Esp32c3LedcTim2 = this.Config<bool>("ESP32C3_LEDC_TIM2", isMenu: true)
            .Prompt("Timer 2")
            .Default(false);

        if (Esp32c3LedcTim2.Value)
        {
            Esp32c3LedcTim2Channels = this.Config<int>("ESP32C3_LEDC_TIM2_CHANNELS")
                .Prompt("Number of Timer 2 channels")
                .Default(2);
        }

        Esp32c3LedcChannel0Pin = this.Config<int>("ESP32C3_LEDC_CHANNEL0_PIN")
            .Prompt("Channel 0 pin")
            .Default(2);

        Esp32c3LedcChannel1Pin = this.Config<int>("ESP32C3_LEDC_CHANNEL1_PIN")
            .Prompt("Channel 1 pin")
            .Default(3);

        Esp32c3LedcChannel2Pin = this.Config<int>("ESP32C3_LEDC_CHANNEL2_PIN")
            .Prompt("Channel 2 pin")
            .Default(4);

        Esp32c3LedcChannel3Pin = this.Config<int>("ESP32C3_LEDC_CHANNEL3_PIN")
            .Prompt("Channel 3 pin")
            .Default(5);

        Esp32c3LedcChannel4Pin = this.Config<int>("ESP32C3_LEDC_CHANNEL4_PIN")
            .Prompt("Channel 4 pin")
            .Default(6);

        Esp32c3LedcChannel5Pin = this.Config<int>("ESP32C3_LEDC_CHANNEL5_PIN")
            .Prompt("Channel 5 pin")
            .Default(7);
    }
}

internal sealed class Esp32c3LegacyAdcConfigurationMenu : Menu
{
    public enum Esp32c3AdcVolRanges { Value750, Value1050, Value1300, Value2500 }
    public Choice<Esp32c3AdcVolRanges> SelectedEsp32c3AdcVolRanges { get; private set; } = null!;
    public Config<bool> Esp32c3Adc1Channel0 { get; private set; } = null!;
    public Config<bool> Esp32c3Adc1Channel1 { get; private set; } = null!;
    public Config<bool> Esp32c3Adc1Channel2 { get; private set; } = null!;
    public Config<bool> Esp32c3Adc1Channel3 { get; private set; } = null!;
    public Config<bool> Esp32c3Adc1Channel4 { get; private set; } = null!;

    internal Esp32c3LegacyAdcConfigurationMenu() : base("ADC Configuration")
    {
        if (Symbols.Esp32c3Adc1.Value)
        {
            SelectedEsp32c3AdcVolRanges = this.Choice<Esp32c3AdcVolRanges>("ESP32C3_ADC_VOL_RANGES", choice =>
            {
                choice.Prompt("ADC1 voltage ranges");
                choice.Default(Esp32c3AdcVolRanges.Value750);

                choice.Option(Esp32c3AdcVolRanges.Value750, "ESP32C3_ADC_VOL_750", "0~750mV");

                choice.Option(Esp32c3AdcVolRanges.Value1050, "ESP32C3_ADC_VOL_1050", "0~1050mV");

                choice.Option(Esp32c3AdcVolRanges.Value1300, "ESP32C3_ADC_VOL_1300", "0~1300mV");

                choice.Option(Esp32c3AdcVolRanges.Value2500, "ESP32C3_ADC_VOL_2500", "0~2500mV");
            });

            Esp32c3Adc1Channel0 = this.Config<bool>("ESP32C3_ADC1_CHANNEL0")
                .Prompt("ADC1 channel 0")
                .Default(false);

            Esp32c3Adc1Channel1 = this.Config<bool>("ESP32C3_ADC1_CHANNEL1")
                .Prompt("ADC1 channel 1")
                .Default(false);

            Esp32c3Adc1Channel2 = this.Config<bool>("ESP32C3_ADC1_CHANNEL2")
                .Prompt("ADC1 channel 2")
                .Default(false);

            Esp32c3Adc1Channel3 = this.Config<bool>("ESP32C3_ADC1_CHANNEL3")
                .Prompt("ADC1 channel 3")
                .Default(false);

            Esp32c3Adc1Channel4 = this.Config<bool>("ESP32C3_ADC1_CHANNEL4")
                .Prompt("ADC1 channel 4")
                .Default(false);
        }
    }
}

internal sealed class Esp32c3LegacyWiFiConfigurationMenu : Menu
{
    public enum Esp32C3WiFiMode { Station, Softap, StationSoftap }
    public enum ExamplePowerSaveMode { None, MinModem, MaxModem }
    public enum Esp32c3WifiLogLevel { None, Error, Warn, Info, Debug, Verbose }
    public Choice<Esp32C3WiFiMode> SelectedEsp32C3WiFiMode { get; private set; } = null!;
    public Config<int> Esp32c3WifiStaticRxbufNum { get; private set; } = null!;
    public Config<int> Esp32c3WifiDynamicRxbufNum { get; private set; } = null!;
    public Config<int> Esp32c3WifiDynamicTxbufNum { get; private set; } = null!;
    public Config<bool> Esp32c3WifiTxAmpdu { get; private set; } = null!;
    public Config<bool> Esp32c3WifiRxAmpdu { get; private set; } = null!;
    public Config<int> Esp32c3WifiRxbaAmpduWz { get; private set; } = null!;
    public Config<int> Esp32c3WifiConnectTimeout { get; private set; } = null!;
    public Config<int> Esp32c3WifiScanResultSize { get; private set; } = null!;
    public Config<bool> Esp32c3WifiStaDisconnectPm { get; private set; } = null!;
    public Config<int> ExampleWifiListenInterval { get; private set; } = null!;
    public Choice<ExamplePowerSaveMode> SelectedExamplePowerSaveMode { get; private set; } = null!;
    public Config<bool> Esp32c3WifiReconnect { get; private set; } = null!;
    public Choice<Esp32c3WifiLogLevel> SelectedEsp32c3WifiLogLevel { get; private set; } = null!;
    public Config<int> WifiLogLevel { get; private set; } = null!;

    internal Esp32c3LegacyWiFiConfigurationMenu() : base("Wi-Fi configuration")
    {
        SelectedEsp32C3WiFiMode = this.Choice<Esp32C3WiFiMode>(choice =>
        {
            choice.Prompt("ESP32-C3 Wi-Fi mode");
            choice.Default(Esp32C3WiFiMode.Station);

            choice.Option(Esp32C3WiFiMode.Station, "ESP32C3_WIFI_STATION", "Station mode");

            choice.Option(Esp32C3WiFiMode.Softap, "ESP32C3_WIFI_SOFTAP", "SoftAP mode");

            choice.Option(Esp32C3WiFiMode.StationSoftap, "ESP32C3_WIFI_STATION_SOFTAP", "Station + SoftAP");
        });

        Esp32c3WifiStaticRxbufNum = this.Config<int>("ESP32C3_WIFI_STATIC_RXBUF_NUM")
            .Prompt("Wi-Fi static RX buffer number")
            .Default(10);

        Esp32c3WifiDynamicRxbufNum = this.Config<int>("ESP32C3_WIFI_DYNAMIC_RXBUF_NUM")
            .Prompt("Wi-Fi dynamic RX buffer number")
            .Default(32);

        Esp32c3WifiDynamicTxbufNum = this.Config<int>("ESP32C3_WIFI_DYNAMIC_TXBUF_NUM")
            .Prompt("Wi-Fi dynamic TX buffer number")
            .Default(32);

        Esp32c3WifiTxAmpdu = this.Config<bool>("ESP32C3_WIFI_TX_AMPDU")
            .Prompt("Wi-Fi TX AMPDU")
            .Default(true);

        Esp32c3WifiRxAmpdu = this.Config<bool>("ESP32C3_WIFI_RX_AMPDU")
            .Prompt("Wi-Fi RX AMPDU")
            .Default(true);

        Esp32c3WifiRxbaAmpduWz = this.Config<int>("ESP32C3_WIFI_RXBA_AMPDU_WZ")
            .Prompt("Wi-Fi RX BA AMPDU windown size")
            .Default(6);

        Esp32c3WifiConnectTimeout = this.Config<int>("ESP32C3_WIFI_CONNECT_TIMEOUT")
            .Prompt("Connect timeout by second")
            .Default(10)
            .Help("Max waiting time of connecting to AP.");

        Esp32c3WifiScanResultSize = this.Config<int>("ESP32C3_WIFI_SCAN_RESULT_SIZE")
            .Prompt("Scan result buffer")
            .Default(4096)
            .Help("Maximum scan result buffer size.");

        Esp32c3WifiStaDisconnectPm = this.Config<bool>("ESP32C3_WIFI_STA_DISCONNECT_PM")
            .Prompt("Power Management for station when disconnected")
            .Default(false)
            .Help("Select this option to enable power management for station when disconnected.\nChip will do modem-sleep when RF module is not in use anymore.");

        ExampleWifiListenInterval = this.Config<int>("EXAMPLE_WIFI_LISTEN_INTERVAL")
            .Prompt("Wi-Fi listen interval")
            .Default(3)
            .Help("Interval for station to listen to beacon from AP. The unit of listen interval is one beacon interval.\nFor example, if beacon interval is 100 ms and listen interval is 3, the interval for station to listen\nto beacon is 300 ms.");

        SelectedExamplePowerSaveMode = this.Choice<ExamplePowerSaveMode>("EXAMPLE_POWER_SAVE_MODE", choice =>
        {
            choice.Prompt("Power save mode");
            choice.Default(ExamplePowerSaveMode.None);
            choice.Help("Power save mode for the ESP32-C3 to use. Modem sleep mode includes minimum and maximum power save modes.\nIn minimum power save mode, station wakes up every DTIM to receive beacon. Broadcast data will not be\nlost because it is transmitted after DTIM. However, it can not save much more power if DTIM is short\nfor DTIM is determined by AP.\nIn maximum power save mode, station wakes up every listen interval to receive beacon. Broadcast data\nmay be lost because station may be in sleep state at DTIM time. If listen interval is longer, more power\nis saved but broadcast data is more easy to lose.");

            choice.Option(ExamplePowerSaveMode.None, "EXAMPLE_POWER_SAVE_NONE", "none");

            choice.Option(ExamplePowerSaveMode.MinModem, "EXAMPLE_POWER_SAVE_MIN_MODEM", "minimum modem");

            choice.Option(ExamplePowerSaveMode.MaxModem, "EXAMPLE_POWER_SAVE_MAX_MODEM", "maximum modem");
        });

        Esp32c3WifiReconnect = this.Config<bool>("ESP32C3_WIFI_RECONNECT")
            .Prompt("Enable Wi-Fi to reconnect")
            .Default(false)
            .Help("Select this option to enable Wi-Fi to reconnect for station when disconnected.");

        if (Symbols.DebugInfo.Value)
        {
            SelectedEsp32c3WifiLogLevel = this.Choice<Esp32c3WifiLogLevel>("ESP32C3_WIFI_LOG_LEVEL", choice =>
            {
                choice.Prompt("WiFi debug log level");
                choice.Default(Esp32c3WifiLogLevel.Info);
                choice.Help("The WiFi log is divided into the following levels: ERROR,WARNING,INFO,DEBUG,VERBOSE.");

                choice.Option(Esp32c3WifiLogLevel.None, "WIFI_LOG_LEVEL_NONE", "No output");

                choice.Option(Esp32c3WifiLogLevel.Error, "WIFI_LOG_LEVEL_ERROR", "Error");

                choice.Option(Esp32c3WifiLogLevel.Warn, "WIFI_LOG_LEVEL_WARN", "Warning");

                choice.Option(Esp32c3WifiLogLevel.Info, "WIFI_LOG_LEVEL_INFO", "Info");

                choice.Option(Esp32c3WifiLogLevel.Debug, "WIFI_LOG_LEVEL_DEBUG", "Debug");

                choice.Option(Esp32c3WifiLogLevel.Verbose, "WIFI_LOG_LEVEL_VERBOSE", "Verbose");
            });
        }

        WifiLogLevel = this.Config<int>("WIFI_LOG_LEVEL")
            .Default(0, when: () => SelectedEsp32c3WifiLogLevel.Is(Esp32c3WifiLogLevel.None))
            .Default(1, when: () => SelectedEsp32c3WifiLogLevel.Is(Esp32c3WifiLogLevel.Error))
            .Default(2, when: () => SelectedEsp32c3WifiLogLevel.Is(Esp32c3WifiLogLevel.Warn))
            .Default(3, when: () => SelectedEsp32c3WifiLogLevel.Is(Esp32c3WifiLogLevel.Info))
            .Default(4, when: () => SelectedEsp32c3WifiLogLevel.Is(Esp32c3WifiLogLevel.Debug))
            .Default(5, when: () => SelectedEsp32c3WifiLogLevel.Is(Esp32c3WifiLogLevel.Verbose));
    }
}

internal sealed class Esp32c3LegacyBleConfigurationMenu : Menu
{
    public Config<string> Esp32c3BleTtyName { get; private set; } = null!;
    public Config<int> Esp32c3BleTaskStackSize { get; private set; } = null!;
    public Config<int> Esp32c3BleTaskPriority { get; private set; } = null!;

    internal Esp32c3LegacyBleConfigurationMenu() : base("BLE Configuration")
    {
        if (Symbols.UartBth4.Value)
        {
            Esp32c3BleTtyName = this.Config<string>("ESP32C3_BLE_TTY_NAME")
                .Prompt("BLE TTY device name")
                .Default("/dev/ttyHCI0");
        }

        Esp32c3BleTaskStackSize = this.Config<int>("ESP32C3_BLE_TASK_STACK_SIZE")
            .Prompt("Controller task stack size")
            .Default(4096);

        Esp32c3BleTaskPriority = this.Config<int>("ESP32C3_BLE_TASK_PRIORITY")
            .Prompt("Controller task priority")
            .Default(253);
    }
}

internal sealed class Esp32c3LegacySpiFlashConfigurationMenu : Menu
{
    public enum Esp32c3FlashMode { Dio, Dout, Qio, Qout }
    public enum Esp32c3FlashFreq { Value80m, Value40m, Value26m, Value20m }
    public Choice<Esp32c3FlashMode> SelectedEsp32c3FlashMode { get; private set; } = null!;
    public Choice<Esp32c3FlashFreq> SelectedEsp32c3FlashFreq { get; private set; } = null!;
    public Config<bool> Esp32c3OtaPartitionEncrypt { get; private set; } = null!;
    public Config<Hex> Esp32c3OtaPrimarySlotOffset { get; private set; } = null!;
    public Config<string> Esp32c3OtaPrimarySlotDevpath { get; private set; } = null!;
    public Config<Hex> Esp32c3OtaSecondarySlotOffset { get; private set; } = null!;
    public Config<string> Esp32c3OtaSecondarySlotDevpath { get; private set; } = null!;
    public Config<Hex> Esp32c3OtaSlotSize { get; private set; } = null!;
    public Config<Hex> Esp32c3OtaScratchOffset { get; private set; } = null!;
    public Config<Hex> Esp32c3OtaScratchSize { get; private set; } = null!;
    public Config<string> Esp32c3OtaScratchDevpath { get; private set; } = null!;
    public Config<bool> Esp32c3Mtd { get; private set; } = null!;
    public Config<int> Esp32c3SpiflashMtdBlksize { get; private set; } = null!;
    public Config<bool> Esp32c3StorageMtdDebug { get; private set; } = null!;
    public Config<bool> Esp32c3PartitionTable { get; private set; } = null!;
    public Config<string> Esp32c3PartitionMountpt { get; private set; } = null!;

    internal Esp32c3LegacySpiFlashConfigurationMenu() : base("SPI Flash configuration")
    {
        SelectedEsp32c3FlashMode = this.Choice<Esp32c3FlashMode>("ESP32C3_FLASH_MODE", choice =>
        {
            choice.Prompt("SPI Flash mode");
            choice.Default(Esp32c3FlashMode.Dio);
            choice.Help("These options control how many I/O pins are used for communication with the attached SPI Flash chip.\nThe option selected here is then used by esptool when flashing.");

            choice.Option(Esp32c3FlashMode.Dio, "ESP32C3_FLASH_MODE_DIO", "Dual IO (DIO)");

            choice.Option(Esp32c3FlashMode.Dout, "ESP32C3_FLASH_MODE_DOUT", "Dual Output (DOUT)");

            choice.Option(Esp32c3FlashMode.Qio, "ESP32C3_FLASH_MODE_QIO", "Quad IO (QIO)");

            choice.Option(Esp32c3FlashMode.Qout, "ESP32C3_FLASH_MODE_QOUT", "Quad Output (QOUT)");
        });

        SelectedEsp32c3FlashFreq = this.Choice<Esp32c3FlashFreq>("ESP32C3_FLASH_FREQ", choice =>
        {
            choice.Prompt("SPI Flash frequency");
            choice.Default(Esp32c3FlashFreq.Value40m);
            choice.Help("SPI Flash frequency.");

            choice.Option(Esp32c3FlashFreq.Value80m, "ESP32C3_FLASH_FREQ_80M", "80 MHz");

            choice.Option(Esp32c3FlashFreq.Value40m, "ESP32C3_FLASH_FREQ_40M", "40 MHz");

            choice.Option(Esp32c3FlashFreq.Value26m, "ESP32C3_FLASH_FREQ_26M", "26 MHz");

            choice.Option(Esp32c3FlashFreq.Value20m, "ESP32C3_FLASH_FREQ_20M", "20 MHz");
        });

        if (Symbols.Esp32c3HaveOtaPartition.Value)
        {
            this.Comment("Application Image OTA Update support");

            if (Symbols.Esp32c3SecureFlashEncEnabled.Value)
            {
                Esp32c3OtaPartitionEncrypt = this.Config<bool>("ESP32C3_OTA_PARTITION_ENCRYPT")
                    .Prompt("Encrypt OTA partitions")
                    .Default(true);
            }

            Esp32c3OtaPrimarySlotOffset = this.Config<Hex>("ESP32C3_OTA_PRIMARY_SLOT_OFFSET")
                .Prompt("Application image primary slot offset")
                .Default(static () => RuleValue.From("0x10000"));

            Esp32c3OtaPrimarySlotDevpath = this.Config<string>("ESP32C3_OTA_PRIMARY_SLOT_DEVPATH")
                .Prompt("Application image primary slot device path")
                .Default("/dev/ota0");

            Esp32c3OtaSecondarySlotOffset = this.Config<Hex>("ESP32C3_OTA_SECONDARY_SLOT_OFFSET")
                .Prompt("Application image secondary slot offset")
                .Default(static () => RuleValue.From("0x110000"));

            Esp32c3OtaSecondarySlotDevpath = this.Config<string>("ESP32C3_OTA_SECONDARY_SLOT_DEVPATH")
                .Prompt("Application image secondary slot device path")
                .Default("/dev/ota1");

            Esp32c3OtaSlotSize = this.Config<Hex>("ESP32C3_OTA_SLOT_SIZE")
                .Prompt("Application image slot size (in bytes)")
                .Default(static () => RuleValue.From("0x100000"));

            Esp32c3OtaScratchOffset = this.Config<Hex>("ESP32C3_OTA_SCRATCH_OFFSET")
                .Prompt("Scratch partition offset")
                .Default(static () => RuleValue.From("0x210000"));

            Esp32c3OtaScratchSize = this.Config<Hex>("ESP32C3_OTA_SCRATCH_SIZE")
                .Prompt("Scratch partition size")
                .Default(static () => RuleValue.From("0x40000"));

            Esp32c3OtaScratchDevpath = this.Config<string>("ESP32C3_OTA_SCRATCH_DEVPATH")
                .Prompt("Scratch partition device path")
                .Default("/dev/otascratch");
        }

        if (Symbols.Esp32c3Spiflash.Value)
        {
            this.Comment("General storage MTD configuration");

            Esp32c3Mtd = this.Config<bool>("ESP32C3_MTD")
                .Prompt("MTD driver")
                .Default(true)
                .Help("Initialize an MTD driver for the ESP32-C3 SPI Flash, which will\nadd an entry at /dev for application access from userspace.");
            if (Symbols.Esp32c3Mtd.Value)
            {
                Symbols.Mtd.Value = true;
                Symbols.MtdByteWrite.Value = true;
                Symbols.MtdPartition.Value = true;
            }

            if (Esp32c3Mtd.Value)
            {
                Esp32c3SpiflashMtdBlksize = this.Config<int>("ESP32C3_SPIFLASH_MTD_BLKSIZE")
                    .Prompt("Storage MTD block size")
                    .Default(64);
            }

            if (Esp32c3Mtd.Value && Symbols.DebugFsInfo.Value)
            {
                Esp32c3StorageMtdDebug = this.Config<bool>("ESP32C3_STORAGE_MTD_DEBUG")
                    .Prompt("Storage MTD Debug")
                    .Default(false)
                    .Help("If this option is enabled, Storage MTD driver read and write functions\nwill output input parameters and return values (if applicable).");
            }

            if (Symbols.Esp32c3AppFormatLegacy.Value)
            {
                this.Comment("Partition Table configuration");

                Esp32c3PartitionTable = this.Config<bool>("ESP32C3_PARTITION_TABLE")
                    .Prompt("Create MTD partitions from Partition Table")
                    .Default(false)
                    .Help("Decode partition table and initialize partitions as MTD.");
                if (Symbols.Esp32c3PartitionTable.Value)
                {
                    Symbols.Esp32c3BootloaderBuildFromSource.Value = true;
                }

                if (Esp32c3PartitionTable.Value)
                {
                    Esp32c3PartitionMountpt = this.Config<string>("ESP32C3_PARTITION_MOUNTPT")
                        .Prompt("Partition mount point")
                        .Default("/dev/esp/partition/");
                }
            }
        }
    }
}

internal sealed class Esp32c3LegacyGdmaConfigurationMenu : Menu
{

    internal Esp32c3LegacyGdmaConfigurationMenu() : base("GDMA Configuration")
    {
    }
}

internal sealed class Esp32c3LegacyBootloaderAndImageConfigurationMenu : Menu
{
    public enum TargetSlotForImageFlashing { Primary, Secondary }
    public Config<bool> Esp32c3AppFormatLegacy { get; private set; } = null!;
    public Config<bool> Esp32c3AppFormatMcuboot { get; private set; } = null!;
    public Config<bool> Esp32c3BootloaderDownloadPrebuilt { get; private set; } = null!;
    public Config<bool> Esp32c3BootloaderBuildFromSource { get; private set; } = null!;
    public Choice<TargetSlotForImageFlashing> SelectedTargetSlotForImageFlashing { get; private set; } = null!;
    public Config<string> Esp32c3McubootVersion { get; private set; } = null!;
    public Config<int> Esp32c3AppMcubootHeaderSize { get; private set; } = null!;
    public Config<Hex> Esp32c3PartitionTableOffsetDefault { get; private set; } = null!;
    public Config<bool> Esp32c3CustomPartitionTableOffset { get; private set; } = null!;
    public Config<Hex> Esp32c3PartitionTableOffset { get; private set; } = null!;
    public Config<Hex> Esp32c3PartitionTableOffset2 { get; private set; } = null!;
    public Config<Hex> Esp32c3UserImageOffset { get; private set; } = null!;

    internal Esp32c3LegacyBootloaderAndImageConfigurationMenu() : base("Bootloader and Image Configuration")
    {
        if (!Symbols.Esp32c3AppFormatMcuboot.Value)
        {
            Esp32c3AppFormatLegacy = this.Config<bool>("ESP32C3_APP_FORMAT_LEGACY")
                .Prompt("Enable legacy IDF bootloader format")
                .Default(true, when: static () => !Symbols.Esp32c3AppFormatMcuboot.Value)
                .Help("This is the legacy application image format, as supported by the ESP-IDF\n2nd stage bootloader.");
        }

        if (!Symbols.McubootBootloader.Value)
        {
            Esp32c3AppFormatMcuboot = this.Config<bool>("ESP32C3_APP_FORMAT_MCUBOOT")
                .Prompt("Enable MCUboot-bootable format")
                .Help("Enables the Espressif port of MCUboot to be used as 2nd stage bootloader.");
            if (Symbols.Esp32c3AppFormatMcuboot.Value)
            {
                Symbols.Esp32c3HaveOtaPartition.Value = true;
                Symbols.Esp32c3BootloaderBuildFromSource.Value = true;
            }
        }

        if (!Symbols.Esp32c3BootloaderBuildFromSource.Value)
        {
            Esp32c3BootloaderDownloadPrebuilt = this.Config<bool>("ESP32C3_BOOTLOADER_DOWNLOAD_PREBUILT")
                .Default(true, when: static () => !Symbols.Esp32c3BootloaderBuildFromSource.Value)
                .Help("The build system will download the prebuilt binaries from\nhttps://github.com/espressif/esp-nuttx-bootloader according to the chosen\nApplication Image Format (ESP32C3_APP_FORMAT_LEGACY or ESP32C3_APP_FORMAT_MCUBOOT)");
        }

        Esp32c3BootloaderBuildFromSource = this.Config<bool>("ESP32C3_BOOTLOADER_BUILD_FROM_SOURCE")
            .Prompt("Build binaries from source")
            .Help("The build system will build all the required binaries from source. It will clone\nthe https://github.com/espressif/esp-nuttx-bootloader repository and build a\ncustom bootloader according to the chosen Application Image Format\n(ESP32C3_APP_FORMAT_LEGACY or ESP32C3_APP_FORMAT_MCUBOOT) and partition information.");

        if (Symbols.Esp32c3HaveOtaPartition.Value)
        {
            SelectedTargetSlotForImageFlashing = this.Choice<TargetSlotForImageFlashing>(choice =>
            {
                choice.Prompt("Target slot for image flashing");
                choice.Default(TargetSlotForImageFlashing.Primary);
                choice.Help("Slot to which ESPTOOL will flash the generated binary image.");

                choice.Option(TargetSlotForImageFlashing.Primary, "ESP32C3_ESPTOOL_TARGET_PRIMARY", "Application image primary slot")
                    .Help("This assumes that the generated image is already pre-validated.\nThis is the recommended option for the initial stages of the\napplication firmware image development.");

                choice.Option(TargetSlotForImageFlashing.Secondary, "ESP32C3_ESPTOOL_TARGET_SECONDARY", "Application image secondary slot")
                    .Help("The application needs to confirm the generated image as valid,\notherwise the bootloader may consider it invalid and perform the\nrollback of the update after a reset.\nThis is the choice most suitable for the development and verification\nof a secure firmware update workflow.");
            });
        }

        if (Esp32c3AppFormatMcuboot.Value)
        {
            Esp32c3McubootVersion = this.Config<string>("ESP32C3_MCUBOOT_VERSION")
                .Prompt("MCUboot version")
                .Default("b206b99b1555ca15f790a3287e57dc98ef3df2ac");
        }

        if (Esp32c3AppFormatMcuboot.Value)
        {
            Esp32c3AppMcubootHeaderSize = this.Config<int>("ESP32C3_APP_MCUBOOT_HEADER_SIZE")
                .Prompt("Application image header size (in bytes)")
                .Default(32);
        }

        if (Esp32c3AppFormatLegacy.Value)
        {
            Esp32c3PartitionTableOffsetDefault = this.Config<Hex>("ESP32C3_PARTITION_TABLE_OFFSET_DEFAULT")
                .Default(static () => RuleValue.From("0x8000"));
        }

        if (Esp32c3AppFormatLegacy.Value)
        {
            Esp32c3CustomPartitionTableOffset = this.Config<bool>("ESP32C3_CUSTOM_PARTITION_TABLE_OFFSET")
                .Prompt("Customize partition table offset")
                .Default(false)
                .Help("Enable to select the offset of the partition table in the flash.");
            if (Symbols.Esp32c3CustomPartitionTableOffset.Value)
            {
                Symbols.Esp32c3BootloaderBuildFromSource.Value = true;
            }
        }

        if (Esp32c3CustomPartitionTableOffset.Value)
        {
            if (Esp32c3AppFormatLegacy.Value)
            {
                Esp32c3PartitionTableOffset = this.Config<Hex>("ESP32C3_PARTITION_TABLE_OFFSET")
                    .Prompt("Partition Table offset")
                    .Default(static () => Symbols.Esp32c3PartitionTableOffsetDefault.Raw);
            }
        }

        if (!Esp32c3CustomPartitionTableOffset.Value)
        {
            if (Esp32c3AppFormatLegacy.Value)
            {
                Esp32c3PartitionTableOffset2 = this.Config<Hex>("ESP32C3_PARTITION_TABLE_OFFSET")
                    .Default(static () => Symbols.Esp32c3PartitionTableOffsetDefault.Raw);
            }
        }

        if (Symbols.BuildProtected.Value)
        {
            Esp32c3UserImageOffset = this.Config<Hex>("ESP32C3_USER_IMAGE_OFFSET")
                .Prompt("User image offset")
                .Default(static () => RuleValue.From("0x90000"))
                .Help("Offset in SPI Flash for flashing the User application firmware image.");
        }

        this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Arch.RiscV.Src.Esp32c3Legacy.Esp32c3LegacySecurityMenu>();
    }
}

internal sealed class Esp32c3LegacyBrownoutDetectConfigurationMenu : Menu
{
    public enum Esp32c3BrownoutDetLvlSel { Value7, Value6, Value5, Value4, Value3, Value2 }
    public Choice<Esp32c3BrownoutDetLvlSel> SelectedEsp32c3BrownoutDetLvlSel { get; private set; } = null!;
    public Config<int> Esp32c3BrownoutDetLvl { get; private set; } = null!;

    internal Esp32c3LegacyBrownoutDetectConfigurationMenu() : base("Brownout Detect Configuration")
    {
        SelectedEsp32c3BrownoutDetLvlSel = this.Choice<Esp32c3BrownoutDetLvlSel>("ESP32C3_BROWNOUT_DET_LVL_SEL", choice =>
        {
            choice.Prompt("Brownout voltage level");
            choice.Default(Esp32c3BrownoutDetLvlSel.Value7);
            choice.Help("The brownout detector will reset the chip when the supply voltage is approximately\nbelow this level. Note that there may be some variation of brownout voltage level\nbetween each chip.\n\n#The voltage levels here are estimates, more work needs to be done to figure out the exact voltages\n#of the brownout threshold levels.");

            choice.Option(Esp32c3BrownoutDetLvlSel.Value7, "ESP32C3_BROWNOUT_DET_LVL_SEL_7", "2.51V");

            choice.Option(Esp32c3BrownoutDetLvlSel.Value6, "ESP32C3_BROWNOUT_DET_LVL_SEL_6", "2.64V");

            choice.Option(Esp32c3BrownoutDetLvlSel.Value5, "ESP32C3_BROWNOUT_DET_LVL_SEL_5", "2.76V");

            choice.Option(Esp32c3BrownoutDetLvlSel.Value4, "ESP32C3_BROWNOUT_DET_LVL_SEL_4", "2.92V");

            choice.Option(Esp32c3BrownoutDetLvlSel.Value3, "ESP32C3_BROWNOUT_DET_LVL_SEL_3", "3.10V");

            choice.Option(Esp32c3BrownoutDetLvlSel.Value2, "ESP32C3_BROWNOUT_DET_LVL_SEL_2", "3.27V");
        });

        Esp32c3BrownoutDetLvl = this.Config<int>("ESP32C3_BROWNOUT_DET_LVL")
            .Default(2, when: () => SelectedEsp32c3BrownoutDetLvlSel.Is(Esp32c3BrownoutDetLvlSel.Value2))
            .Default(3, when: () => SelectedEsp32c3BrownoutDetLvlSel.Is(Esp32c3BrownoutDetLvlSel.Value3))
            .Default(4, when: () => SelectedEsp32c3BrownoutDetLvlSel.Is(Esp32c3BrownoutDetLvlSel.Value4))
            .Default(5, when: () => SelectedEsp32c3BrownoutDetLvlSel.Is(Esp32c3BrownoutDetLvlSel.Value5))
            .Default(6, when: () => SelectedEsp32c3BrownoutDetLvlSel.Is(Esp32c3BrownoutDetLvlSel.Value6))
            .Default(7, when: () => SelectedEsp32c3BrownoutDetLvlSel.Is(Esp32c3BrownoutDetLvlSel.Value7));
    }
}
