using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Arch.Xtensa.Src.Esp32;

internal sealed class Esp32Menu : Menu
{
    public enum Esp32ChipSelection { Esp32s0wd, Esp32d0wd, Esp32d2wd, Esp32u4wd, Esp32wroom32, Esp32wroom328mb, Esp32wroom3216mb, Esp32wrover, Esp32mini1, Esp32solo1, Esp32A1s, Esp32picod4 }
    public enum Esp32DefaultCpuFreq { Value80, Value160, Value240 }
    public enum OnBoardCrystalFrequency { Value40mz, Value26MHz }
    public enum Esp32UniversalMacAddresses { Two, Four }
    public Choice<Esp32ChipSelection> SelectedEsp32ChipSelection { get; private set; } = null!;
    public Config<string> EspressifChipSeries { get; private set; } = null!;
    public Config<int> EspressifNumCpus { get; private set; } = null!;
    public Config<bool> Esp32SingleCpu { get; private set; } = null!;
    public Config<bool> Esp32DualCpu { get; private set; } = null!;
    public Config<bool> Esp32Flash2m { get; private set; } = null!;
    public Config<bool> Esp32Flash4m { get; private set; } = null!;
    public Config<bool> Esp32Flash8m { get; private set; } = null!;
    public Config<bool> Esp32Flash16m { get; private set; } = null!;
    public Config<bool> Esp32FlashDetect { get; private set; } = null!;
    public Config<bool> Esp32Psram8m { get; private set; } = null!;
    public Config<bool> Esp32Esp32sxwdxx { get; private set; } = null!;
    public Config<bool> Esp32Esp32uxwdxx { get; private set; } = null!;
    public Config<bool> Esp32Esp32dxwdxx { get; private set; } = null!;
    public Choice<Esp32DefaultCpuFreq> SelectedEsp32DefaultCpuFreq { get; private set; } = null!;
    public Config<int> Esp32DefaultCpuFreqMhz { get; private set; } = null!;
    public Choice<OnBoardCrystalFrequency> SelectedOnBoardCrystalFrequency { get; private set; } = null!;
    public Config<bool> Esp32RtTimer { get; private set; } = null!;
    public Config<bool> Esp32RunIram { get; private set; } = null!;
    public Config<bool> Esp32IgnoreChipRevisionCheck { get; private set; } = null!;
    public Esp32PeripheralSelectionMenu PeripheralSelection { get; private set; } = null!;
    public Esp32InterruptConfigurationMenu InterruptConfiguration { get; private set; } = null!;
    public Esp32MemoryConfigurationMenu MemoryConfiguration { get; private set; } = null!;
    public Config<bool> Esp32GpioIrq { get; private set; } = null!;
    public Config<bool> Esp32RtcioIrq { get; private set; } = null!;
    public Esp32UartConfigurationMenu UartConfiguration { get; private set; } = null!;
    public Esp32I2cConfigurationMenu I2cConfiguration { get; private set; } = null!;
    public Esp32TwaiDriverOptionsMenu TwaiDriverOptions { get; private set; } = null!;
    public Esp32SpiConfigurationMenu SpiConfiguration { get; private set; } = null!;
    public Esp32PulseCounterPcntConfigurationMenu PulseCounterPcntConfiguration { get; private set; } = null!;
    public Esp32SpiFlashConfigurationMenu SpiFlashConfiguration { get; private set; } = null!;
    public Esp32SpiRamConfigurationMenu SpiRamConfiguration { get; private set; } = null!;
    public Esp32EthernetConfigurationMenu EthernetConfiguration { get; private set; } = null!;
    public Choice<Esp32UniversalMacAddresses> SelectedEsp32UniversalMacAddresses { get; private set; } = null!;
    public Config<int> Esp32UniversalMacAddresses2 { get; private set; } = null!;
    public Esp32PhyMenu Phy { get; private set; } = null!;
    public Esp32TimerCounterConfigurationMenu TimerCounterConfiguration { get; private set; } = null!;
    public Esp32RtcConfigurationMenu RtcConfiguration { get; private set; } = null!;
    public Esp32DacConfigurationMenu DacConfiguration { get; private set; } = null!;
    public Esp32LedcConfigurationMenu LedcConfiguration { get; private set; } = null!;
    public Esp32McpwmConfigurationMenu McpwmConfiguration { get; private set; } = null!;
    public Esp32AdcConfigurationMenu AdcConfiguration { get; private set; } = null!;
    public Config<bool> Esp32HaveOtaPartition { get; private set; } = null!;
    public Esp32BootloaderAndImageConfigurationMenu BootloaderAndImageConfiguration { get; private set; } = null!;
    public Config<bool> Esp32AutoSleep { get; private set; } = null!;
    public Config<bool> Esp32Tickless { get; private set; } = null!;

    internal Esp32Menu()
    {
        if (Symbols.ArchChipEsp32.Value)
        {
            this.Comment("ESP32 Configuration Options");

            SelectedEsp32ChipSelection = this.Choice<Esp32ChipSelection>(choice =>
            {
                choice.Prompt("ESP32 Chip Selection");
                choice.Default(Esp32ChipSelection.Esp32wrover);

                choice.Option(Esp32ChipSelection.Esp32s0wd, "ARCH_CHIP_ESP32S0WD", "ESP32-S0WD")
                    .Help("ESP32 chip with a single Xtensa LX6 core, no embedded Flash memory");
                if (choice.Is(Esp32ChipSelection.Esp32s0wd))
                {
                    Symbols.Esp32Esp32sxwdxx.Value = true;
                }

                choice.Option(Esp32ChipSelection.Esp32d0wd, "ARCH_CHIP_ESP32D0WD", "ESP32-D0WD")
                    .Help("ESP32 chip with a dual Xtensa LX6 core, no embedded Flash memory");
                if (choice.Is(Esp32ChipSelection.Esp32d0wd))
                {
                    Symbols.Esp32Esp32dxwdxx.Value = true;
                }

                choice.Option(Esp32ChipSelection.Esp32d2wd, "ARCH_CHIP_ESP32D2WD", "ESP32-D2WD")
                    .Help("ESP32 chip with a dual Xtensa LX6 core, 2 MB of in-package Flash memory");
                if (choice.Is(Esp32ChipSelection.Esp32d2wd))
                {
                    Symbols.Esp32Esp32dxwdxx.Value = true;
                    Symbols.Esp32Flash2M.Value = true;
                }

                choice.Option(Esp32ChipSelection.Esp32u4wd, "ARCH_CHIP_ESP32U4WD", "ESP32-U4WD")
                    .Help("ESP32 chip with a single Xtensa LX6 core, 4 MB of in-package Flash memory");
                if (choice.Is(Esp32ChipSelection.Esp32u4wd))
                {
                    Symbols.Esp32Esp32uxwdxx.Value = true;
                    Symbols.Esp32Flash4M.Value = true;
                }

                choice.Option(Esp32ChipSelection.Esp32wroom32, "ARCH_CHIP_ESP32WROOM32", "ESP32-WROOM-32")
                    .Help("Generic module with an embedded ESP32-D0WD chip, 4 MB of Flash memory");
                if (choice.Is(Esp32ChipSelection.Esp32wroom32))
                {
                    Symbols.Esp32Esp32dxwdxx.Value = true;
                    Symbols.Esp32Flash4M.Value = true;
                }

                choice.Option(Esp32ChipSelection.Esp32wroom328mb, "ARCH_CHIP_ESP32WROOM32_8MB", "ESP32-WROOM-32 (8MB)")
                    .Help("Generic module with an embedded ESP32-D0WD chip, 8 MB of Flash memory");
                if (choice.Is(Esp32ChipSelection.Esp32wroom328mb))
                {
                    Symbols.Esp32Esp32dxwdxx.Value = true;
                    Symbols.Esp32Flash8M.Value = true;
                }

                choice.Option(Esp32ChipSelection.Esp32wroom3216mb, "ARCH_CHIP_ESP32WROOM32_16MB", "ESP32-WROOM-32 (16MB)")
                    .Help("Generic module with an embedded ESP32-D0WD chip, 16 MB of Flash memory");
                if (choice.Is(Esp32ChipSelection.Esp32wroom3216mb))
                {
                    Symbols.Esp32Esp32dxwdxx.Value = true;
                    Symbols.Esp32Flash16M.Value = true;
                }

                choice.Option(Esp32ChipSelection.Esp32wrover, "ARCH_CHIP_ESP32WROVER", "ESP32-WROVER")
                    .Help("Generic module with an embedded ESP32-D0WD chip, 4 MB of Flash memory,\n8 MB of PSRAM");
                if (choice.Is(Esp32ChipSelection.Esp32wrover))
                {
                    Symbols.Esp32Esp32dxwdxx.Value = true;
                    Symbols.Esp32Flash4M.Value = true;
                    Symbols.Esp32Psram8M.Value = true;
                }

                choice.Option(Esp32ChipSelection.Esp32mini1, "ARCH_CHIP_ESP32MINI1", "ESP32-MINI-1")
                    .Help("Generic module with an embedded ESP32-U4WD chip");
                if (choice.Is(Esp32ChipSelection.Esp32mini1))
                {
                    Symbols.Esp32Esp32uxwdxx.Value = true;
                    Symbols.Esp32Flash4M.Value = true;
                }

                choice.Option(Esp32ChipSelection.Esp32solo1, "ARCH_CHIP_ESP32SOLO1", "ESP32-SOLO-1")
                    .Help("Generic module with an embedded ESP32-S0WD chip, 4 MB of Flash memory");
                if (choice.Is(Esp32ChipSelection.Esp32solo1))
                {
                    Symbols.Esp32Esp32sxwdxx.Value = true;
                    Symbols.Esp32Flash4M.Value = true;
                }

                choice.Option(Esp32ChipSelection.Esp32A1s, "ARCH_CHIP_ESP32_A1S", "Ai-Thinker ESP32-A1S")
                    .Help("Ai-Thinker ESP32-A1S module with an embedded ESP32-D0WD chip, 16 MB of\nFlash memory, 8 MB of PSRAM");
                if (choice.Is(Esp32ChipSelection.Esp32A1s))
                {
                    Symbols.Esp32Esp32dxwdxx.Value = true;
                    Symbols.Esp32Flash16M.Value = true;
                    Symbols.Esp32Psram8M.Value = true;
                }

                choice.Option(Esp32ChipSelection.Esp32picod4, "ARCH_CHIP_ESP32PICOD4", "ESP32-PICO-D4")
                    .Help("ESP32 chip with a dual Xtensa LX6 core, 4 MB of in-package Flash memory");
                if (choice.Is(Esp32ChipSelection.Esp32picod4))
                {
                    Symbols.Esp32Esp32dxwdxx.Value = true;
                    Symbols.Esp32Flash4M.Value = true;
                }
            });

            EspressifChipSeries = this.Config<string>("ESPRESSIF_CHIP_SERIES")
                .Default("esp32");

            EspressifNumCpus = this.Config<int>("ESPRESSIF_NUM_CPUS")
                .Default(1, when: static () => Symbols.Esp32SingleCpu.Value)
                .Default(2, when: static () => Symbols.Esp32DualCpu.Value);

            Esp32SingleCpu = this.Config<bool>("ESP32_SINGLE_CPU")
                .Default(false);

            Esp32DualCpu = this.Config<bool>("ESP32_DUAL_CPU")
                .Default(false);

            Esp32Flash2m = this.Config<bool>("ESP32_FLASH_2M")
                .Default(false);

            Esp32Flash4m = this.Config<bool>("ESP32_FLASH_4M")
                .Default(false);

            Esp32Flash8m = this.Config<bool>("ESP32_FLASH_8M")
                .Default(false);

            Esp32Flash16m = this.Config<bool>("ESP32_FLASH_16M")
                .Default(false);

            Esp32FlashDetect = this.Config<bool>("ESP32_FLASH_DETECT")
                .Prompt("Auto-detect FLASH size")
                .Default(true)
                .Help("Auto detect flash size when flashing.");

            Esp32Psram8m = this.Config<bool>("ESP32_PSRAM_8M")
                .Default(false);

            Esp32Esp32sxwdxx = this.Config<bool>("ESP32_ESP32SXWDXX")
                .Default(false);
            if (Symbols.Esp32Esp32sxwdxx.Value)
            {
                Symbols.Esp32SingleCpu.Value = true;
                Symbols.ArchHaveI2creset.Value = true;
            }

            Esp32Esp32uxwdxx = this.Config<bool>("ESP32_ESP32UXWDXX")
                .Default(false);
            if (Symbols.Esp32Esp32uxwdxx.Value)
            {
                Symbols.Esp32SingleCpu.Value = true;
                Symbols.ArchHaveI2creset.Value = true;
            }

            Esp32Esp32dxwdxx = this.Config<bool>("ESP32_ESP32DXWDXX")
                .Default(false);
            if (Symbols.Esp32Esp32dxwdxx.Value)
            {
                Symbols.Esp32DualCpu.Value = true;
                Symbols.ArchHaveI2creset.Value = true;
            }

            SelectedEsp32DefaultCpuFreq = this.Choice<Esp32DefaultCpuFreq>("ESP32_DEFAULT_CPU_FREQ", choice =>
            {
                choice.Prompt("CPU frequency");
                choice.Default(Esp32DefaultCpuFreq.Value240);
                choice.Help("CPU frequency to be set on application startup.");

                choice.Option(Esp32DefaultCpuFreq.Value80, "ESP32_DEFAULT_CPU_FREQ_80", "80 MHz");

                choice.Option(Esp32DefaultCpuFreq.Value160, "ESP32_DEFAULT_CPU_FREQ_160", "160 MHz");

                choice.Option(Esp32DefaultCpuFreq.Value240, "ESP32_DEFAULT_CPU_FREQ_240", "240 MHz");
            });

            Esp32DefaultCpuFreqMhz = this.Config<int>("ESP32_DEFAULT_CPU_FREQ_MHZ")
                .Default(80, when: () => SelectedEsp32DefaultCpuFreq.Is(Esp32DefaultCpuFreq.Value80))
                .Default(160, when: () => SelectedEsp32DefaultCpuFreq.Is(Esp32DefaultCpuFreq.Value160))
                .Default(240, when: () => SelectedEsp32DefaultCpuFreq.Is(Esp32DefaultCpuFreq.Value240));

            SelectedOnBoardCrystalFrequency = this.Choice<OnBoardCrystalFrequency>(choice =>
            {
                choice.Prompt("On-board Crystal Frequency");
                choice.Default(OnBoardCrystalFrequency.Value40mz);

                choice.Option(OnBoardCrystalFrequency.Value40mz, "ESP32_XTAL_40MZ", "40MHz");

                choice.Option(OnBoardCrystalFrequency.Value26MHz, "ESP32_XTAL_26MHz", "26MHz");
            });

            Esp32RtTimer = this.Config<bool>("ESP32_RT_TIMER")
                .Prompt("Real-Time Timer")
                .Default(false)
                .Help("Deprecated: Use ESPRESSIF_HR_TIMER instead.\nThis option is kept for backward compatibility and automatically\nselects the common ESPRESSIF_HR_TIMER configuration.");
            if (Symbols.Esp32RtTimer.Value)
            {
                Symbols.EspressifHrTimer.Value = true;
            }

            Esp32RunIram = this.Config<bool>("ESP32_RUN_IRAM")
                .Prompt("Run from IRAM")
                .Default(false)
                .Help("This loads all of NuttX inside IRAM.  Used to test somewhat small\nimages that can fit entirely in IRAM.");

            Esp32IgnoreChipRevisionCheck = this.Config<bool>("ESP32_IGNORE_CHIP_REVISION_CHECK")
                .Prompt("Ignore CHIP Revision Check")
                .Default(false)
                .Help("Some old ESP32 chips (before ESP32 ECO V3) has some issues\nrelated to PSRAM Cache Bug, 32KHz crystal stability and\nfault injection regarding security boot. So it is always\nrecommended to use an ESP32 ECO V3 or new chip. However some\nold boards are still available in the market or in some users'\nhand and in this case it is necessary to enable this bypass to\nuse this boards.\nWARNING: Use it only for your own board, not in a product.");

            PeripheralSelection = this.Add(new Esp32PeripheralSelectionMenu());

            InterruptConfiguration = this.Add(new Esp32InterruptConfigurationMenu());

            MemoryConfiguration = this.Add(new Esp32MemoryConfigurationMenu());

            Esp32GpioIrq = this.Config<bool>("ESP32_GPIO_IRQ")
                .Prompt("GPIO pin interrupts")
                .Default(false)
                .Help("This is a deprecated configuration symbol. Its kept for retrocompatibility only.\nUse \"CONFIG_ESPRESSIF_GPIO_IRQ\" instead.");
            if (Symbols.Esp32GpioIrq.Value)
            {
                Symbols.EspressifGpioIrq.Value = true;
            }

            Esp32RtcioIrq = this.Config<bool>("ESP32_RTCIO_IRQ")
                .Prompt("RTC IO interrupts")
                .Default(false)
                .Help("Enable support for interrupting RTC peripherals");

            if (Symbols.Esp32Uart.Value)
            {
                UartConfiguration = this.Add(new Esp32UartConfigurationMenu());
            }

            if (Symbols.Esp32I2c.Value)
            {
                I2cConfiguration = this.Add(new Esp32I2cConfigurationMenu());
            }

            if (Symbols.Esp32Twai.Value)
            {
                TwaiDriverOptions = this.Add(new Esp32TwaiDriverOptionsMenu());
            }

            if (Symbols.Esp32Spi.Value)
            {
                SpiConfiguration = this.Add(new Esp32SpiConfigurationMenu());
            }

            if (Symbols.Esp32Pcnt.Value)
            {
                PulseCounterPcntConfiguration = this.Add(new Esp32PulseCounterPcntConfigurationMenu());
            }

            SpiFlashConfiguration = this.Add(new Esp32SpiFlashConfigurationMenu());

            if (Symbols.Esp32Spiram.Value)
            {
                SpiRamConfiguration = this.Add(new Esp32SpiRamConfigurationMenu());
            }

            if (Symbols.Esp32Emac.Value)
            {
                EthernetConfiguration = this.Add(new Esp32EthernetConfigurationMenu());
            }

            if (Symbols.EspressifWifi.Value || Symbols.EspressifBle.Value)
            {
                SelectedEsp32UniversalMacAddresses = this.Choice<Esp32UniversalMacAddresses>("ESP32_UNIVERSAL_MAC_ADDRESSES", choice =>
                {
                    choice.Prompt("Number of universally administered (by IEEE) MAC addresses");
                    choice.Default(Esp32UniversalMacAddresses.Four);
                    choice.Help("Configure the number of universally administered (by IEEE) MAC addresses.\nDuring initialization, MAC addresses for each network interface are generated or derived from a\nsingle base MAC address.\nIf the number of universal MAC addresses is four, all four interfaces (WiFi station, WiFi softap,\nBluetooth and Ethernet) receive a universally administered MAC address. These are generated\nsequentially by adding 0, 1, 2 and 3 (respectively) to the final octet of the base MAC address.\nIf the number of universal MAC addresses is two, only two interfaces (WiFi station and Bluetooth)\nreceive a universally administered MAC address. These are generated sequentially by adding 0\nand 1 (respectively) to the base MAC address. The remaining two interfaces (WiFi softap and Ethernet)\nreceive local MAC addresses. These are derived from the universal WiFi station and Bluetooth MAC\naddresses, respectively.\nWhen using the default (Espressif-assigned) base MAC address, either setting can be used. When using\na custom universal MAC address range, the correct setting will depend on the allocation of MAC\naddresses in this range (either 2 or 4 per device.)");

                    choice.Option(Esp32UniversalMacAddresses.Two, "ESP32_UNIVERSAL_MAC_ADDRESSES_TWO", "Two");
                    if (choice.Is(Esp32UniversalMacAddresses.Two))
                    {
                        Symbols.EspMacAddrUniverseWifiSta.Raw = "y";
                        Symbols.EspMacAddrUniverseBt.Raw = "y";
                    }

                    choice.Option(Esp32UniversalMacAddresses.Four, "ESP32_UNIVERSAL_MAC_ADDRESSES_FOUR", "Four");
                    if (choice.Is(Esp32UniversalMacAddresses.Four))
                    {
                        Symbols.EspMacAddrUniverseWifiSta.Raw = "y";
                        Symbols.EspMacAddrUniverseWifiAp.Raw = "y";
                        Symbols.EspMacAddrUniverseBt.Raw = "y";
                        Symbols.EspMacAddrUniverseEth.Raw = "y";
                    }
                });
            }

            Esp32UniversalMacAddresses2 = this.Config<int>("ESP32_UNIVERSAL_MAC_ADDRESSES")
                .Default(2, when: () => SelectedEsp32UniversalMacAddresses.Is(Esp32UniversalMacAddresses.Two))
                .Default(4, when: () => SelectedEsp32UniversalMacAddresses.Is(Esp32UniversalMacAddresses.Four));

            if (Symbols.Esp32PartitionTable.Value)
            {
                Phy = this.Add(new Esp32PhyMenu());
            }

            if (Symbols.Esp32Timer.Value)
            {
                TimerCounterConfiguration = this.Add(new Esp32TimerCounterConfigurationMenu());
            }

            if (Symbols.Esp32Rtc.Value)
            {
                RtcConfiguration = this.Add(new Esp32RtcConfigurationMenu());
            }

            if (Symbols.Analog.Value && Symbols.Dac.Value)
            {
                DacConfiguration = this.Add(new Esp32DacConfigurationMenu());
            }

            if (Symbols.Esp32Ledc.Value)
            {
                LedcConfiguration = this.Add(new Esp32LedcConfigurationMenu());
            }

            if (Symbols.EspMcpwm.Value)
            {
                McpwmConfiguration = this.Add(new Esp32McpwmConfigurationMenu());
            }

            if (Symbols.EspressifAdc.Value)
            {
                AdcConfiguration = this.Add(new Esp32AdcConfigurationMenu());
            }

            Esp32HaveOtaPartition = this.Config<bool>("ESP32_HAVE_OTA_PARTITION")
                .Default(false);

            BootloaderAndImageConfiguration = this.Add(new Esp32BootloaderAndImageConfigurationMenu());

            Esp32AutoSleep = this.Config<bool>("ESP32_AUTO_SLEEP")
                .Prompt("Auto-sleep")
                .Default(false)
                .Help("This is a deprecated option. Use ESPRESSIF_AUTO_SLEEP instead.");
            if (Symbols.Esp32AutoSleep.Value)
            {
                Symbols.EspressifAutoSleep.Value = true;
            }

            Esp32Tickless = this.Config<bool>("ESP32_TICKLESS")
                .Prompt("Enable ESP32 tickless OS")
                .Default(false);
            if (Symbols.Esp32Tickless.Value)
            {
                Symbols.ArchHaveTickless.Value = true;
                Symbols.SchedTickless.Value = true;
            }
        }
    }
}

internal sealed class Esp32PeripheralSelectionMenu : Menu
{
    public enum I2s0Role { Master, Slave }
    public enum BitWidth { Value8bit, Value16bit, Value24bit, Value32bit }
    public enum I2s0MclkPin { Gpio0, Gpio1, Gpio3 }
    public enum I2s1Role { Master, Slave }
    public enum BitWidth2 { Value8bit, Value16bit, Value24bit, Value32bit }
    public enum I2s1MclkPin { Gpio0, Gpio1, Gpio3 }
    public enum HowDoesSpiramShareCache { Evenodd, Lowhigh }
    public enum Esp32I2c0Mode { MasterMode, SlaveMode }
    public enum Esp32I2c1Mode { MasterMode, SlaveMode }
    public Config<bool> Esp32Uart { get; private set; } = null!;
    public Config<bool> Esp32Timer { get; private set; } = null!;
    public Config<bool> Esp32Wdt { get; private set; } = null!;
    public Config<bool> Esp32Bt { get; private set; } = null!;
    public Config<bool> Esp32Efuse { get; private set; } = null!;
    public Config<bool> Esp32Emac { get; private set; } = null!;
    public Config<bool> Esp32Openeth { get; private set; } = null!;
    public Config<int> Esp32OpenethDmaRxBufferNum { get; private set; } = null!;
    public Config<bool> Esp32I2c { get; private set; } = null!;
    public Config<bool> Esp32Twai { get; private set; } = null!;
    public Config<bool> Esp32Ledc { get; private set; } = null!;
    public Config<bool> Esp32Pcnt { get; private set; } = null!;
    public Config<bool> Esp32Rng { get; private set; } = null!;
    public Config<bool> Esp32SdioSave { get; private set; } = null!;
    public Config<bool> Esp32Sdmmc { get; private set; } = null!;
    public Config<bool> Esp32I2s { get; private set; } = null!;
    public Config<bool> Esp32I2s0 { get; private set; } = null!;
    public Config<bool> Esp32I2s0Rx { get; private set; } = null!;
    public Config<bool> Esp32I2s0Tx { get; private set; } = null!;
    public Choice<I2s0Role> SelectedI2s0Role { get; private set; } = null!;
    public Choice<BitWidth> SelectedBitWidth { get; private set; } = null!;
    public Config<int> Esp32I2s0DataBitWidth { get; private set; } = null!;
    public Config<int> Esp32I2s0SampleRate { get; private set; } = null!;
    public Config<int> Esp32I2s0Bclkpin { get; private set; } = null!;
    public Config<int> Esp32I2s0Wspin { get; private set; } = null!;
    public Config<int> Esp32I2s0Dinpin { get; private set; } = null!;
    public Config<int> Esp32I2s0Doutpin { get; private set; } = null!;
    public Config<bool> Esp32I2s0Mclk { get; private set; } = null!;
    public Choice<I2s0MclkPin> SelectedI2s0MclkPin { get; private set; } = null!;
    public Config<int> Esp32I2s0Mclkpin { get; private set; } = null!;
    public Config<bool> Esp32I2s1 { get; private set; } = null!;
    public Config<bool> Esp32I2s1Rx { get; private set; } = null!;
    public Config<bool> Esp32I2s1Tx { get; private set; } = null!;
    public Choice<I2s1Role> SelectedI2s1Role { get; private set; } = null!;
    public Choice<BitWidth2> SelectedBitWidth2 { get; private set; } = null!;
    public Config<int> Esp32I2s1DataBitWidth { get; private set; } = null!;
    public Config<int> Esp32I2s1SampleRate { get; private set; } = null!;
    public Config<int> Esp32I2s1Bclkpin { get; private set; } = null!;
    public Config<int> Esp32I2s1Wspin { get; private set; } = null!;
    public Config<int> Esp32I2s1Dinpin { get; private set; } = null!;
    public Config<int> Esp32I2s1Doutpin { get; private set; } = null!;
    public Config<bool> Esp32I2s1Mclk { get; private set; } = null!;
    public Choice<I2s1MclkPin> SelectedI2s1MclkPin { get; private set; } = null!;
    public Config<int> Esp32I2s1Mclkpin { get; private set; } = null!;
    public Config<int> I2sDmadescNum { get; private set; } = null!;
    public Config<bool> Esp32Spi { get; private set; } = null!;
    public Config<bool> Esp32Spiflash { get; private set; } = null!;
    public Config<bool> Esp32Spi2 { get; private set; } = null!;
    public Config<bool> Esp32Spi3 { get; private set; } = null!;
    public Config<bool> Esp32Spiram { get; private set; } = null!;
    public Choice<HowDoesSpiramShareCache> SelectedHowDoesSpiramShareCache { get; private set; } = null!;
    public Config<bool> XtensaTimer1 { get; private set; } = null!;
    public Config<bool> XtensaTimer2 { get; private set; } = null!;
    public Config<bool> Esp32Timer0 { get; private set; } = null!;
    public Config<bool> Esp32Timer1 { get; private set; } = null!;
    public Config<bool> Esp32Timer2 { get; private set; } = null!;
    public Config<bool> Esp32Timer3 { get; private set; } = null!;
    public Config<bool> Esp32Mwdt0 { get; private set; } = null!;
    public Config<bool> Esp32Mwdt1 { get; private set; } = null!;
    public Config<bool> Esp32Rwdt { get; private set; } = null!;
    public Config<bool> Esp32Rtc { get; private set; } = null!;
    public Config<bool> Esp32Uart0 { get; private set; } = null!;
    public Config<bool> Esp32Uart1 { get; private set; } = null!;
    public Config<bool> Esp32Uart2 { get; private set; } = null!;
    public Config<bool> Esp32I2c0 { get; private set; } = null!;
    public Config<bool> Esp32I2c1 { get; private set; } = null!;
    public Config<bool> Esp32I2cPeriphMasterMode { get; private set; } = null!;
    public Config<bool> Esp32I2cPeriphSlaveMode { get; private set; } = null!;
    public Choice<Esp32I2c0Mode> SelectedEsp32I2c0Mode { get; private set; } = null!;
    public Choice<Esp32I2c1Mode> SelectedEsp32I2c1Mode { get; private set; } = null!;
    public Config<bool> Esp32Twai0 { get; private set; } = null!;
    public Config<bool> Esp32AesAccelerator { get; private set; } = null!;
    public Config<bool> Esp32ShaAccelerator { get; private set; } = null!;
    public Config<bool> Esp32Pid { get; private set; } = null!;

    internal Esp32PeripheralSelectionMenu() : base("ESP32 Peripheral Selection")
    {
        this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Arch.Xtensa.Src.Common.Espressif.EspressifMenu>();

        Esp32Uart = this.Config<bool>("ESP32_UART")
            .Default(false);

        Esp32Timer = this.Config<bool>("ESP32_TIMER")
            .Default(false);

        Esp32Wdt = this.Config<bool>("ESP32_WDT")
            .Default(false);

        if (Symbols.Experimental.Value)
        {
            Esp32Bt = this.Config<bool>("ESP32_BT")
                .Prompt("Bluetooth")
                .Default(false)
                .Help("No yet implemented");
        }

        Esp32Efuse = this.Config<bool>("ESP32_EFUSE");
        if (Symbols.Esp32Efuse.Value)
        {
            Symbols.EspressifEfuse.Value = true;
        }

        Esp32Emac = this.Config<bool>("ESP32_EMAC")
            .Prompt("Ethernet MAC")
            .Default(false)
            .Help("Enable ESP32 ethernet support.");
        if (Symbols.Esp32Emac.Value)
        {
            Symbols.Net.Value = true;
        }

        if (!Esp32Emac.Value)
        {
            Esp32Openeth = this.Config<bool>("ESP32_OPENETH")
                .Prompt("Opencores Ethernet MAC")
                .Default(false)
                .Help("Enable ESP32 ethernet opencores support for use with QEMU.\nDisable this if you are using the real device.");
            if (Symbols.Esp32Openeth.Value)
            {
                Symbols.Net.Value = true;
                Symbols.SchedWorkqueue.Value = true;
            }
        }

        if (Esp32Openeth.Value)
        {
            Esp32OpenethDmaRxBufferNum = this.Config<int>("ESP32_OPENETH_DMA_RX_BUFFER_NUM")
                .Prompt("Number of Ethernet DMA Rx buffers")
                .Range(static () => RuleValue.From("1"), static () => RuleValue.From("64"))
                .Default(4)
                .Help("Number of DMA receive buffers, each buffer is 1600 bytes.");
        }

        Esp32I2c = this.Config<bool>("ESP32_I2C")
            .Default(false);
        if (Symbols.Esp32I2c.Value)
        {
            Symbols.I2c.Value = true;
            Symbols.I2cDriver.Value = true;
        }

        Esp32Twai = this.Config<bool>("ESP32_TWAI")
            .Default(false);
        if (Symbols.Esp32Twai.Value)
        {
            Symbols.Can.Value = true;
        }

        Esp32Ledc = this.Config<bool>("ESP32_LEDC")
            .Prompt("LEDC (PWM)")
            .Default(false)
            .Help("Enable support to PWM on ESP32 using LEDC peripheral.");
        if (Symbols.Esp32Ledc.Value)
        {
            Symbols.Pwm.Value = true;
        }

        if (!Symbols.EspPcnt.Value)
        {
            Esp32Pcnt = this.Config<bool>("ESP32_PCNT")
                .Prompt("Pulse Counter (PCNT / QE) Module (Legacy Driver)")
                .Default(false)
                .Help("Warning: this is deprecated option. Please use ESP_PCNT option\nPulse Counter is currently used to implement Quadracture\nEncoder.");
        }

        Esp32Rng = this.Config<bool>("ESP32_RNG")
            .Prompt("Random Number Generator (RNG)")
            .Default(false)
            .Help("ESP32 supports a RNG that passed on Dieharder test suite.");
        if (Symbols.Esp32Rng.Value)
        {
            Symbols.ArchHaveRng.Value = true;
        }

        if (Symbols.Experimental.Value)
        {
            Esp32SdioSave = this.Config<bool>("ESP32_SDIO_SAVE")
                .Prompt("SDIO Slave")
                .Default(false)
                .Help("No yet implemented");
        }

        if (Symbols.Experimental.Value)
        {
            Esp32Sdmmc = this.Config<bool>("ESP32_SDMMC")
                .Prompt("SD/MMC card support")
                .Default(false)
                .Help("No yet implemented");
        }

        Esp32I2s = this.Config<bool>("ESP32_I2S")
            .Prompt("I2S (legacy implementation: read help)")
            .Help("This is a deprecated configuration symbol. Its kept for retrocompatibility only.\nUse \"CONFIG_ESPRESSIF_I2S\" instead.");
        if (Symbols.Esp32I2s.Value)
        {
            Symbols.I2s.Value = true;
        }

        if (Esp32I2s.Value)
        {
            Esp32I2s0 = this.Config<bool>("ESP32_I2S0")
                .Prompt("I2S 0")
                .Default(false);
            if (Symbols.Esp32I2s0.Value)
            {
                Symbols.ArchDma.Value = true;
                Symbols.EspressifGpioIrq.Value = true;
                Symbols.EspressifI2s0.Value = true;
            }

            if (Esp32I2s0.Value)
            {
                Esp32I2s0Rx = this.Config<bool>("ESP32_I2S0_RX")
                    .Prompt("Enable I2S receiver")
                    .Default(true)
                    .Help("Enable I2S receive logic");

                Esp32I2s0Tx = this.Config<bool>("ESP32_I2S0_TX")
                    .Prompt("Enable I2S transmitter")
                    .Default(true)
                    .Help("Enable I2S transmit logic");

                SelectedI2s0Role = this.Choice<I2s0Role>(choice =>
                {
                    choice.Prompt("I2S0 role");
                    choice.Default(I2s0Role.Master);
                    choice.Help("Selects the operation role of the I2S0.");

                    choice.Option(I2s0Role.Master, "ESP32_I2S0_ROLE_MASTER", "Master");

                    choice.Option(I2s0Role.Slave, "ESP32_I2S0_ROLE_SLAVE", "Slave");
                });

                SelectedBitWidth = this.Choice<BitWidth>(choice =>
                {
                    choice.Prompt("Bit width");
                    choice.Help("Selects the valid data bits per sample.\nNote that this option may be overwritten by the audio\naccording to the bit width of the file being played");

                    choice.Option(BitWidth.Value8bit, "ESP32_I2S0_DATA_BIT_WIDTH_8BIT", "8 bits");

                    choice.Option(BitWidth.Value16bit, "ESP32_I2S0_DATA_BIT_WIDTH_16BIT", "16 bits");

                    choice.Option(BitWidth.Value24bit, "ESP32_I2S0_DATA_BIT_WIDTH_24BIT", "24 bits");

                    choice.Option(BitWidth.Value32bit, "ESP32_I2S0_DATA_BIT_WIDTH_32BIT", "32 bits");
                });

                Esp32I2s0DataBitWidth = this.Config<int>("ESP32_I2S0_DATA_BIT_WIDTH")
                    .Default(8, when: () => SelectedBitWidth.Is(BitWidth.Value8bit))
                    .Default(16, when: () => SelectedBitWidth.Is(BitWidth.Value16bit))
                    .Default(24, when: () => SelectedBitWidth.Is(BitWidth.Value24bit))
                    .Default(32, when: () => SelectedBitWidth.Is(BitWidth.Value32bit));

                Esp32I2s0SampleRate = this.Config<int>("ESP32_I2S0_SAMPLE_RATE")
                    .Prompt("I2S0 sample rate")
                    .Default(44100)
                    .Range(static () => RuleValue.From("8000"), static () => RuleValue.From("48000"))
                    .Help("Selects the sample rate.\nNote that this option may be overwritten by the audio\naccording to the bit width of the file being played");

                Esp32I2s0Bclkpin = this.Config<int>("ESP32_I2S0_BCLKPIN")
                    .Prompt("I2S0 BCLK pin")
                    .Default(4)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("33"), when: () => SelectedI2s0Role.Is(I2s0Role.Master))
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("39"), when: () => SelectedI2s0Role.Is(I2s0Role.Slave));

                Esp32I2s0Wspin = this.Config<int>("ESP32_I2S0_WSPIN")
                    .Prompt("I2S0 WS pin")
                    .Default(5)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("33"), when: () => SelectedI2s0Role.Is(I2s0Role.Master))
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("39"), when: () => SelectedI2s0Role.Is(I2s0Role.Slave));

                if (Esp32I2s0Rx.Value)
                {
                    Esp32I2s0Dinpin = this.Config<int>("ESP32_I2S0_DINPIN")
                        .Prompt("I2S0 DIN pin")
                        .Default(19)
                        .Range(static () => RuleValue.From("0"), static () => RuleValue.From("39"));
                }

                if (Esp32I2s0Tx.Value)
                {
                    Esp32I2s0Doutpin = this.Config<int>("ESP32_I2S0_DOUTPIN")
                        .Prompt("I2S0 DOUT pin")
                        .Default(18)
                        .Range(static () => RuleValue.From("0"), static () => RuleValue.From("33"));
                }

                if (SelectedI2s0Role.Is(I2s0Role.Master))
                {
                    Esp32I2s0Mclk = this.Config<bool>("ESP32_I2S0_MCLK")
                        .Prompt("Enable I2S Master Clock")
                        .Default(false)
                        .Help("Enable I2S master clock");
                }

                if (Esp32I2s0Mclk.Value)
                {
                    SelectedI2s0MclkPin = this.Choice<I2s0MclkPin>(choice =>
                    {
                        choice.Prompt("I2S0 MCLK pin");
                        choice.Default(I2s0MclkPin.Gpio0);
                        choice.Help("Selects the pin to output master clock.");

                        choice.Option(I2s0MclkPin.Gpio0, "ESP32_I2S0_MCLKPIN_GPIO0", "GPIO0");

                        choice.Option(I2s0MclkPin.Gpio1, "ESP32_I2S0_MCLKPIN_GPIO1", "GPIO1 (U0TXD)");

                        choice.Option(I2s0MclkPin.Gpio3, "ESP32_I2S0_MCLKPIN_GPIO3", "GPIO3 [U0RXD]");
                    });
                }

                Esp32I2s0Mclkpin = this.Config<int>("ESP32_I2S0_MCLKPIN")
                    .Default(0)
                    .Default(0, when: () => SelectedI2s0MclkPin.Is(I2s0MclkPin.Gpio0))
                    .Default(1, when: () => SelectedI2s0MclkPin.Is(I2s0MclkPin.Gpio1))
                    .Default(3, when: () => SelectedI2s0MclkPin.Is(I2s0MclkPin.Gpio3));
            }

            Esp32I2s1 = this.Config<bool>("ESP32_I2S1")
                .Prompt("I2S 1")
                .Default(false);
            if (Symbols.Esp32I2s1.Value)
            {
                Symbols.ArchDma.Value = true;
                Symbols.EspressifGpioIrq.Value = true;
                Symbols.EspressifI2s1.Value = true;
            }

            if (Esp32I2s1.Value)
            {
                Esp32I2s1Rx = this.Config<bool>("ESP32_I2S1_RX")
                    .Prompt("Enable I2S receiver")
                    .Default(true)
                    .Help("Enable I2S receive logic");

                Esp32I2s1Tx = this.Config<bool>("ESP32_I2S1_TX")
                    .Prompt("Enable I2S transmitter")
                    .Default(true)
                    .Help("Enable I2S transmit logic");

                SelectedI2s1Role = this.Choice<I2s1Role>(choice =>
                {
                    choice.Prompt("I2S1 role");
                    choice.Default(I2s1Role.Master);
                    choice.Help("Selects the operation role of the I2S1.");

                    choice.Option(I2s1Role.Master, "ESP32_I2S1_ROLE_MASTER", "Master");

                    choice.Option(I2s1Role.Slave, "ESP32_I2S1_ROLE_SLAVE", "Slave");
                });

                SelectedBitWidth2 = this.Choice<BitWidth2>(choice =>
                {
                    choice.Prompt("Bit width");
                    choice.Help("Selects the valid data bits per sample.\nNote that this option may be overwritten by the audio\naccording to the bit width of the file being played");

                    choice.Option(BitWidth2.Value8bit, "ESP32_I2S1_DATA_BIT_WIDTH_8BIT", "8 bits");

                    choice.Option(BitWidth2.Value16bit, "ESP32_I2S1_DATA_BIT_WIDTH_16BIT", "16 bits");

                    choice.Option(BitWidth2.Value24bit, "ESP32_I2S1_DATA_BIT_WIDTH_24BIT", "24 bits");

                    choice.Option(BitWidth2.Value32bit, "ESP32_I2S1_DATA_BIT_WIDTH_32BIT", "32 bits");
                });

                Esp32I2s1DataBitWidth = this.Config<int>("ESP32_I2S1_DATA_BIT_WIDTH")
                    .Default(8, when: () => SelectedBitWidth2.Is(BitWidth2.Value8bit))
                    .Default(16, when: () => SelectedBitWidth2.Is(BitWidth2.Value16bit))
                    .Default(24, when: () => SelectedBitWidth2.Is(BitWidth2.Value24bit))
                    .Default(32, when: () => SelectedBitWidth2.Is(BitWidth2.Value32bit));

                Esp32I2s1SampleRate = this.Config<int>("ESP32_I2S1_SAMPLE_RATE")
                    .Prompt("I2S1 sample rate")
                    .Default(44100)
                    .Range(static () => RuleValue.From("8000"), static () => RuleValue.From("48000"))
                    .Help("Selects the sample rate.\nNote that this option may be overwritten by the audio\naccording to the bit width of the file being played");

                Esp32I2s1Bclkpin = this.Config<int>("ESP32_I2S1_BCLKPIN")
                    .Prompt("I2S1 BCLK pin")
                    .Default(22)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("33"), when: () => SelectedI2s1Role.Is(I2s1Role.Master))
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("39"), when: () => SelectedI2s1Role.Is(I2s1Role.Slave));

                Esp32I2s1Wspin = this.Config<int>("ESP32_I2S1_WSPIN")
                    .Prompt("I2S1 WS pin")
                    .Default(23)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("33"), when: () => SelectedI2s1Role.Is(I2s1Role.Master))
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("39"), when: () => SelectedI2s1Role.Is(I2s1Role.Slave));

                if (Esp32I2s1Rx.Value)
                {
                    Esp32I2s1Dinpin = this.Config<int>("ESP32_I2S1_DINPIN")
                        .Prompt("I2S1 DIN pin")
                        .Default(26)
                        .Range(static () => RuleValue.From("0"), static () => RuleValue.From("39"));
                }

                if (Esp32I2s1Tx.Value)
                {
                    Esp32I2s1Doutpin = this.Config<int>("ESP32_I2S1_DOUTPIN")
                        .Prompt("I2S1 DOUT pin")
                        .Default(25)
                        .Range(static () => RuleValue.From("0"), static () => RuleValue.From("33"));
                }

                if (SelectedI2s1Role.Is(I2s1Role.Master))
                {
                    Esp32I2s1Mclk = this.Config<bool>("ESP32_I2S1_MCLK")
                        .Prompt("Enable I2S Master Clock")
                        .Default(false)
                        .Help("Enable I2S master clock");
                }

                if (Esp32I2s1Mclk.Value)
                {
                    SelectedI2s1MclkPin = this.Choice<I2s1MclkPin>(choice =>
                    {
                        choice.Prompt("I2S1 MCLK pin");
                        choice.Default(I2s1MclkPin.Gpio0);
                        choice.Help("Selects the pin to output master clock.");

                        choice.Option(I2s1MclkPin.Gpio0, "ESP32_I2S1_MCLKPIN_GPIO0", "GPIO0");

                        choice.Option(I2s1MclkPin.Gpio1, "ESP32_I2S1_MCLKPIN_GPIO1", "GPIO1 (U0TXD)");

                        choice.Option(I2s1MclkPin.Gpio3, "ESP32_I2S1_MCLKPIN_GPIO3", "GPIO3 [U0RXD]");
                    });
                }

                Esp32I2s1Mclkpin = this.Config<int>("ESP32_I2S1_MCLKPIN")
                    .Default(0)
                    .Default(0, when: () => SelectedI2s1MclkPin.Is(I2s1MclkPin.Gpio0))
                    .Default(1, when: () => SelectedI2s1MclkPin.Is(I2s1MclkPin.Gpio1))
                    .Default(3, when: () => SelectedI2s1MclkPin.Is(I2s1MclkPin.Gpio3));
            }

            I2sDmadescNum = this.Config<int>("I2S_DMADESC_NUM")
                .Prompt("I2S DMA maximum number of descriptors")
                .Default(2)
                .Help("Configure the maximum number of out-link/in-link descriptors to\nbe chained for a I2S DMA transfer.");
        }

        Esp32Spi = this.Config<bool>("ESP32_SPI")
            .Default(false);

        Esp32Spiflash = this.Config<bool>("ESP32_SPIFLASH")
            .Prompt("SPI Flash")
            .Default(false);
        if (Symbols.Esp32Spiflash.Value)
        {
            Symbols.Mtd.Value = true;
            Symbols.MtdByteWrite.Value = true;
            Symbols.MtdPartition.Value = true;
            Symbols.EspressifSpiflash.Value = true;
        }

        Esp32Spi2 = this.Config<bool>("ESP32_SPI2")
            .Prompt("SPI 2")
            .Default(false);
        if (Symbols.Esp32Spi2.Value)
        {
            Symbols.Esp32Spi.Value = true;
            Symbols.EspressifGpioIrq.Value = true;
            Symbols.Spi.Value = true;
            Symbols.EspressifSpiPeriph.Value = true;
        }

        Esp32Spi3 = this.Config<bool>("ESP32_SPI3")
            .Prompt("SPI 3")
            .Default(false);
        if (Symbols.Esp32Spi3.Value)
        {
            Symbols.Esp32Spi.Value = true;
            Symbols.EspressifGpioIrq.Value = true;
            Symbols.Spi.Value = true;
            Symbols.EspressifSpiPeriph.Value = true;
        }

        Esp32Spiram = this.Config<bool>("ESP32_SPIRAM")
            .Prompt("SPI RAM")
            .Default(false);
        if (Symbols.Esp32Spiram.Value)
        {
            Symbols.ArchHaveHeap2.Value = true;
        }

        if (Esp32Spiram.Value && Symbols.Smp.Value)
        {
            SelectedHowDoesSpiramShareCache = this.Choice<HowDoesSpiramShareCache>(choice =>
            {
                choice.Prompt("How does SPIRAM share cache?");
                choice.Default(HowDoesSpiramShareCache.Evenodd);
                choice.Help("Selects the cache mode to CPU access the external memory.");

                choice.Option(HowDoesSpiramShareCache.Evenodd, "ESP32_MEMMAP_SPIRAM_CACHE_EVENODD", "Pro CPU uses even 32 byte ranges, App uses odd ones");

                choice.Option(HowDoesSpiramShareCache.Lowhigh, "ESP32_MEMMAP_SPIRAM_CACHE_LOWHIGH", "Pro CPU uses low 2MB ranges, App uses high ones");
            });
        }

        XtensaTimer1 = this.Config<bool>("XTENSA_TIMER1")
            .Prompt("Xtensa Timer 1")
            .Default(false);

        XtensaTimer2 = this.Config<bool>("XTENSA_TIMER2")
            .Prompt("Xtensa Timer 2")
            .Default(false);

        Esp32Timer0 = this.Config<bool>("ESP32_TIMER0")
            .Prompt("64-bit Timer 0 (Group 0 Timer 0)")
            .Default(false)
            .Help("Enables Timer");
        if (Symbols.Esp32Timer0.Value)
        {
            Symbols.Esp32Timer.Value = true;
        }

        Esp32Timer1 = this.Config<bool>("ESP32_TIMER1")
            .Prompt("64-bit Timer 1 (Group 0 Timer 1)")
            .Default(false)
            .Help("Enables Timer");
        if (Symbols.Esp32Timer1.Value)
        {
            Symbols.Esp32Timer.Value = true;
        }

        Esp32Timer2 = this.Config<bool>("ESP32_TIMER2")
            .Prompt("64-bit Timer 2 (Group 1 Timer 0)")
            .Default(false)
            .Help("Enables Timer");
        if (Symbols.Esp32Timer2.Value)
        {
            Symbols.Esp32Timer.Value = true;
        }

        Esp32Timer3 = this.Config<bool>("ESP32_TIMER3")
            .Prompt("64-bit Timer 3 (Group 1 Timer 1)")
            .Default(false)
            .Help("Enables Timer");
        if (Symbols.Esp32Timer3.Value)
        {
            Symbols.Esp32Timer.Value = true;
        }

        Esp32Mwdt0 = this.Config<bool>("ESP32_MWDT0")
            .Prompt("Main System Watchdog Timer (Group 0)")
            .Default(false)
            .Help("Includes MWDT0. This watchdog timer is part of the Group 0\ntimer submodule.");
        if (Symbols.Esp32Mwdt0.Value)
        {
            Symbols.Esp32Wdt.Value = true;
        }

        Esp32Mwdt1 = this.Config<bool>("ESP32_MWDT1")
            .Prompt("Main System Watchdog Timer (Group 1)")
            .Default(false)
            .Help("Includes MWDT1. This watchdog timer is part of the Group 0\ntimer submodule.");
        if (Symbols.Esp32Mwdt1.Value)
        {
            Symbols.Esp32Wdt.Value = true;
        }

        Esp32Rwdt = this.Config<bool>("ESP32_RWDT")
            .Prompt("RTC Watchdog Timer")
            .Default(false)
            .Help("Includes RWDT. This watchdog timer is from the RTC module.\nWhen it is selected, if the developer sets it to reset on expiration\nit will reset Main System and the RTC module. If you don't want\nto have the RTC module reset, please, use the Timers' Module WDTs.\nThey will only reset Main System.");
        if (Symbols.Esp32Rwdt.Value)
        {
            Symbols.Esp32Wdt.Value = true;
            Symbols.Esp32RtcioIrq.Value = true;
        }

        Esp32Rtc = this.Config<bool>("ESP32_RTC")
            .Prompt("Real Time Clock (RTC)")
            .Default(true);

        Esp32Uart0 = this.Config<bool>("ESP32_UART0")
            .Prompt("UART 0")
            .Default(false);
        if (Symbols.Esp32Uart0.Value)
        {
            Symbols.Esp32Uart.Value = true;
            Symbols.Uart0Serialdriver.Value = true;
            Symbols.ArchHaveSerialTermios.Value = true;
        }

        Esp32Uart1 = this.Config<bool>("ESP32_UART1")
            .Prompt("UART 1")
            .Default(false);
        if (Symbols.Esp32Uart1.Value)
        {
            Symbols.Esp32Uart.Value = true;
            Symbols.Uart1Serialdriver.Value = true;
            Symbols.ArchHaveSerialTermios.Value = true;
        }

        Esp32Uart2 = this.Config<bool>("ESP32_UART2")
            .Prompt("UART 2")
            .Default(false);
        if (Symbols.Esp32Uart2.Value)
        {
            Symbols.Esp32Uart.Value = true;
            Symbols.Uart2Serialdriver.Value = true;
            Symbols.ArchHaveSerialTermios.Value = true;
        }

        Esp32I2c0 = this.Config<bool>("ESP32_I2C0")
            .Prompt("I2C 0")
            .Default(false);
        if (Symbols.Esp32I2c0.Value)
        {
            Symbols.Esp32I2c.Value = true;
        }

        Esp32I2c1 = this.Config<bool>("ESP32_I2C1")
            .Prompt("I2C 1")
            .Default(false);
        if (Symbols.Esp32I2c1.Value)
        {
            Symbols.Esp32I2c.Value = true;
        }

        if (Symbols.Esp32I2c0MasterMode.Value || Symbols.Esp32I2c1MasterMode.Value)
        {
            Esp32I2cPeriphMasterMode = this.Config<bool>("ESP32_I2C_PERIPH_MASTER_MODE")
                .Default(false);
            if (Symbols.Esp32I2cPeriphMasterMode.Value)
            {
                Symbols.EspressifI2cPeriphMasterMode.Value = true;
            }
        }

        if (Symbols.Esp32I2c0SlaveMode.Value || Symbols.Esp32I2c1SlaveMode.Value)
        {
            Esp32I2cPeriphSlaveMode = this.Config<bool>("ESP32_I2C_PERIPH_SLAVE_MODE")
                .Default(false);
            if (Symbols.Esp32I2cPeriphSlaveMode.Value)
            {
                Symbols.EspressifI2cPeriphSlaveMode.Value = true;
                if (Symbols.Esp32I2c0SlaveMode.Value)
                {
                    Symbols.EspressifI2c0Slave.Value = true;
                }
                if (Symbols.Esp32I2c1SlaveMode.Value)
                {
                    Symbols.EspressifI2c1Slave.Value = true;
                }
            }
        }

        if (Esp32I2c0.Value)
        {
            SelectedEsp32I2c0Mode = this.Choice<Esp32I2c0Mode>("ESP32_I2C0_MODE", choice =>
            {
                choice.Prompt("I2C0 Mode");
                choice.Default(Esp32I2c0Mode.MasterMode);

                choice.Option(Esp32I2c0Mode.MasterMode, "ESP32_I2C0_MASTER_MODE", "I2C0 Master Mode");
                if (choice.Is(Esp32I2c0Mode.MasterMode))
                {
                    Symbols.Esp32I2cPeriphMasterMode.Value = true;
                }

                choice.Option(Esp32I2c0Mode.SlaveMode, "ESP32_I2C0_SLAVE_MODE", "I2C0 Slave Mode");
                if (choice.Is(Esp32I2c0Mode.SlaveMode))
                {
                    Symbols.I2cSlave.Value = true;
                    Symbols.I2cSlaveDriver.Value = true;
                    Symbols.Esp32I2cPeriphSlaveMode.Value = true;
                }
            });
        }

        if (Esp32I2c1.Value)
        {
            SelectedEsp32I2c1Mode = this.Choice<Esp32I2c1Mode>("ESP32_I2C1_MODE", choice =>
            {
                choice.Prompt("I2C1 Mode");
                choice.Default(Esp32I2c1Mode.MasterMode);

                choice.Option(Esp32I2c1Mode.MasterMode, "ESP32_I2C1_MASTER_MODE", "I2C1 Master Mode");
                if (choice.Is(Esp32I2c1Mode.MasterMode))
                {
                    Symbols.Esp32I2cPeriphMasterMode.Value = true;
                }

                choice.Option(Esp32I2c1Mode.SlaveMode, "ESP32_I2C1_SLAVE_MODE", "I2C1 Slave Mode");
                if (choice.Is(Esp32I2c1Mode.SlaveMode))
                {
                    Symbols.I2cSlave.Value = true;
                    Symbols.I2cSlaveDriver.Value = true;
                    Symbols.Esp32I2cPeriphSlaveMode.Value = true;
                }
            });
        }

        Esp32Twai0 = this.Config<bool>("ESP32_TWAI0")
            .Prompt("TWAI (CAN) 0")
            .Default(false);
        if (Symbols.Esp32Twai0.Value)
        {
            Symbols.Esp32Twai.Value = true;
        }

        Esp32AesAccelerator = this.Config<bool>("ESP32_AES_ACCELERATOR")
            .Prompt("AES Accelerator")
            .Default(false);

        Esp32ShaAccelerator = this.Config<bool>("ESP32_SHA_ACCELERATOR")
            .Prompt("SHA Accelerator")
            .Default(false)
            .Help("Enable ESP32 SHA accelerator support.");

        if (Symbols.Experimental.Value)
        {
            Esp32Pid = this.Config<bool>("ESP32_PID")
                .Prompt("PID Controller")
                .Default(false);
            if (Symbols.Esp32Pid.Value)
            {
                Symbols.ArchUseMpu.Value = true;
                if (Symbols.BuildProtected.Value)
                {
                    Symbols.XtensaHaveGeneralExceptionHooks.Value = true;
                }
                if (Symbols.BuildProtected.Value)
                {
                    Symbols.XtensaHaveWindowExceptionHooks.Value = true;
                }
            }
        }
    }
}

internal sealed class Esp32InterruptConfigurationMenu : Menu
{
    public Config<bool> Esp32IramIsrDebug { get; private set; } = null!;

    internal Esp32InterruptConfigurationMenu() : base("Interrupt Configuration")
    {
        Esp32IramIsrDebug = this.Config<bool>("ESP32_IRAM_ISR_DEBUG")
            .Prompt("Enable debugging of the IRAM-enabled interrupts")
            .Default(false)
            .Help("This option enables keeping track of the IRAM-enabled interrupts by\nregistering its execution when non-IRAM interrupts are disabled. It\nkeeps track of the IRQ executed and register how many times since\nboot it was executed.\n\nThis option is kept for backwards compatibility and automatically\nselects CONFIG_ESPRESSIF_IRAM_ISR_DEBUG.");
        if (Symbols.Esp32IramIsrDebug.Value)
        {
            Symbols.EspressifIramIsrDebug.Value = true;
        }
    }
}

internal sealed class Esp32MemoryConfigurationMenu : Menu
{
    public enum Esp32SpiramHeap { CommonHeap, UserHeap }
    public Config<int> Esp32BtReserveDram { get; private set; } = null!;
    public Config<int> Esp32TracememReserveDram { get; private set; } = null!;
    public Config<int> Esp32UlpCoprocReserveMem { get; private set; } = null!;
    public Choice<Esp32SpiramHeap> SelectedEsp32SpiramHeap { get; private set; } = null!;
    public Config<bool> Esp32ImmHeap { get; private set; } = null!;
    public Config<bool> Esp32RtcHeap { get; private set; } = null!;
    public Config<bool> Esp32IramHeap { get; private set; } = null!;
    public Config<bool> Esp32DontUseRomLibc { get; private set; } = null!;

    internal Esp32MemoryConfigurationMenu() : base("Memory Configuration")
    {
        Esp32BtReserveDram = this.Config<int>("ESP32_BT_RESERVE_DRAM")
            .Prompt("Reserved BT DRAM")
            .Default(0, when: static () => !Symbols.EspressifBle.Value)
            .Default(65536, when: static () => Symbols.EspressifBle.Value);

        Esp32TracememReserveDram = this.Config<int>("ESP32_TRACEMEM_RESERVE_DRAM")
            .Prompt("Reserved trace memory DRAM")
            .Default(0);

        Esp32UlpCoprocReserveMem = this.Config<int>("ESP32_ULP_COPROC_RESERVE_MEM")
            .Prompt("Reserved ULP co-processor DRAM")
            .Default(0);

        this.Comment("Additional Heaps");

        if (Symbols.Esp32Spiram.Value)
        {
            SelectedEsp32SpiramHeap = this.Choice<Esp32SpiramHeap>("ESP32_SPIRAM_HEAP", choice =>
            {
                choice.Prompt("SPI RAM heap function");
                choice.Default(Esp32SpiramHeap.CommonHeap, when: static () => Symbols.BuildFlat.Value);
                choice.Default(Esp32SpiramHeap.UserHeap, when: static () => Symbols.BuildProtected.Value);
                choice.Help("Select how the SPI RAM will be used as heap.");

                choice.Option(Esp32SpiramHeap.CommonHeap, "ESP32_SPIRAM_COMMON_HEAP", "Additional region to kernel heap");

                choice.Option(Esp32SpiramHeap.UserHeap, "ESP32_SPIRAM_USER_HEAP", "Separated userspace heap");
                if (choice.Is(Esp32SpiramHeap.UserHeap))
                {
                    Symbols.MmKernelHeap.Value = true;
                    if (Symbols.BuildProtected.Value)
                    {
                        Symbols.Esp32UserDataExtmem.Value = true;
                    }
                }
            });
        }

        if (SelectedEsp32SpiramHeap.Is(Esp32SpiramHeap.CommonHeap))
        {
            Esp32ImmHeap = this.Config<bool>("ESP32_IMM_HEAP")
                .Prompt("Reserve part of DRAM as a separate heap")
                .Default(false);
            if (Symbols.Esp32ImmHeap.Value)
            {
                Symbols.XtensaImemUseSeparateHeap.Value = true;
            }
        }

        Esp32RtcHeap = this.Config<bool>("ESP32_RTC_HEAP")
            .Prompt("Use the RTC memory as a separate heap")
            .Default(false);
        if (Symbols.Esp32RtcHeap.Value)
        {
            Symbols.ArchHaveExtraHeaps.Value = true;
        }

        Esp32IramHeap = this.Config<bool>("ESP32_IRAM_HEAP")
            .Prompt("Use the rest of IRAM as a separate heap")
            .Default(false);
        if (Symbols.Esp32IramHeap.Value)
        {
            Symbols.ArchHaveExtraHeaps.Value = true;
            Symbols.LibcArchAtomic.Value = true;
            Symbols.ArchUseTextHeap.Value = true;
        }

        Esp32DontUseRomLibc = this.Config<bool>("ESP32_DONT_USE_ROM_LIBC")
            .Prompt("Don't use ROM libc functions")
            .Default(false)
            .Help("If enabled, NuttX libc will be used instead of ROM newlib\nfunctions (strdup, strndup, atoi, etc.).\n\nThis is required when using flat build with USER_HEAP mode\nto avoid heap allocation issues with ROM strdup.");
    }
}

internal sealed class Esp32UartConfigurationMenu : Menu
{
    public enum UartWithExclusiveDma { Uart0Exc, Uart1Exc, Uart2Exc }
    public Config<bool> Esp32Uart0Rs485 { get; private set; } = null!;
    public Config<int> Esp32Uart0Rs485DirPin { get; private set; } = null!;
    public Config<int> Esp32Uart0Rs485DirPolarity { get; private set; } = null!;
    public Config<int> Esp32Uart0Txpin { get; private set; } = null!;
    public Config<int> Esp32Uart0Rxpin { get; private set; } = null!;
    public Config<int> Esp32Uart0Rtspin { get; private set; } = null!;
    public Config<int> Esp32Uart0Ctspin { get; private set; } = null!;
    public Config<bool> Esp32Uart0Txdma { get; private set; } = null!;
    public Config<bool> Esp32Uart1Rs485 { get; private set; } = null!;
    public Config<int> Esp32Uart1Rs485DirPin { get; private set; } = null!;
    public Config<int> Esp32Uart1Rs485DirPolarity { get; private set; } = null!;
    public Config<int> Esp32Uart1Txpin { get; private set; } = null!;
    public Config<int> Esp32Uart1Rxpin { get; private set; } = null!;
    public Config<int> Esp32Uart1Rtspin { get; private set; } = null!;
    public Config<int> Esp32Uart1Ctspin { get; private set; } = null!;
    public Config<bool> Esp32Uart1Txdma { get; private set; } = null!;
    public Config<bool> Esp32Uart2Rs485 { get; private set; } = null!;
    public Config<int> Esp32Uart2Rs485DirPin { get; private set; } = null!;
    public Config<int> Esp32Uart2Rs485DirPolarity { get; private set; } = null!;
    public Config<int> Esp32Uart2Txpin { get; private set; } = null!;
    public Config<int> Esp32Uart2Rxpin { get; private set; } = null!;
    public Config<int> Esp32Uart2Rtspin { get; private set; } = null!;
    public Config<int> Esp32Uart2Ctspin { get; private set; } = null!;
    public Config<bool> Esp32Uart2Txdma { get; private set; } = null!;
    public Choice<UartWithExclusiveDma> SelectedUartWithExclusiveDma { get; private set; } = null!;
    public Config<int> UartDmadescNum { get; private set; } = null!;

    internal Esp32UartConfigurationMenu() : base("UART Configuration")
    {
        if (Symbols.Esp32Uart0.Value)
        {
            Esp32Uart0Rs485 = this.Config<bool>("ESP32_UART0_RS485")
                .Prompt("RS-485 on UART0")
                .Default(false)
                .Help("Enable RS-485 interface on UART0. Your board config will have to\nprovide GPIO_UART0_RS485_DIR pin definition. Currently it cannot be\nused with UART0_RXDMA.");

            if (Esp32Uart0Rs485.Value)
            {
                Esp32Uart0Rs485DirPin = this.Config<int>("ESP32_UART0_RS485_DIR_PIN")
                    .Prompt("UART0 RS-485 DIR pin")
                    .Default(4)
                    .Range(static () => RuleValue.From("1"), static () => RuleValue.From("39"))
                    .Help("DIR pin for RS-485 on UART0. This pin will control the RS485 enable\nTX of the RS485 transceiver.");
            }

            if (Esp32Uart0Rs485.Value)
            {
                Esp32Uart0Rs485DirPolarity = this.Config<int>("ESP32_UART0_RS485_DIR_POLARITY")
                    .Prompt("UART0 RS-485 DIR pin polarity")
                    .Default(1)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                    .Help("Polarity of DIR pin for RS-485 on UART0. Set to state on DIR pin which\nenables TX (0 - low / nTXEN, 1 - high / TXEN).");
            }

            Esp32Uart0Txpin = this.Config<int>("ESP32_UART0_TXPIN")
                .Prompt("UART0 Tx Pin")
                .Default(1)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("39"));

            Esp32Uart0Rxpin = this.Config<int>("ESP32_UART0_RXPIN")
                .Prompt("UART0 Rx Pin")
                .Default(3)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("39"));

            if (Symbols.SerialIflowcontrol.Value)
            {
                Esp32Uart0Rtspin = this.Config<int>("ESP32_UART0_RTSPIN")
                    .Prompt("UART0 RTS Pin")
                    .Default(22)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("39"));
            }

            if (Symbols.SerialOflowcontrol.Value)
            {
                Esp32Uart0Ctspin = this.Config<int>("ESP32_UART0_CTSPIN")
                    .Prompt("UART0 CTS Pin")
                    .Default(23)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("39"));
            }

            if (Symbols.Experimental.Value)
            {
                Esp32Uart0Txdma = this.Config<bool>("ESP32_UART0_TXDMA")
                    .Prompt("Enable UART0 TX DMA")
                    .Help("Due to a hardware bug on the DMA used by the UART\nonly TX DMA can be used. RX DMA is not available.\nAnd when TX DMA is working, RX can't work properly, even\nwithout using DMA.\nSo, it's not possible to have full duplex when TX DMA is enabled\nand for not losing RX data it's recommended to implement the use\nof flow control while a TX DMA transfer is ongoing.");
                if (Symbols.Esp32Uart0Txdma.Value)
                {
                    Symbols.ArchDma.Value = true;
                    Symbols.Uart0Txdma.Value = true;
                    if (Symbols.Esp32SpiramCommonHeap.Value)
                    {
                        Symbols.Esp32ImmHeap.Value = true;
                    }
                }
            }
        }

        if (Symbols.Esp32Uart1.Value)
        {
            Esp32Uart1Rs485 = this.Config<bool>("ESP32_UART1_RS485")
                .Prompt("RS-485 on UART1")
                .Default(false)
                .Help("Enable RS-485 interface on UART1. Your board config will have to\nprovide GPIO_UART1_RS485_DIR pin definition. Currently it cannot be\nused with UART1_RXDMA.");

            if (Esp32Uart1Rs485.Value)
            {
                Esp32Uart1Rs485DirPin = this.Config<int>("ESP32_UART1_RS485_DIR_PIN")
                    .Prompt("UART1 RS-485 DIR pin")
                    .Default(14)
                    .Range(static () => RuleValue.From("1"), static () => RuleValue.From("39"))
                    .Help("DIR pin for RS-485 on UART1. This pin will control the RS485 enable\nTX of the RS485 transceiver.");
            }

            if (Esp32Uart1Rs485.Value)
            {
                Esp32Uart1Rs485DirPolarity = this.Config<int>("ESP32_UART1_RS485_DIR_POLARITY")
                    .Prompt("UART1 RS-485 DIR pin polarity")
                    .Default(1)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                    .Help("Polarity of DIR pin for RS-485 on UART1. Set to state on DIR pin which\nenables TX (0 - low / nTXEN, 1 - high / TXEN).");
            }

            Esp32Uart1Txpin = this.Config<int>("ESP32_UART1_TXPIN")
                .Prompt("UART1 Tx Pin")
                .Default(10)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("39"));

            Esp32Uart1Rxpin = this.Config<int>("ESP32_UART1_RXPIN")
                .Prompt("UART1 Rx Pin")
                .Default(9)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("39"));

            if (Symbols.SerialIflowcontrol.Value)
            {
                Esp32Uart1Rtspin = this.Config<int>("ESP32_UART1_RTSPIN")
                    .Prompt("UART1 RTS Pin")
                    .Default(11)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("39"));
            }

            if (Symbols.SerialOflowcontrol.Value)
            {
                Esp32Uart1Ctspin = this.Config<int>("ESP32_UART1_CTSPIN")
                    .Prompt("UART1 CTS Pin")
                    .Default(6)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("39"));
            }

            if (Symbols.Experimental.Value)
            {
                Esp32Uart1Txdma = this.Config<bool>("ESP32_UART1_TXDMA")
                    .Prompt("Enable UART1 TX DMA")
                    .Help("Due to a hardware bug on the DMA used by the UART\nonly TX DMA can be used. RX DMA is not available.\nAnd when TX DMA is working, RX can't work properly, even\nwithout using DMA.\nSo, it's not possible to have full duplex when TX DMA is enabled\nand for not losing rx data it's recommended to implement the use\nof flow control while a TX DMA transfer is ongoing.");
                if (Symbols.Esp32Uart1Txdma.Value)
                {
                    Symbols.ArchDma.Value = true;
                    Symbols.Uart1Txdma.Value = true;
                    if (Symbols.Esp32SpiramCommonHeap.Value)
                    {
                        Symbols.Esp32ImmHeap.Value = true;
                    }
                }
            }
        }

        if (Symbols.Esp32Uart2.Value)
        {
            Esp32Uart2Rs485 = this.Config<bool>("ESP32_UART2_RS485")
                .Prompt("RS-485 on UART2")
                .Default(false)
                .Help("Enable RS-485 interface on UART2. Your board config will have to\nprovide GPIO_UART2_RS485_DIR pin definition. Currently it cannot be\nused with UART2_RXDMA.");

            if (Esp32Uart2Rs485.Value)
            {
                Esp32Uart2Rs485DirPin = this.Config<int>("ESP32_UART2_RS485_DIR_PIN")
                    .Prompt("UART2 RS-485 DIR pin")
                    .Default(18)
                    .Range(static () => RuleValue.From("1"), static () => RuleValue.From("39"))
                    .Help("DIR pin for RS-485 on UART2. This pin will control the RS485 enable\nTX of the RS485 transceiver.");
            }

            if (Esp32Uart2Rs485.Value)
            {
                Esp32Uart2Rs485DirPolarity = this.Config<int>("ESP32_UART2_RS485_DIR_POLARITY")
                    .Prompt("UART2 RS-485 DIR pin polarity")
                    .Default(1)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                    .Help("Polarity of DIR pin for RS-485 on UART2. Set to state on DIR pin which\nenables TX (0 - low / nTXEN, 1 - high / TXEN).");
            }

            Esp32Uart2Txpin = this.Config<int>("ESP32_UART2_TXPIN")
                .Prompt("UART2 Tx Pin")
                .Default(19)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("39"));

            Esp32Uart2Rxpin = this.Config<int>("ESP32_UART2_RXPIN")
                .Prompt("UART2 Rx Pin")
                .Default(18)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("39"));

            if (Symbols.SerialIflowcontrol.Value)
            {
                Esp32Uart2Rtspin = this.Config<int>("ESP32_UART2_RTSPIN")
                    .Prompt("UART2 RTS Pin")
                    .Default(7)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("39"));
            }

            if (Symbols.SerialOflowcontrol.Value)
            {
                Esp32Uart2Ctspin = this.Config<int>("ESP32_UART2_CTSPIN")
                    .Prompt("UART2 CTS Pin")
                    .Default(8)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("39"));
            }

            if (Symbols.Experimental.Value)
            {
                Esp32Uart2Txdma = this.Config<bool>("ESP32_UART2_TXDMA")
                    .Prompt("Enable UART2 TX DMA")
                    .Help("Due to a hardware bug on the DMA used by the UART\nonly TX DMA can be used. RX DMA is not available.\nAnd when TX DMA is working, RX can't work properly simultaneously, even\nwithout using DMA.\nSo, it's not possible to have full duplex when TX DMA is enabled\nand for not losing rx data it's recommended to implement the use\nof flow control while a TX DMA transfer is ongoing.");
                if (Symbols.Esp32Uart2Txdma.Value)
                {
                    Symbols.ArchDma.Value = true;
                    Symbols.Uart2Txdma.Value = true;
                    if (Symbols.Esp32SpiramCommonHeap.Value)
                    {
                        Symbols.Esp32ImmHeap.Value = true;
                    }
                }
            }
        }

        if (Esp32Uart0Txdma.Value && Esp32Uart1Txdma.Value && Esp32Uart2Txdma.Value)
        {
            SelectedUartWithExclusiveDma = this.Choice<UartWithExclusiveDma>(choice =>
            {
                choice.Prompt("UART with exclusive DMA");
                choice.Default(UartWithExclusiveDma.Uart0Exc);
                choice.Help("The three UARTs from ESP32 share 2 DMA channels.\nSelect which UART should have exclusive access to\na DMA channel.");

                choice.Option(UartWithExclusiveDma.Uart0Exc, "ESP32_UART0_EXC", "UART 0");

                choice.Option(UartWithExclusiveDma.Uart1Exc, "ESP32_UART1_EXC", "UART 1");

                choice.Option(UartWithExclusiveDma.Uart2Exc, "ESP32_UART2_EXC", "UART 2");
            });
        }

        if (Symbols.SerialTxdma.Value)
        {
            UartDmadescNum = this.Config<int>("UART_DMADESC_NUM")
                .Prompt("UART DMA descriptor list size")
                .Default(2);
        }
    }
}

internal sealed class Esp32I2cConfigurationMenu : Menu
{
    public Config<int> Esp32I2c0Sclpin { get; private set; } = null!;
    public Config<int> Esp32I2c0Sdapin { get; private set; } = null!;
    public Config<int> Esp32I2c1Sclpin { get; private set; } = null!;
    public Config<int> Esp32I2c1Sdapin { get; private set; } = null!;
    public Config<int> Esp32I2ctimeosec { get; private set; } = null!;
    public Config<int> Esp32I2ctimeoms { get; private set; } = null!;

    internal Esp32I2cConfigurationMenu() : base("I2C Configuration")
    {
        if (Symbols.Esp32I2c0.Value)
        {
            Esp32I2c0Sclpin = this.Config<int>("ESP32_I2C0_SCLPIN")
                .Prompt("I2C0 SCL Pin")
                .Default(22)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("39"));

            Esp32I2c0Sdapin = this.Config<int>("ESP32_I2C0_SDAPIN")
                .Prompt("I2C0 SDA Pin")
                .Default(23)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("39"));
        }

        if (Symbols.Esp32I2c1.Value)
        {
            Esp32I2c1Sclpin = this.Config<int>("ESP32_I2C1_SCLPIN")
                .Prompt("I2C1 SCL Pin")
                .Default(26)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("39"));

            Esp32I2c1Sdapin = this.Config<int>("ESP32_I2C1_SDAPIN")
                .Prompt("I2C1 SDA Pin")
                .Default(25)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("39"));
        }

        if (Symbols.Esp32I2cPeriphMasterMode.Value)
        {
            Esp32I2ctimeosec = this.Config<int>("ESP32_I2CTIMEOSEC")
                .Prompt("Timeout seconds")
                .Default(0);
        }

        if (Symbols.Esp32I2cPeriphMasterMode.Value)
        {
            Esp32I2ctimeoms = this.Config<int>("ESP32_I2CTIMEOMS")
                .Prompt("Timeout milliseconds")
                .Default(500);
        }
    }
}

internal sealed class Esp32TwaiDriverOptionsMenu : Menu
{
    public Config<int> Esp32Twai0Txpin { get; private set; } = null!;
    public Config<int> Esp32Twai0Rxpin { get; private set; } = null!;
    public Config<int> Esp32Twai0Bitrate { get; private set; } = null!;
    public Config<int> Esp32Twai0Samplep { get; private set; } = null!;
    public Config<int> Esp32Twai0Sjw { get; private set; } = null!;
    public Config<bool> Esp32Twai0Sam { get; private set; } = null!;
    public Config<bool> Esp32TwaiRegdebug { get; private set; } = null!;

    internal Esp32TwaiDriverOptionsMenu() : base("TWAI driver options")
    {
        if (Symbols.Esp32Twai0.Value)
        {
            Esp32Twai0Txpin = this.Config<int>("ESP32_TWAI0_TXPIN")
                .Prompt("TWAI0 TX Pin")
                .Default(21);

            Esp32Twai0Rxpin = this.Config<int>("ESP32_TWAI0_RXPIN")
                .Prompt("TWAI0 RX Pin")
                .Default(22);

            Esp32Twai0Bitrate = this.Config<int>("ESP32_TWAI0_BITRATE")
                .Prompt("TWAI0 bitrate")
                .Default(1000000)
                .Help("TWAI0 bit rate.  Required if ESP32_TWAI0 is defined.");

            Esp32Twai0Samplep = this.Config<int>("ESP32_TWAI0_SAMPLEP")
                .Prompt("TWAI0 sample point")
                .Default(80)
                .Help("TWAI0 sample point location as a percent value.  Required\nif ESP32_TWAI0 is defined.");

            Esp32Twai0Sjw = this.Config<int>("ESP32_TWAI0_SJW")
                .Prompt("TWAI0 synchronization jump width")
                .Default(3)
                .Help("SJW limits the number of Time Quanta corrections during bit\nResynchronization. Default: 3");

            Esp32Twai0Sam = this.Config<bool>("ESP32_TWAI0_SAM")
                .Prompt("TWAI0 sampling")
                .Default(false)
                .Help("The bus is sampled 3 times (recommended for low to medium speed buses\nto spikes on the bus-line).");
        }

        if (Symbols.DebugCanInfo.Value)
        {
            Esp32TwaiRegdebug = this.Config<bool>("ESP32_TWAI_REGDEBUG")
                .Prompt("TWAI register level debug")
                .Default(false)
                .Help("Output detailed register-level TWAI debug information. Requires also\nCONFIG_DEBUG_CAN_INFO.");
        }
    }
}

internal sealed class Esp32SpiConfigurationMenu : Menu
{
    public enum Esp32Spi2MasterIo { Rw, Ro, Wo }
    public enum Esp32Spi2SlaveIo { Rw, Ro, Wo }
    public enum Esp32Spi3MasterIo { Rw, Ro, Wo }
    public enum Esp32Spi3SlaveIo { Rw, Ro, Wo }
    public Config<bool> Esp32SpiSwcs { get; private set; } = null!;
    public Config<bool> Esp32SpiUdcs { get; private set; } = null!;
    public Config<bool> Esp32Spi2Dma { get; private set; } = null!;
    public Config<bool> Esp32Spi3Dma { get; private set; } = null!;
    public Config<int> SpiDmadescNum { get; private set; } = null!;
    public Config<int> SpiSlaveBufsize { get; private set; } = null!;
    public Config<int> Esp32SpiDmathreshold { get; private set; } = null!;
    public Config<int> Esp32Spi2Cspin { get; private set; } = null!;
    public Config<int> Esp32Spi2Clkpin { get; private set; } = null!;
    public Config<int> Esp32Spi2Mosipin { get; private set; } = null!;
    public Config<int> Esp32Spi2Misopin { get; private set; } = null!;
    public Choice<Esp32Spi2MasterIo> SelectedEsp32Spi2MasterIo { get; private set; } = null!;
    public Choice<Esp32Spi2SlaveIo> SelectedEsp32Spi2SlaveIo { get; private set; } = null!;
    public Config<int> Esp32Spi3Cspin { get; private set; } = null!;
    public Config<int> Esp32Spi3Clkpin { get; private set; } = null!;
    public Config<int> Esp32Spi3Mosipin { get; private set; } = null!;
    public Config<int> Esp32Spi3Misopin { get; private set; } = null!;
    public Choice<Esp32Spi3MasterIo> SelectedEsp32Spi3MasterIo { get; private set; } = null!;
    public Choice<Esp32Spi3SlaveIo> SelectedEsp32Spi3SlaveIo { get; private set; } = null!;

    internal Esp32SpiConfigurationMenu() : base("SPI Configuration")
    {
        Esp32SpiSwcs = this.Config<bool>("ESP32_SPI_SWCS")
            .Prompt("SPI software CS")
            .Default(true)
            .Help("Use SPI software CS.");

        if (Esp32SpiSwcs.Value)
        {
            Esp32SpiUdcs = this.Config<bool>("ESP32_SPI_UDCS")
                .Prompt("User defined CS")
                .Default(false)
                .Help("Use user defined CS.");
        }

        if (Symbols.Esp32Spi2.Value)
        {
            Esp32Spi2Dma = this.Config<bool>("ESP32_SPI2_DMA")
                .Prompt("SPI2 use DMA")
                .Default(true);
            if (Symbols.Esp32Spi2Dma.Value)
            {
                Symbols.ArchDma.Value = true;
                if (Symbols.Esp32SpiramCommonHeap.Value)
                {
                    Symbols.Esp32ImmHeap.Value = true;
                }
            }
        }

        if (Symbols.Esp32Spi3.Value)
        {
            Esp32Spi3Dma = this.Config<bool>("ESP32_SPI3_DMA")
                .Prompt("SPI3 use DMA")
                .Default(true);
            if (Symbols.Esp32Spi3Dma.Value)
            {
                Symbols.ArchDma.Value = true;
                if (Symbols.Esp32SpiramCommonHeap.Value)
                {
                    Symbols.Esp32ImmHeap.Value = true;
                }
            }
        }

        SpiDmadescNum = this.Config<int>("SPI_DMADESC_NUM")
            .Prompt("SPI master DMA description number")
            .Default(2);

        if (Symbols.SpiSlave.Value)
        {
            SpiSlaveBufsize = this.Config<int>("SPI_SLAVE_BUFSIZE")
                .Prompt("SPI slave buffer size")
                .Default(2048);
        }

        if (Esp32Spi2Dma.Value || Esp32Spi3Dma.Value)
        {
            Esp32SpiDmathreshold = this.Config<int>("ESP32_SPI_DMATHRESHOLD")
                .Prompt("SPI DMA threshold")
                .Default(64)
                .Help("When SPI DMA is enabled, DMA transfers whose size are below the\ndefined threshold will be performed by polling logic.");
        }

        if (Symbols.Esp32Spi2.Value)
        {
            Esp32Spi2Cspin = this.Config<int>("ESP32_SPI2_CSPIN")
                .Prompt("SPI2 CS Pin")
                .Default(15)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("39"));

            Esp32Spi2Clkpin = this.Config<int>("ESP32_SPI2_CLKPIN")
                .Prompt("SPI2 CLK Pin")
                .Default(14)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("39"));

            Esp32Spi2Mosipin = this.Config<int>("ESP32_SPI2_MOSIPIN")
                .Prompt("SPI2 MOSI Pin")
                .Default(13)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("39"));

            Esp32Spi2Misopin = this.Config<int>("ESP32_SPI2_MISOPIN")
                .Prompt("SPI2 MISO Pin")
                .Default(12)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("39"));

            SelectedEsp32Spi2MasterIo = this.Choice<Esp32Spi2MasterIo>("ESP32_SPI2_MASTER_IO", choice =>
            {
                choice.Prompt("SPI2 master I/O mode");
                choice.Default(Esp32Spi2MasterIo.Rw);

                choice.Option(Esp32Spi2MasterIo.Rw, "ESP32_SPI2_MASTER_IO_RW", "Read & Write");

                choice.Option(Esp32Spi2MasterIo.Ro, "ESP32_SPI2_MASTER_IO_RO", "Read Only");

                choice.Option(Esp32Spi2MasterIo.Wo, "ESP32_SPI2_MASTER_IO_WO", "Write Only");
            });

            if (Symbols.SpiSlave.Value)
            {
                SelectedEsp32Spi2SlaveIo = this.Choice<Esp32Spi2SlaveIo>("ESP32_SPI2_SLAVE_IO", choice =>
                {
                    choice.Prompt("SPI2 slave I/O mode");
                    choice.Default(Esp32Spi2SlaveIo.Rw);

                    choice.Option(Esp32Spi2SlaveIo.Rw, "ESP32_SPI2_SLAVE_IO_RW", "Read & Write");

                    choice.Option(Esp32Spi2SlaveIo.Ro, "ESP32_SPI2_SLAVE_IO_RO", "Read Only");

                    choice.Option(Esp32Spi2SlaveIo.Wo, "ESP32_SPI2_SLAVE_IO_WO", "Write Only");
                });
            }
        }

        if (Symbols.Esp32Spi3.Value)
        {
            Esp32Spi3Cspin = this.Config<int>("ESP32_SPI3_CSPIN")
                .Prompt("SPI3 CS Pin")
                .Default(5)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("39"));

            Esp32Spi3Clkpin = this.Config<int>("ESP32_SPI3_CLKPIN")
                .Prompt("SPI3 CLK Pin")
                .Default(18)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("39"));

            Esp32Spi3Mosipin = this.Config<int>("ESP32_SPI3_MOSIPIN")
                .Prompt("SPI3 MOSI Pin")
                .Default(23)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("39"));

            Esp32Spi3Misopin = this.Config<int>("ESP32_SPI3_MISOPIN")
                .Prompt("SPI3 MISO Pin")
                .Default(19)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("39"));

            SelectedEsp32Spi3MasterIo = this.Choice<Esp32Spi3MasterIo>("ESP32_SPI3_MASTER_IO", choice =>
            {
                choice.Prompt("SPI3 master I/O mode");
                choice.Default(Esp32Spi3MasterIo.Rw);

                choice.Option(Esp32Spi3MasterIo.Rw, "ESP32_SPI3_MASTER_IO_RW", "Read & Write");

                choice.Option(Esp32Spi3MasterIo.Ro, "ESP32_SPI3_MASTER_IO_RO", "Read Only");

                choice.Option(Esp32Spi3MasterIo.Wo, "ESP32_SPI3_MASTER_IO_WO", "Write Only");
            });

            if (Symbols.SpiSlave.Value)
            {
                SelectedEsp32Spi3SlaveIo = this.Choice<Esp32Spi3SlaveIo>("ESP32_SPI3_SLAVE_IO", choice =>
                {
                    choice.Prompt("SPI3 slave I/O mode");
                    choice.Default(Esp32Spi3SlaveIo.Rw);

                    choice.Option(Esp32Spi3SlaveIo.Rw, "ESP32_SPI3_SLAVE_IO_RW", "Read & Write");

                    choice.Option(Esp32Spi3SlaveIo.Ro, "ESP32_SPI3_SLAVE_IO_RO", "Read Only");

                    choice.Option(Esp32Spi3SlaveIo.Wo, "ESP32_SPI3_SLAVE_IO_WO", "Write Only");
                });
            }
        }
    }
}

internal sealed class Esp32PulseCounterPcntConfigurationMenu : Menu
{
    public Config<bool> Esp32PcntAsQe { get; private set; } = null!;
    public Config<bool> Esp32PcntU0 { get; private set; } = null!;
    public Config<bool> Esp32PcntU0Qe { get; private set; } = null!;
    public Config<int> Esp32PcntU0Ch0EdgePin { get; private set; } = null!;
    public Config<int> Esp32PcntU0Ch0LevelPin { get; private set; } = null!;
    public Config<int> Esp32PcntU0Ch1EdgePin { get; private set; } = null!;
    public Config<int> Esp32PcntU0Ch1LevelPin { get; private set; } = null!;
    public Config<bool> Esp32PcntU0FilterEn { get; private set; } = null!;
    public Config<int> Esp32PcntU0FilterThres { get; private set; } = null!;
    public Config<bool> Esp32PcntU1 { get; private set; } = null!;
    public Config<bool> Esp32PcntU1Qe { get; private set; } = null!;
    public Config<int> Esp32PcntU1Ch0EdgePin { get; private set; } = null!;
    public Config<int> Esp32PcntU1Ch0LevelPin { get; private set; } = null!;
    public Config<int> Esp32PcntU1Ch1EdgePin { get; private set; } = null!;
    public Config<int> Esp32PcntU1Ch1LevelPin { get; private set; } = null!;
    public Config<bool> Esp32PcntU1FilterEn { get; private set; } = null!;
    public Config<int> Esp32PcntU1FilterThres { get; private set; } = null!;
    public Config<bool> Esp32PcntU2 { get; private set; } = null!;
    public Config<bool> Esp32PcntU2Qe { get; private set; } = null!;
    public Config<int> Esp32PcntU2Ch0EdgePin { get; private set; } = null!;
    public Config<int> Esp32PcntU2Ch0LevelPin { get; private set; } = null!;
    public Config<int> Esp32PcntU2Ch1EdgePin { get; private set; } = null!;
    public Config<int> Esp32PcntU2Ch1LevelPin { get; private set; } = null!;
    public Config<bool> Esp32PcntU2FilterEn { get; private set; } = null!;
    public Config<int> Esp32PcntU2FilterThres { get; private set; } = null!;
    public Config<bool> Esp32PcntU3 { get; private set; } = null!;
    public Config<bool> Esp32PcntU3Qe { get; private set; } = null!;
    public Config<int> Esp32PcntU3Ch0EdgePin { get; private set; } = null!;
    public Config<int> Esp32PcntU3Ch0LevelPin { get; private set; } = null!;
    public Config<int> Esp32PcntU3Ch1EdgePin { get; private set; } = null!;
    public Config<int> Esp32PcntU3Ch1LevelPin { get; private set; } = null!;
    public Config<bool> Esp32PcntU3FilterEn { get; private set; } = null!;
    public Config<int> Esp32PcntU3FilterThres { get; private set; } = null!;
    public Config<bool> Esp32PcntU4 { get; private set; } = null!;
    public Config<bool> Esp32PcntU4Qe { get; private set; } = null!;
    public Config<int> Esp32PcntU4Ch0EdgePin { get; private set; } = null!;
    public Config<int> Esp32PcntU4Ch0LevelPin { get; private set; } = null!;
    public Config<int> Esp32PcntU4Ch1EdgePin { get; private set; } = null!;
    public Config<int> Esp32PcntU4Ch1LevelPin { get; private set; } = null!;
    public Config<bool> Esp32PcntU4FilterEn { get; private set; } = null!;
    public Config<int> Esp32PcntU4FilterThres { get; private set; } = null!;
    public Config<bool> Esp32PcntU5 { get; private set; } = null!;
    public Config<bool> Esp32PcntU5Qe { get; private set; } = null!;
    public Config<int> Esp32PcntU5Ch0EdgePin { get; private set; } = null!;
    public Config<int> Esp32PcntU5Ch0LevelPin { get; private set; } = null!;
    public Config<int> Esp32PcntU5Ch1EdgePin { get; private set; } = null!;
    public Config<int> Esp32PcntU5Ch1LevelPin { get; private set; } = null!;
    public Config<bool> Esp32PcntU5FilterEn { get; private set; } = null!;
    public Config<int> Esp32PcntU5FilterThres { get; private set; } = null!;
    public Config<bool> Esp32PcntU6 { get; private set; } = null!;
    public Config<bool> Esp32PcntU6Qe { get; private set; } = null!;
    public Config<int> Esp32PcntU6Ch0EdgePin { get; private set; } = null!;
    public Config<int> Esp32PcntU6Ch0LevelPin { get; private set; } = null!;
    public Config<int> Esp32PcntU6Ch1EdgePin { get; private set; } = null!;
    public Config<int> Esp32PcntU6Ch1LevelPin { get; private set; } = null!;
    public Config<bool> Esp32PcntU6FilterEn { get; private set; } = null!;
    public Config<int> Esp32PcntU6FilterThres { get; private set; } = null!;
    public Config<bool> Esp32PcntU7 { get; private set; } = null!;
    public Config<bool> Esp32PcntU7Qe { get; private set; } = null!;
    public Config<int> Esp32PcntU7Ch0EdgePin { get; private set; } = null!;
    public Config<int> Esp32PcntU7Ch0LevelPin { get; private set; } = null!;
    public Config<int> Esp32PcntU7Ch1EdgePin { get; private set; } = null!;
    public Config<int> Esp32PcntU7Ch1LevelPin { get; private set; } = null!;
    public Config<bool> Esp32PcntU7FilterEn { get; private set; } = null!;
    public Config<int> Esp32PcntU7FilterThres { get; private set; } = null!;

    internal Esp32PulseCounterPcntConfigurationMenu() : base("Pulse Counter (PCNT) Configuration")
    {
        Esp32PcntAsQe = this.Config<bool>("ESP32_PCNT_AS_QE")
            .Default(false);

        Esp32PcntU0 = this.Config<bool>("ESP32_PCNT_U0")
            .Prompt("Enable PCNT Unit 0")
            .Default(false);

        if (Esp32PcntU0.Value)
        {
            Esp32PcntU0Qe = this.Config<bool>("ESP32_PCNT_U0_QE")
                .Prompt("Use this PCNT Unit as Quadrature Encoder")
                .Default(true);
            if (Symbols.Esp32PcntU0Qe.Value)
            {
                Symbols.Esp32PcntAsQe.Value = true;
            }

            Esp32PcntU0Ch0EdgePin = this.Config<int>("ESP32_PCNT_U0_CH0_EDGE_PIN")
                .Prompt("PCNT_U0 CH0 Edge/Pulse Pin Number")
                .Default(0)
                .Range(static () => RuleValue.From("-1"), static () => RuleValue.From("39"));

            if (!Esp32PcntU0Qe.Value)
            {
                Esp32PcntU0Ch0LevelPin = this.Config<int>("ESP32_PCNT_U0_CH0_LEVEL_PIN")
                    .Prompt("PCNT_U0 CH0 Level/Control Pin Number")
                    .Default(4)
                    .Range(static () => RuleValue.From("-1"), static () => RuleValue.From("39"));
            }

            if (!Esp32PcntU0Qe.Value)
            {
                Esp32PcntU0Ch1EdgePin = this.Config<int>("ESP32_PCNT_U0_CH1_EDGE_PIN")
                    .Prompt("PCNT_U0 CH1 Edge/Pulse Pin Number")
                    .Default(0)
                    .Range(static () => RuleValue.From("-1"), static () => RuleValue.From("39"));
            }

            Esp32PcntU0Ch1LevelPin = this.Config<int>("ESP32_PCNT_U0_CH1_LEVEL_PIN")
                .Prompt("PCNT_U0 CH1 Level/Control Pin Number")
                .Default(4)
                .Range(static () => RuleValue.From("-1"), static () => RuleValue.From("39"));

            Esp32PcntU0FilterEn = this.Config<bool>("ESP32_PCNT_U0_FILTER_EN")
                .Prompt("Enable Glitch Filter for this PCNT Unit")
                .Default(false);

            if (Esp32PcntU0FilterEn.Value)
            {
                Esp32PcntU0FilterThres = this.Config<int>("ESP32_PCNT_U0_FILTER_THRES")
                    .Prompt("PCNT_U0 Filter Threshold value")
                    .Default(5)
                    .Help("If a pulse is shorter than this number of APB_CLK clock cycles\nthen it will not be considered as a valid pulse.");
            }
        }

        Esp32PcntU1 = this.Config<bool>("ESP32_PCNT_U1")
            .Prompt("Enable PCNT Unit 1")
            .Default(false);

        if (Esp32PcntU1.Value)
        {
            Esp32PcntU1Qe = this.Config<bool>("ESP32_PCNT_U1_QE")
                .Prompt("Use this PCNT Unit as Quadrature Encoder")
                .Default(true);
            if (Symbols.Esp32PcntU1Qe.Value)
            {
                Symbols.Esp32PcntAsQe.Value = true;
            }

            Esp32PcntU1Ch0EdgePin = this.Config<int>("ESP32_PCNT_U1_CH0_EDGE_PIN")
                .Prompt("PCNT_U1 CH0 Edge/Pulse Pin Number")
                .Default(0)
                .Range(static () => RuleValue.From("-1"), static () => RuleValue.From("39"));

            if (!Esp32PcntU1Qe.Value)
            {
                Esp32PcntU1Ch0LevelPin = this.Config<int>("ESP32_PCNT_U1_CH0_LEVEL_PIN")
                    .Prompt("PCNT_U1 CH0 Level/Control Pin Number")
                    .Default(4)
                    .Range(static () => RuleValue.From("-1"), static () => RuleValue.From("39"));
            }

            if (!Esp32PcntU1Qe.Value)
            {
                Esp32PcntU1Ch1EdgePin = this.Config<int>("ESP32_PCNT_U1_CH1_EDGE_PIN")
                    .Prompt("PCNT_U1 CH1 Edge/Pulse Pin Number")
                    .Default(0)
                    .Range(static () => RuleValue.From("-1"), static () => RuleValue.From("39"));
            }

            Esp32PcntU1Ch1LevelPin = this.Config<int>("ESP32_PCNT_U1_CH1_LEVEL_PIN")
                .Prompt("PCNT_U1 CH1 Level/Control Pin Number")
                .Default(4)
                .Range(static () => RuleValue.From("-1"), static () => RuleValue.From("39"));

            Esp32PcntU1FilterEn = this.Config<bool>("ESP32_PCNT_U1_FILTER_EN")
                .Prompt("Enable Glitch Filter for this PCNT Unit")
                .Default(false);

            if (Esp32PcntU1FilterEn.Value)
            {
                Esp32PcntU1FilterThres = this.Config<int>("ESP32_PCNT_U1_FILTER_THRES")
                    .Prompt("PCNT_U1 Filter Threshold value")
                    .Default(5)
                    .Help("If a pulse is shorter than this number of APB_CLK clock cycles\nthen it will not be considered as a valid pulse.");
            }
        }

        Esp32PcntU2 = this.Config<bool>("ESP32_PCNT_U2")
            .Prompt("Enable PCNT Unit 2")
            .Default(false);

        if (Esp32PcntU2.Value)
        {
            Esp32PcntU2Qe = this.Config<bool>("ESP32_PCNT_U2_QE")
                .Prompt("Use this PCNT Unit as Quadrature Encoder")
                .Default(true);
            if (Symbols.Esp32PcntU2Qe.Value)
            {
                Symbols.Esp32PcntAsQe.Value = true;
            }

            Esp32PcntU2Ch0EdgePin = this.Config<int>("ESP32_PCNT_U2_CH0_EDGE_PIN")
                .Prompt("PCNT_U2 CH0 Edge/Pulse Pin Number")
                .Default(0)
                .Range(static () => RuleValue.From("-1"), static () => RuleValue.From("39"));

            if (!Esp32PcntU2Qe.Value)
            {
                Esp32PcntU2Ch0LevelPin = this.Config<int>("ESP32_PCNT_U2_CH0_LEVEL_PIN")
                    .Prompt("PCNT_U2 CH0 Level/Control Pin Number")
                    .Default(4)
                    .Range(static () => RuleValue.From("-1"), static () => RuleValue.From("39"));
            }

            if (!Esp32PcntU2Qe.Value)
            {
                Esp32PcntU2Ch1EdgePin = this.Config<int>("ESP32_PCNT_U2_CH1_EDGE_PIN")
                    .Prompt("PCNT_U2 CH1 Edge/Pulse Pin Number")
                    .Default(0)
                    .Range(static () => RuleValue.From("-1"), static () => RuleValue.From("39"));
            }

            Esp32PcntU2Ch1LevelPin = this.Config<int>("ESP32_PCNT_U2_CH1_LEVEL_PIN")
                .Prompt("PCNT_U2 CH1 Level/Control Pin Number")
                .Default(4)
                .Range(static () => RuleValue.From("-1"), static () => RuleValue.From("39"));

            Esp32PcntU2FilterEn = this.Config<bool>("ESP32_PCNT_U2_FILTER_EN")
                .Prompt("Enable Glitch Filter for this PCNT Unit")
                .Default(false);

            if (Esp32PcntU2FilterEn.Value)
            {
                Esp32PcntU2FilterThres = this.Config<int>("ESP32_PCNT_U2_FILTER_THRES")
                    .Prompt("PCNT_U2 Filter Threshold value")
                    .Default(5)
                    .Help("If a pulse is shorter than this number of APB_CLK clock cycles\nthen it will not be considered as a valid pulse.");
            }
        }

        Esp32PcntU3 = this.Config<bool>("ESP32_PCNT_U3")
            .Prompt("Enable PCNT Unit 3")
            .Default(false);

        if (Esp32PcntU3.Value)
        {
            Esp32PcntU3Qe = this.Config<bool>("ESP32_PCNT_U3_QE")
                .Prompt("Use this PCNT Unit as Quadrature Encoder")
                .Default(true);
            if (Symbols.Esp32PcntU3Qe.Value)
            {
                Symbols.Esp32PcntAsQe.Value = true;
            }

            Esp32PcntU3Ch0EdgePin = this.Config<int>("ESP32_PCNT_U3_CH0_EDGE_PIN")
                .Prompt("PCNT_U3 CH0 Edge/Pulse Pin Number")
                .Default(0)
                .Range(static () => RuleValue.From("-1"), static () => RuleValue.From("39"));

            if (!Esp32PcntU3Qe.Value)
            {
                Esp32PcntU3Ch0LevelPin = this.Config<int>("ESP32_PCNT_U3_CH0_LEVEL_PIN")
                    .Prompt("PCNT_U3 CH0 Level/Control Pin Number")
                    .Default(4)
                    .Range(static () => RuleValue.From("-1"), static () => RuleValue.From("39"));
            }

            if (!Esp32PcntU3Qe.Value)
            {
                Esp32PcntU3Ch1EdgePin = this.Config<int>("ESP32_PCNT_U3_CH1_EDGE_PIN")
                    .Prompt("PCNT_U3 CH1 Edge/Pulse Pin Number")
                    .Default(0)
                    .Range(static () => RuleValue.From("-1"), static () => RuleValue.From("39"));
            }

            Esp32PcntU3Ch1LevelPin = this.Config<int>("ESP32_PCNT_U3_CH1_LEVEL_PIN")
                .Prompt("PCNT_U3 CH1 Level/Control Pin Number")
                .Default(4)
                .Range(static () => RuleValue.From("-1"), static () => RuleValue.From("39"));

            Esp32PcntU3FilterEn = this.Config<bool>("ESP32_PCNT_U3_FILTER_EN")
                .Prompt("Enable Glitch Filter for this PCNT Unit")
                .Default(false);

            if (Esp32PcntU3FilterEn.Value)
            {
                Esp32PcntU3FilterThres = this.Config<int>("ESP32_PCNT_U3_FILTER_THRES")
                    .Prompt("PCNT_U3 Filter Threshold value")
                    .Default(5)
                    .Help("If a pulse is shorter than this number of APB_CLK clock cycles\nthen it will not be considered as a valid pulse.");
            }
        }

        Esp32PcntU4 = this.Config<bool>("ESP32_PCNT_U4")
            .Prompt("Enable PCNT Unit 4")
            .Default(false);

        if (Esp32PcntU4.Value)
        {
            Esp32PcntU4Qe = this.Config<bool>("ESP32_PCNT_U4_QE")
                .Prompt("Use this PCNT Unit as Quadrature Encoder")
                .Default(true);
            if (Symbols.Esp32PcntU4Qe.Value)
            {
                Symbols.Esp32PcntAsQe.Value = true;
            }

            Esp32PcntU4Ch0EdgePin = this.Config<int>("ESP32_PCNT_U4_CH0_EDGE_PIN")
                .Prompt("PCNT_U4 CH0 Edge/Pulse Pin Number")
                .Default(0)
                .Range(static () => RuleValue.From("-1"), static () => RuleValue.From("39"));

            if (!Esp32PcntU4Qe.Value)
            {
                Esp32PcntU4Ch0LevelPin = this.Config<int>("ESP32_PCNT_U4_CH0_LEVEL_PIN")
                    .Prompt("PCNT_U4 CH0 Level/Control Pin Number")
                    .Default(4)
                    .Range(static () => RuleValue.From("-1"), static () => RuleValue.From("39"));
            }

            if (!Esp32PcntU4Qe.Value)
            {
                Esp32PcntU4Ch1EdgePin = this.Config<int>("ESP32_PCNT_U4_CH1_EDGE_PIN")
                    .Prompt("PCNT_U4 CH1 Edge/Pulse Pin Number")
                    .Default(0)
                    .Range(static () => RuleValue.From("-1"), static () => RuleValue.From("39"));
            }

            Esp32PcntU4Ch1LevelPin = this.Config<int>("ESP32_PCNT_U4_CH1_LEVEL_PIN")
                .Prompt("PCNT_U4 CH1 Level/Control Pin Number")
                .Default(4)
                .Range(static () => RuleValue.From("-1"), static () => RuleValue.From("39"));

            Esp32PcntU4FilterEn = this.Config<bool>("ESP32_PCNT_U4_FILTER_EN")
                .Prompt("Enable Glitch Filter for this PCNT Unit")
                .Default(false);

            if (Esp32PcntU4FilterEn.Value)
            {
                Esp32PcntU4FilterThres = this.Config<int>("ESP32_PCNT_U4_FILTER_THRES")
                    .Prompt("PCNT_U4 Filter Threshold value")
                    .Default(5)
                    .Help("If a pulse is shorter than this number of APB_CLK clock cycles\nthen it will not be considered as a valid pulse.");
            }
        }

        Esp32PcntU5 = this.Config<bool>("ESP32_PCNT_U5")
            .Prompt("Enable PCNT Unit 5")
            .Default(false);
        if (Symbols.Esp32PcntU5.Value)
        {
            Symbols.Esp32PcntAsQe.Value = true;
        }

        if (Esp32PcntU5.Value)
        {
            Esp32PcntU5Qe = this.Config<bool>("ESP32_PCNT_U5_QE")
                .Prompt("Use this PCNT Unit as Quadrature Encoder")
                .Default(true);

            Esp32PcntU5Ch0EdgePin = this.Config<int>("ESP32_PCNT_U5_CH0_EDGE_PIN")
                .Prompt("PCNT_U5 CH0 Edge/Pulse Pin Number")
                .Default(0)
                .Range(static () => RuleValue.From("-1"), static () => RuleValue.From("39"));

            if (!Esp32PcntU5Qe.Value)
            {
                Esp32PcntU5Ch0LevelPin = this.Config<int>("ESP32_PCNT_U5_CH0_LEVEL_PIN")
                    .Prompt("PCNT_U5 CH0 Level/Control Pin Number")
                    .Default(4)
                    .Range(static () => RuleValue.From("-1"), static () => RuleValue.From("39"));
            }

            if (!Esp32PcntU5Qe.Value)
            {
                Esp32PcntU5Ch1EdgePin = this.Config<int>("ESP32_PCNT_U5_CH1_EDGE_PIN")
                    .Prompt("PCNT_U5 CH1 Edge/Pulse Pin Number")
                    .Default(0)
                    .Range(static () => RuleValue.From("-1"), static () => RuleValue.From("39"));
            }

            Esp32PcntU5Ch1LevelPin = this.Config<int>("ESP32_PCNT_U5_CH1_LEVEL_PIN")
                .Prompt("PCNT_U5 CH1 Level/Control Pin Number")
                .Default(4)
                .Range(static () => RuleValue.From("-1"), static () => RuleValue.From("39"));

            Esp32PcntU5FilterEn = this.Config<bool>("ESP32_PCNT_U5_FILTER_EN")
                .Prompt("Enable Glitch Filter for this PCNT Unit")
                .Default(false);

            if (Esp32PcntU5FilterEn.Value)
            {
                Esp32PcntU5FilterThres = this.Config<int>("ESP32_PCNT_U5_FILTER_THRES")
                    .Prompt("PCNT_U5 Filter Threshold value")
                    .Default(5)
                    .Help("If a pulse is shorter than this number of APB_CLK clock cycles\nthen it will not be considered as a valid pulse.");
            }
        }

        Esp32PcntU6 = this.Config<bool>("ESP32_PCNT_U6")
            .Prompt("Enable PCNT Unit 6")
            .Default(false);

        if (Esp32PcntU6.Value)
        {
            Esp32PcntU6Qe = this.Config<bool>("ESP32_PCNT_U6_QE")
                .Prompt("Use this PCNT Unit as Quadrature Encoder")
                .Default(true);
            if (Symbols.Esp32PcntU6Qe.Value)
            {
                Symbols.Esp32PcntAsQe.Value = true;
            }

            Esp32PcntU6Ch0EdgePin = this.Config<int>("ESP32_PCNT_U6_CH0_EDGE_PIN")
                .Prompt("PCNT_U6 CH0 Edge/Pulse Pin Number")
                .Default(0)
                .Range(static () => RuleValue.From("-1"), static () => RuleValue.From("39"));

            if (!Esp32PcntU6Qe.Value)
            {
                Esp32PcntU6Ch0LevelPin = this.Config<int>("ESP32_PCNT_U6_CH0_LEVEL_PIN")
                    .Prompt("PCNT_U6 CH0 Level/Control Pin Number")
                    .Default(4)
                    .Range(static () => RuleValue.From("-1"), static () => RuleValue.From("39"));
            }

            if (!Esp32PcntU6Qe.Value)
            {
                Esp32PcntU6Ch1EdgePin = this.Config<int>("ESP32_PCNT_U6_CH1_EDGE_PIN")
                    .Prompt("PCNT_U6 CH1 Edge/Pulse Pin Number")
                    .Default(0)
                    .Range(static () => RuleValue.From("-1"), static () => RuleValue.From("39"));
            }

            Esp32PcntU6Ch1LevelPin = this.Config<int>("ESP32_PCNT_U6_CH1_LEVEL_PIN")
                .Prompt("PCNT_U6 CH1 Level/Control Pin Number")
                .Default(4)
                .Range(static () => RuleValue.From("-1"), static () => RuleValue.From("39"));

            Esp32PcntU6FilterEn = this.Config<bool>("ESP32_PCNT_U6_FILTER_EN")
                .Prompt("Enable Glitch Filter for this PCNT Unit")
                .Default(false);

            if (Esp32PcntU6FilterEn.Value)
            {
                Esp32PcntU6FilterThres = this.Config<int>("ESP32_PCNT_U6_FILTER_THRES")
                    .Prompt("PCNT_U6 Filter Threshold value")
                    .Default(5)
                    .Help("If a pulse is shorter than this number of APB_CLK clock cycles\nthen it will not be considered as a valid pulse.");
            }
        }

        Esp32PcntU7 = this.Config<bool>("ESP32_PCNT_U7")
            .Prompt("Enable PCNT Unit 7")
            .Default(false);

        if (Esp32PcntU7.Value)
        {
            Esp32PcntU7Qe = this.Config<bool>("ESP32_PCNT_U7_QE")
                .Prompt("Use this PCNT Unit as Quadrature Encoder")
                .Default(true);
            if (Symbols.Esp32PcntU7Qe.Value)
            {
                Symbols.Esp32PcntAsQe.Value = true;
            }

            Esp32PcntU7Ch0EdgePin = this.Config<int>("ESP32_PCNT_U7_CH0_EDGE_PIN")
                .Prompt("PCNT_U7 CH0 Edge/Pulse Pin Number")
                .Default(0)
                .Range(static () => RuleValue.From("-1"), static () => RuleValue.From("39"));

            if (!Esp32PcntU7Qe.Value)
            {
                Esp32PcntU7Ch0LevelPin = this.Config<int>("ESP32_PCNT_U7_CH0_LEVEL_PIN")
                    .Prompt("PCNT_U7 CH0 Level/Control Pin Number")
                    .Default(4)
                    .Range(static () => RuleValue.From("-1"), static () => RuleValue.From("39"));
            }

            if (!Esp32PcntU7Qe.Value)
            {
                Esp32PcntU7Ch1EdgePin = this.Config<int>("ESP32_PCNT_U7_CH1_EDGE_PIN")
                    .Prompt("PCNT_U7 CH1 Edge/Pulse Pin Number")
                    .Default(0)
                    .Range(static () => RuleValue.From("-1"), static () => RuleValue.From("39"));
            }

            Esp32PcntU7Ch1LevelPin = this.Config<int>("ESP32_PCNT_U7_CH1_LEVEL_PIN")
                .Prompt("PCNT_U7 CH1 Level/Control Pin Number")
                .Default(4)
                .Range(static () => RuleValue.From("-1"), static () => RuleValue.From("39"));

            Esp32PcntU7FilterEn = this.Config<bool>("ESP32_PCNT_U7_FILTER_EN")
                .Prompt("Enable Glitch Filter for this PCNT Unit")
                .Default(false);

            if (Esp32PcntU7FilterEn.Value)
            {
                Esp32PcntU7FilterThres = this.Config<int>("ESP32_PCNT_U7_FILTER_THRES")
                    .Prompt("PCNT_U7 Filter Threshold value")
                    .Default(5)
                    .Help("If a pulse is shorter than this number of APB_CLK clock cycles\nthen it will not be considered as a valid pulse.");
            }
        }
    }
}

internal sealed class Esp32SpiFlashConfigurationMenu : Menu
{
    public enum Esp32FlashMode { Dio, Dout, Qio, Qout }
    public enum Esp32FlashFreq { Value80m, Value40m, Value26m, Value20m }
    public Choice<Esp32FlashMode> SelectedEsp32FlashMode { get; private set; } = null!;
    public Choice<Esp32FlashFreq> SelectedEsp32FlashFreq { get; private set; } = null!;
    public Config<bool> Esp32OtaPartitionEncrypt { get; private set; } = null!;
    public Config<Hex> Esp32OtaPrimarySlotOffset { get; private set; } = null!;
    public Config<string> Esp32OtaPrimarySlotDevpath { get; private set; } = null!;
    public Config<Hex> Esp32OtaSecondarySlotOffset { get; private set; } = null!;
    public Config<string> Esp32OtaSecondarySlotDevpath { get; private set; } = null!;
    public Config<Hex> Esp32OtaSlotSize { get; private set; } = null!;
    public Config<Hex> Esp32OtaScratchOffset { get; private set; } = null!;
    public Config<Hex> Esp32OtaScratchSize { get; private set; } = null!;
    public Config<string> Esp32OtaScratchDevpath { get; private set; } = null!;
    public Config<bool> Esp32StorageMtdEncrypt { get; private set; } = null!;
    public Config<Hex> Esp32StorageMtdOffset { get; private set; } = null!;
    public Config<Hex> Esp32StorageMtdSize { get; private set; } = null!;
    public Config<bool> Esp32SpiflashDebug { get; private set; } = null!;
    public Config<bool> Esp32SpiFlashSupportPsramStack { get; private set; } = null!;
    public Config<bool> Esp32PartitionTable { get; private set; } = null!;
    public Config<string> Esp32PartitionMountpt { get; private set; } = null!;
    public Config<int> Esp32SpiflashOpTaskStacksize { get; private set; } = null!;

    internal Esp32SpiFlashConfigurationMenu() : base("SPI Flash Configuration")
    {
        SelectedEsp32FlashMode = this.Choice<Esp32FlashMode>("ESP32_FLASH_MODE", choice =>
        {
            choice.Prompt("SPI Flash mode");
            choice.Default(Esp32FlashMode.Dio);
            choice.Help("These options control how many I/O pins are used for communication with the attached SPI Flash chip.\nThe option selected here is then used by esptool when flashing.");

            choice.Option(Esp32FlashMode.Dio, "ESP32_FLASH_MODE_DIO", "Dual IO (DIO)");

            choice.Option(Esp32FlashMode.Dout, "ESP32_FLASH_MODE_DOUT", "Dual Output (DOUT)");

            choice.Option(Esp32FlashMode.Qio, "ESP32_FLASH_MODE_QIO", "Quad IO (QIO)");

            choice.Option(Esp32FlashMode.Qout, "ESP32_FLASH_MODE_QOUT", "Quad Output (QOUT)");
        });

        SelectedEsp32FlashFreq = this.Choice<Esp32FlashFreq>("ESP32_FLASH_FREQ", choice =>
        {
            choice.Prompt("SPI Flash frequency");
            choice.Default(Esp32FlashFreq.Value40m);
            choice.Help("SPI Flash frequency.");

            choice.Option(Esp32FlashFreq.Value80m, "ESP32_FLASH_FREQ_80M", "80 MHz");

            choice.Option(Esp32FlashFreq.Value40m, "ESP32_FLASH_FREQ_40M", "40 MHz");

            choice.Option(Esp32FlashFreq.Value26m, "ESP32_FLASH_FREQ_26M", "26 MHz");

            choice.Option(Esp32FlashFreq.Value20m, "ESP32_FLASH_FREQ_20M", "20 MHz");
        });

        if (Symbols.Esp32HaveOtaPartition.Value)
        {
            this.Comment("Application Image OTA Update support");

            Esp32OtaPartitionEncrypt = this.Config<bool>("ESP32_OTA_PARTITION_ENCRYPT")
                .Help("This option is deprecated.");

            Esp32OtaPrimarySlotOffset = this.Config<Hex>("ESP32_OTA_PRIMARY_SLOT_OFFSET")
                .Prompt("Application image primary slot offset")
                .Default(static () => RuleValue.From("0x20000"));

            Esp32OtaPrimarySlotDevpath = this.Config<string>("ESP32_OTA_PRIMARY_SLOT_DEVPATH")
                .Prompt("Application image primary slot device path")
                .Default("/dev/ota0");

            Esp32OtaSecondarySlotOffset = this.Config<Hex>("ESP32_OTA_SECONDARY_SLOT_OFFSET")
                .Prompt("Application image secondary slot offset")
                .Default(static () => RuleValue.From("0x120000"));

            Esp32OtaSecondarySlotDevpath = this.Config<string>("ESP32_OTA_SECONDARY_SLOT_DEVPATH")
                .Prompt("Application image secondary slot device path")
                .Default("/dev/ota1");

            Esp32OtaSlotSize = this.Config<Hex>("ESP32_OTA_SLOT_SIZE")
                .Prompt("Application image slot size (in bytes)")
                .Default(static () => RuleValue.From("0x100000"));

            Esp32OtaScratchOffset = this.Config<Hex>("ESP32_OTA_SCRATCH_OFFSET")
                .Prompt("Scratch partition offset")
                .Default(static () => RuleValue.From("0x220000"));

            Esp32OtaScratchSize = this.Config<Hex>("ESP32_OTA_SCRATCH_SIZE")
                .Prompt("Scratch partition size")
                .Default(static () => RuleValue.From("0x40000"));

            Esp32OtaScratchDevpath = this.Config<string>("ESP32_OTA_SCRATCH_DEVPATH")
                .Prompt("Scratch partition device path")
                .Default("/dev/otascratch");
        }

        if (Symbols.Esp32Spiflash.Value)
        {
            this.Comment("General storage MTD Configuration");

            Esp32StorageMtdEncrypt = this.Config<bool>("ESP32_STORAGE_MTD_ENCRYPT")
                .Help("This option is deprecated.");

            Esp32StorageMtdOffset = this.Config<Hex>("ESP32_STORAGE_MTD_OFFSET")
                .Prompt("Storage MTD base address in SPI Flash")
                .Default(static () => RuleValue.From("0x180000"), when: static () => !Symbols.Esp32HaveOtaPartition.Value)
                .Default(static () => RuleValue.From("0x260000"), when: static () => Symbols.Esp32HaveOtaPartition.Value)
                .Help("MTD base address in SPI Flash.");

            Esp32StorageMtdSize = this.Config<Hex>("ESP32_STORAGE_MTD_SIZE")
                .Prompt("Storage MTD size in SPI Flash")
                .Default(static () => RuleValue.From("0x100000"))
                .Help("MTD size in SPI Flash.");

            if (Symbols.DebugFsInfo.Value)
            {
                Esp32SpiflashDebug = this.Config<bool>("ESP32_SPIFLASH_DEBUG")
                    .Prompt("Debug SPI Flash")
                    .Default(false)
                    .Help("Enable this option, read and write of SPI Flash\nwill show input arguments and result.");
            }

            if (Symbols.Esp32Spiram.Value)
            {
                Esp32SpiFlashSupportPsramStack = this.Config<bool>("ESP32_SPI_FLASH_SUPPORT_PSRAM_STACK")
                    .Prompt("Support PSRAM As Task Stack")
                    .Default(false)
                    .Help("Enable this option, Tasks which use PSRAM as stack\ncan do SPI Flash read/write/erase/map/unmap.\nOtherwise, it may cause exception.");
                if (Symbols.Esp32SpiFlashSupportPsramStack.Value)
                {
                    Symbols.SchedLpwork.Value = true;
                    Symbols.Esp32DontUseRomLibc.Value = true;
                }
            }

            if (Symbols.Esp32AppFormatLegacy.Value)
            {
                this.Comment("Partition Table Configuration");

                Esp32PartitionTable = this.Config<bool>("ESP32_PARTITION_TABLE")
                    .Prompt("Create MTD partitions from Partition Table")
                    .Default(false)
                    .Help("Decode partition table and initialize partitions as MTD.");

                if (Esp32PartitionTable.Value)
                {
                    Esp32PartitionMountpt = this.Config<string>("ESP32_PARTITION_MOUNTPT")
                        .Prompt("Partition mount point")
                        .Default("/dev/esp/partition/");
                }
            }

            if (Symbols.Smp.Value)
            {
                Esp32SpiflashOpTaskStacksize = this.Config<int>("ESP32_SPIFLASH_OP_TASK_STACKSIZE")
                    .Prompt("The SPI flash operation task stack size")
                    .Default(768)
                    .Help("When SMP is enabled, it is needed to create two tasks (one for each\ncore) to be able to run IRAM-enabled interrupts. These tasks ensures\nthat the core that isn't performing the SPI flash operation is able\nto disable non-IRAM interrupts and wait for the SPI flash operation\nto be finished.");
            }
        }
    }
}

internal sealed class Esp32SpiRamConfigurationMenu : Menu
{
    public enum Esp32SpiramType { Auto, Esppsram32, Esppsram64 }
    public enum Esp32SpiramSpeed { Value40m, Value80m }
    public Choice<Esp32SpiramType> SelectedEsp32SpiramType { get; private set; } = null!;
    public Config<int> Esp32SpiramSize { get; private set; } = null!;
    public Choice<Esp32SpiramSpeed> SelectedEsp32SpiramSpeed { get; private set; } = null!;
    public Config<bool> Esp32SpiramBootInit { get; private set; } = null!;
    public Config<bool> Esp32SpiramIgnoreNotfound { get; private set; } = null!;
    public Config<bool> Esp32SpiramMemtest { get; private set; } = null!;
    public Config<bool> Esp32Spiram2tMode { get; private set; } = null!;
    public Config<bool> Esp32SpiramBankswitchEnable { get; private set; } = null!;
    public Config<int> SpiramBankswitchReserve { get; private set; } = null!;

    internal Esp32SpiRamConfigurationMenu() : base("SPI RAM Configuration")
    {
        SelectedEsp32SpiramType = this.Choice<Esp32SpiramType>("ESP32_SPIRAM_TYPE", choice =>
        {
            choice.Prompt("Type of SPI RAM chip in use");
            choice.Default(Esp32SpiramType.Auto);

            choice.Option(Esp32SpiramType.Auto, "ESP32_SPIRAM_TYPE_AUTO", "Auto-detect");

            choice.Option(Esp32SpiramType.Esppsram32, "ESP32_SPIRAM_TYPE_ESPPSRAM32", "ESP-PSRAM32 or IS25WP032");

            choice.Option(Esp32SpiramType.Esppsram64, "ESP32_SPIRAM_TYPE_ESPPSRAM64", "ESP-PSRAM64 or LY68L6400");
        });

        Esp32SpiramSize = this.Config<int>("ESP32_SPIRAM_SIZE")
            .Default(-1, when: () => SelectedEsp32SpiramType.Is(Esp32SpiramType.Auto))
            .Default(4194304, when: () => SelectedEsp32SpiramType.Is(Esp32SpiramType.Esppsram32))
            .Default(8388608, when: () => SelectedEsp32SpiramType.Is(Esp32SpiramType.Esppsram64))
            .Default(0);

        SelectedEsp32SpiramSpeed = this.Choice<Esp32SpiramSpeed>("ESP32_SPIRAM_SPEED", choice =>
        {
            choice.Prompt("Set RAM clock speed");
            choice.Default(Esp32SpiramSpeed.Value40m);
            choice.Help("Select the speed for the SPI RAM chip.");

            choice.Option(Esp32SpiramSpeed.Value40m, "ESP32_SPIRAM_SPEED_40M", "40MHz clock speed");

            choice.Option(Esp32SpiramSpeed.Value80m, "ESP32_SPIRAM_SPEED_80M", "80MHz clock speed");
        });

        if (Symbols.Esp32Spiram.Value && !Symbols.Esp32UserDataExtmem.Value)
        {
            Esp32SpiramBootInit = this.Config<bool>("ESP32_SPIRAM_BOOT_INIT")
                .Prompt("Initialize SPI RAM during startup")
                .Default(true)
                .Help("If this is enabled, the SPI RAM will be enabled during initial\nboot. Unless you have specific requirements, you'll want to leave\nthis enabled so memory allocated during boot-up can also be\nplaced in SPI RAM.");
        }

        if (Esp32SpiramBootInit.Value && !Symbols.BootSdramData.Value)
        {
            Esp32SpiramIgnoreNotfound = this.Config<bool>("ESP32_SPIRAM_IGNORE_NOTFOUND")
                .Prompt("Ignore PSRAM when not found")
                .Default(false)
                .Help("Normally, if psram initialization is enabled during compile time\nbut not found at runtime, it is seen as an error making the CPU\npanic. If this is enabled, booting will complete but no PSRAM\nwill be available.");
        }

        if (Esp32SpiramBootInit.Value)
        {
            Esp32SpiramMemtest = this.Config<bool>("ESP32_SPIRAM_MEMTEST")
                .Prompt("Run write-read test on SPIRAM during startup")
                .Default(true)
                .Help("If enabled, SPI RAM will be tested during initial boot.\nDisabling this test will reduce startup time at the expense\nof testing the external memory.");
        }

        if (Symbols.Esp32Spiram.Value)
        {
            Esp32Spiram2tMode = this.Config<bool>("ESP32_SPIRAM_2T_MODE")
                .Prompt("Enable SPI PSRAM 2T mode")
                .Default(false)
                .Help("Enable this option to fix single bit errors inside 64Mbit PSRAM.\nSome 64Mbit PSRAM chips have a hardware issue in the RAM which\ncauses bit errors at multiple fixed bit positions.\nNote: If this option is enabled, the 64Mbit PSRAM chip will appear\nto be 32Mbit in size.\nApplications will not be affected unless the use the esp_himem\nAPIs, which are not supported in 2T mode.");
        }

        Esp32SpiramBankswitchEnable = this.Config<bool>("ESP32_SPIRAM_BANKSWITCH_ENABLE")
            .Prompt("Enable bank switching for >4MiB external RAM")
            .Default(false)
            .Help("The ESP32 only supports 4MiB of external RAM in its address\nspace. The hardware does support larger memories, but these\nhave to be bank-switched in and out of this address space.\nEnabling this allows you to reserve some MMU pages for this,\nwhich allows the use of the esp_himem api to manage these\nbanks.\n#Note that this is limited to 62 banks, as\n#esp_spiram_writeback_cache needs some kind of mapping of\n#some banks below that mark to work. We cannot at this\n#moment guarantee this to exist when himem is enabled.\nIf spiram 2T mode is enabled, the size of 64Mbit psram will\nbe changed as 32Mbit, so himem will be unusable.");

        if (Esp32SpiramBankswitchEnable.Value)
        {
            SpiramBankswitchReserve = this.Config<int>("SPIRAM_BANKSWITCH_RESERVE")
                .Prompt("Amount of 32K pages to reserve for bank switching")
                .Default(8)
                .Range(static () => RuleValue.From("1"), static () => RuleValue.From("62"))
                .Help("Select the amount of banks reserved for bank switching. Note\nthat the amount of RAM allocatable with malloc will decrease\nby 32K for each page reserved here.\nNote that this reservation is only actually done if your\nprogram actually uses the himem API. Without any himem\ncalls, the reservation is not done and the original amount\nof memory will be available.");
        }
    }
}

internal sealed class Esp32EthernetConfigurationMenu : Menu
{
    public Config<int> Esp32EthNrxdesc { get; private set; } = null!;
    public Config<int> Esp32EthNtxdesc { get; private set; } = null!;
    public Config<int> Esp32EthMdcpin { get; private set; } = null!;
    public Config<int> Esp32EthMdiopin { get; private set; } = null!;
    public Config<bool> Esp32EthEnablePhyRstpin { get; private set; } = null!;
    public Config<int> Esp32EthPhyRstpin { get; private set; } = null!;
    public Config<int> Esp32EthPhyAddr { get; private set; } = null!;

    internal Esp32EthernetConfigurationMenu() : base("Ethernet Configuration")
    {
        Esp32EthNrxdesc = this.Config<int>("ESP32_ETH_NRXDESC")
            .Prompt("RX description number")
            .Default(9)
            .Help("Descriptions of RX should be more than TX's.");

        Esp32EthNtxdesc = this.Config<int>("ESP32_ETH_NTXDESC")
            .Prompt("TX description number")
            .Default(8);

        Esp32EthMdcpin = this.Config<int>("ESP32_ETH_MDCPIN")
            .Prompt("MDC Pin")
            .Default(23)
            .Range(static () => RuleValue.From("0"), static () => RuleValue.From("39"));

        Esp32EthMdiopin = this.Config<int>("ESP32_ETH_MDIOPIN")
            .Prompt("MDIO Pin")
            .Default(18)
            .Range(static () => RuleValue.From("0"), static () => RuleValue.From("39"));

        Esp32EthEnablePhyRstpin = this.Config<bool>("ESP32_ETH_ENABLE_PHY_RSTPIN")
            .Prompt("Enable Reset PHY Pin")
            .Default(true);

        if (Esp32EthEnablePhyRstpin.Value)
        {
            Esp32EthPhyRstpin = this.Config<int>("ESP32_ETH_PHY_RSTPIN")
                .Prompt("Reset PHY Pin")
                .Default(5)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("39"));
        }

        Esp32EthPhyAddr = this.Config<int>("ESP32_ETH_PHY_ADDR")
            .Prompt("PHY address")
            .Default(1);
    }
}

internal sealed class Esp32PhyMenu : Menu
{
    public Config<bool> Esp32PhyInitDataInPartition { get; private set; } = null!;
    public Config<bool> Esp32PhyDefaultInitIfInvalid { get; private set; } = null!;
    public Config<bool> Esp32SupportMultiplePhyInitData { get; private set; } = null!;
    public Config<bool> Esp32PhyInitDataError { get; private set; } = null!;

    internal Esp32PhyMenu() : base("PHY")
    {
        Esp32PhyInitDataInPartition = this.Config<bool>("ESP32_PHY_INIT_DATA_IN_PARTITION", isMenu: true)
            .Prompt("Use a partition to store PHY init data")
            .Default(false)
            .Help("If enabled, PHY init data will be loaded from a partition.\nWhen using a custom partition table, make sure that PHY data\npartition is included (type: 'data', subtype: 'phy').\nWith default partition tables, this is done automatically.\nIf PHY init data is stored in a partition, it has to be flashed there,\notherwise runtime error will occur.\n\nIf this option is not enabled, PHY init data will be embedded\ninto the application binary.\n\nIf unsure, choose 'n'.");

        if (Esp32PhyInitDataInPartition.Value)
        {
            Esp32PhyDefaultInitIfInvalid = this.Config<bool>("ESP32_PHY_DEFAULT_INIT_IF_INVALID")
                .Prompt("Reset default PHY init data if invalid")
                .Default(false)
                .Help("If enabled, PHY init data will be restored to default if\nit cannot be verified successfully to avoid endless bootloops.\n\nIf unsure, choose 'n'.");
        }

        if (Esp32PhyInitDataInPartition.Value)
        {
            if (Esp32PhyInitDataInPartition.Value)
            {
                Esp32SupportMultiplePhyInitData = this.Config<bool>("ESP32_SUPPORT_MULTIPLE_PHY_INIT_DATA")
                    .Prompt("Support multiple PHY init data bin")
                    .Default(false)
                    .Help("If enabled, the corresponding PHY init data type can be automatically switched\naccording to the country code. China's PHY init data bin is used by default.\nCan be modified by country information in API esp_wifi_set_country().\nThe priority of switching the PHY init data type is:\n1. Country configured by API esp_wifi_set_country()\nand the parameter policy is WIFI_COUNTRY_POLICY_MANUAL.\n2. Country notified by the connected AP.\n3. Country configured by API esp_wifi_set_country()\nand the parameter policy is WIFI_COUNTRY_POLICY_AUTO.");
            }

            if (Esp32SupportMultiplePhyInitData.Value)
            {
                Esp32PhyInitDataError = this.Config<bool>("ESP32_PHY_INIT_DATA_ERROR")
                    .Prompt("Terminate operation when PHY init data error")
                    .Default(false)
                    .Help("If enabled, when an error occurs while the PHY init data is updated,\nthe program will terminate and restart.\nIf not enabled, the PHY init data will not be updated when an error occurs.");
            }
        }
    }
}

internal sealed class Esp32TimerCounterConfigurationMenu : Menu
{
    public Config<bool> Esp32Oneshot { get; private set; } = null!;
    public Config<bool> Esp32Freerun { get; private set; } = null!;

    internal Esp32TimerCounterConfigurationMenu() : base("Timer/counter Configuration")
    {
        Esp32Oneshot = this.Config<bool>("ESP32_ONESHOT")
            .Prompt("One-shot wrapper")
            .Default(false)
            .Help("Enable a wrapper around the low level timer/counter functions to\nsupport one-shot timer.");

        Esp32Freerun = this.Config<bool>("ESP32_FREERUN")
            .Prompt("TIM free-running wrapper")
            .Default(false)
            .Help("Enable a wrapper around the low level timer/counter functions to\nsupport a free-running timer.");
    }
}

internal sealed class Esp32RtcConfigurationMenu : Menu
{
    public enum Esp32RtcClkSrc { IntRc, ExtXtal, ExtOsc, Int8md256 }
    public Choice<Esp32RtcClkSrc> SelectedEsp32RtcClkSrc { get; private set; } = null!;

    internal Esp32RtcConfigurationMenu() : base("RTC Configuration")
    {
        SelectedEsp32RtcClkSrc = this.Choice<Esp32RtcClkSrc>("ESP32_RTC_CLK_SRC", choice =>
        {
            choice.Prompt("RTC clock source");
            choice.Default(Esp32RtcClkSrc.IntRc);
            choice.Help("Choose which clock is used as RTC clock source.\n\n- \"Internal 150kHz oscillator\" option provides lowest deep sleep current\n        consumption, and does not require extra external components. However\n        frequency stability with respect to temperature is poor, so time may\n        drift in deep/light sleep modes.\n- \"External 32kHz crystal\" provides better frequency stability, at the\n        expense of slightly higher (1uA) deep sleep current consumption.\n- \"External 32kHz oscillator\" allows using 32kHz clock generated by an\n        external circuit. In this case, external clock signal must be connected\n        to 32K_XN pin. Amplitude should be <1.2V in case of sine wave signal,\n        and <1V in case of square wave signal. Common mode voltage should be\n        0.1 < Vcm < 0.5Vamp, where Vamp is the signal amplitude.\n        Additionally, 1nF capacitor must be connected between 32K_XP pin and\n        ground. 32K_XP pin can not be used as a GPIO in this case.\n- \"Internal 8.5MHz oscillator divided by 256\" option results in higher\n        deep sleep current (by 5uA) but has better frequency stability than\n        the internal 150kHz oscillator. It does not require external components.");

            choice.Option(Esp32RtcClkSrc.IntRc, "ESP32_RTC_CLK_SRC_INT_RC", "Internal 150kHz RC oscillator");

            choice.Option(Esp32RtcClkSrc.ExtXtal, "ESP32_RTC_CLK_SRC_EXT_XTAL", "External 32kHz crystal");
            if (choice.Is(Esp32RtcClkSrc.ExtXtal))
            {
                Symbols.EspSystemRtcExtXtal.Raw = "y";
            }

            choice.Option(Esp32RtcClkSrc.ExtOsc, "ESP32_RTC_CLK_SRC_EXT_OSC", "External 32kHz oscillator at 32K_XN pin");

            choice.Option(Esp32RtcClkSrc.Int8md256, "ESP32_RTC_CLK_SRC_INT_8MD256", "Internal 8.5MHz oscillator, divided by 256 (~33kHz)");
        });
    }
}

internal sealed class Esp32DacConfigurationMenu : Menu
{
    public enum Esp32DacMode { Shot }
    public Config<string> Esp32DacDevpath { get; private set; } = null!;
    public Choice<Esp32DacMode> SelectedEsp32DacMode { get; private set; } = null!;

    internal Esp32DacConfigurationMenu() : base("DAC Configuration")
    {
        Esp32DacDevpath = this.Config<string>("ESP32_DAC_DEVPATH")
            .Prompt("DAC device path")
            .Default("/dev/dac0");

        SelectedEsp32DacMode = this.Choice<Esp32DacMode>("ESP32_DAC_MODE", choice =>
        {
            choice.Prompt("DAC mode of operation");
            choice.Default(Esp32DacMode.Shot);
            choice.Help("One-shot mode requires to write every single value with a write call while\nretaining the last value on output.\n\nFollowing modes are not implemented yet.\nTimer mode utilizes timer IRQs to call handler which can manage the write.\nDMA is using a ring buffer accessed directly by the driver.\nCosine Wave Generator can output preset wave without the need to generate\nthe data and write in memory.");

            choice.Option(Esp32DacMode.Shot, "ESP32_DAC_MODE_ONE_SHOT", "One-shot mode")
                .Help("One-shot mode requires to write every single value with a write call while\nretaining the last value on output.");
        });
    }
}

internal sealed class Esp32LedcConfigurationMenu : Menu
{
    public Config<bool> Esp32LedcTim0 { get; private set; } = null!;
    public Config<int> Esp32LedcTim0Channels { get; private set; } = null!;
    public Config<bool> Esp32LedcTim1 { get; private set; } = null!;
    public Config<int> Esp32LedcTim1Channels { get; private set; } = null!;
    public Config<bool> Esp32LedcTim2 { get; private set; } = null!;
    public Config<int> Esp32LedcTim2Channels { get; private set; } = null!;
    public Config<bool> Esp32LedcTim3 { get; private set; } = null!;
    public Config<int> Esp32LedcTim3Channels { get; private set; } = null!;
    public Config<int> Esp32LedcChannel0Pin { get; private set; } = null!;
    public Config<int> Esp32LedcChannel1Pin { get; private set; } = null!;
    public Config<int> Esp32LedcChannel2Pin { get; private set; } = null!;
    public Config<int> Esp32LedcChannel3Pin { get; private set; } = null!;
    public Config<int> Esp32LedcChannel4Pin { get; private set; } = null!;
    public Config<int> Esp32LedcChannel5Pin { get; private set; } = null!;
    public Config<int> Esp32LedcChannel6Pin { get; private set; } = null!;
    public Config<int> Esp32LedcChannel7Pin { get; private set; } = null!;

    internal Esp32LedcConfigurationMenu() : base("LEDC Configuration")
    {
        Esp32LedcTim0 = this.Config<bool>("ESP32_LEDC_TIM0", isMenu: true)
            .Prompt("Timer 0")
            .Default(false);

        if (Esp32LedcTim0.Value)
        {
            Esp32LedcTim0Channels = this.Config<int>("ESP32_LEDC_TIM0_CHANNELS")
                .Prompt("Number of Timer 0 channels")
                .Default(2);
        }

        Esp32LedcTim1 = this.Config<bool>("ESP32_LEDC_TIM1", isMenu: true)
            .Prompt("Timer 1")
            .Default(false);

        if (Esp32LedcTim1.Value)
        {
            Esp32LedcTim1Channels = this.Config<int>("ESP32_LEDC_TIM1_CHANNELS")
                .Prompt("Number of Timer 1 channels")
                .Default(2);
        }

        Esp32LedcTim2 = this.Config<bool>("ESP32_LEDC_TIM2", isMenu: true)
            .Prompt("Timer 2")
            .Default(false);

        if (Esp32LedcTim2.Value)
        {
            Esp32LedcTim2Channels = this.Config<int>("ESP32_LEDC_TIM2_CHANNELS")
                .Prompt("Number of Timer 2 channels")
                .Default(2);
        }

        Esp32LedcTim3 = this.Config<bool>("ESP32_LEDC_TIM3", isMenu: true)
            .Prompt("Timer 3")
            .Default(false);

        if (Esp32LedcTim3.Value)
        {
            Esp32LedcTim3Channels = this.Config<int>("ESP32_LEDC_TIM3_CHANNELS")
                .Prompt("Number of Timer 3 channels")
                .Default(2);
        }

        Esp32LedcChannel0Pin = this.Config<int>("ESP32_LEDC_CHANNEL0_PIN")
            .Prompt("Channel 0 pin")
            .Default(2);

        Esp32LedcChannel1Pin = this.Config<int>("ESP32_LEDC_CHANNEL1_PIN")
            .Prompt("Channel 1 pin")
            .Default(3);

        Esp32LedcChannel2Pin = this.Config<int>("ESP32_LEDC_CHANNEL2_PIN")
            .Prompt("Channel 2 pin")
            .Default(4);

        Esp32LedcChannel3Pin = this.Config<int>("ESP32_LEDC_CHANNEL3_PIN")
            .Prompt("Channel 3 pin")
            .Default(5);

        Esp32LedcChannel4Pin = this.Config<int>("ESP32_LEDC_CHANNEL4_PIN")
            .Prompt("Channel 4 pin")
            .Default(6);

        Esp32LedcChannel5Pin = this.Config<int>("ESP32_LEDC_CHANNEL5_PIN")
            .Prompt("Channel 5 pin")
            .Default(7);

        Esp32LedcChannel6Pin = this.Config<int>("ESP32_LEDC_CHANNEL6_PIN")
            .Prompt("Channel 6 pin")
            .Default(8);

        Esp32LedcChannel7Pin = this.Config<int>("ESP32_LEDC_CHANNEL7_PIN")
            .Prompt("Channel 7 pin")
            .Default(9);
    }
}

internal sealed class Esp32McpwmConfigurationMenu : Menu
{
    public Config<bool> EspMcpwmMotor { get; private set; } = null!;
    public Esp32McpwmMotorConfigurationMenu McpwmMotorConfiguration { get; private set; } = null!;
    public Config<bool> EspMcpwmCapture { get; private set; } = null!;
    public Config<bool> EspMcpwmCaptureCh0 { get; private set; } = null!;
    public Config<int> EspMcpwmCaptureCh0Gpio { get; private set; } = null!;
    public Config<bool> EspMcpwmCaptureCh1 { get; private set; } = null!;
    public Config<int> EspMcpwmCaptureCh1Gpio { get; private set; } = null!;
    public Config<bool> EspMcpwmCaptureCh2 { get; private set; } = null!;
    public Config<int> EspMcpwmCaptureCh2Gpio { get; private set; } = null!;
    public Config<bool> EspMcpwmTestLoopback { get; private set; } = null!;

    internal Esp32McpwmConfigurationMenu() : base("MCPWM Configuration")
    {
        EspMcpwmMotor = this.Config<bool>("ESP_MCPWM_MOTOR")
            .Prompt("MCPWM Motor Support")
            .Default(false);

        if (EspMcpwmMotor.Value)
        {
            McpwmMotorConfiguration = this.Add(new Esp32McpwmMotorConfigurationMenu());
        }

        if (Symbols.EspMcpwm.Value)
        {
            EspMcpwmCapture = this.Config<bool>("ESP_MCPWM_CAPTURE")
                .Prompt("MCPWM Capture Submodule")
                .Default(false)
                .Help("Enables the use of the MCPWM capture submodule.");
            if (Symbols.EspMcpwmCapture.Value)
            {
                Symbols.Capture.Value = true;
            }
        }

        if (EspMcpwmCapture.Value)
        {
            EspMcpwmCaptureCh0 = this.Config<bool>("ESP_MCPWM_CAPTURE_CH0")
                .Prompt("Capture Channel 0")
                .Default(false)
                .Help("Enables capture on channel 0.");

            if (EspMcpwmCaptureCh0.Value)
            {
                EspMcpwmCaptureCh0Gpio = this.Config<int>("ESP_MCPWM_CAPTURE_CH0_GPIO")
                    .Prompt("GPIO Pin")
                    .Default(12)
                    .Help("GPIO pin assigned to capture channel 0.");
            }

            EspMcpwmCaptureCh1 = this.Config<bool>("ESP_MCPWM_CAPTURE_CH1")
                .Prompt("Capture Channel 1")
                .Default(false)
                .Help("Enables capture on channel 1.");

            if (EspMcpwmCaptureCh1.Value)
            {
                EspMcpwmCaptureCh1Gpio = this.Config<int>("ESP_MCPWM_CAPTURE_CH1_GPIO")
                    .Prompt("GPIO Pin")
                    .Default(15)
                    .Help("GPIO pin assigned to capture channel 1.");
            }

            EspMcpwmCaptureCh2 = this.Config<bool>("ESP_MCPWM_CAPTURE_CH2")
                .Prompt("Capture Channel 2")
                .Default(false)
                .Help("Enables capture on channel 2.");

            if (EspMcpwmCaptureCh2.Value)
            {
                EspMcpwmCaptureCh2Gpio = this.Config<int>("ESP_MCPWM_CAPTURE_CH2_GPIO")
                    .Prompt("GPIO Pin")
                    .Default(16)
                    .Help("GPIO pin assigned to capture channel 2.");
            }
        }

        if (Symbols.Experimental.Value)
        {
            EspMcpwmTestLoopback = this.Config<bool>("ESP_MCPWM_TEST_LOOPBACK")
                .Prompt("MCPWM loopback test mode")
                .Default(false)
                .Help("This enables a lower-half driver-specific loopback test\nmode that attaches a capture device to the PWM output on\nmotor tests.");
        }
    }
}

internal sealed class Esp32AdcConfigurationMenu : Menu
{
    public enum EspressifAdc1Attenuation { Value0, Value25, Value6, Value12 }
    public enum EspressifAdc1Mode { OneShot, Continuous }
    public enum EspressifAdc2Attenuation { Value0, Value25, Value6, Value12 }
    public enum EspressifAdc2Mode { OneShot, Continuous }
    public Config<string> EspressifAdc1Devname { get; private set; } = null!;
    public Choice<EspressifAdc1Attenuation> SelectedEspressifAdc1Attenuation { get; private set; } = null!;
    public Config<int> EspressifAdc1Attenuation2 { get; private set; } = null!;
    public Choice<EspressifAdc1Mode> SelectedEspressifAdc1Mode { get; private set; } = null!;
    public Esp32Adc1ChannelSelectionMenu Adc1ChannelSelection { get; private set; } = null!;
    public Config<string> EspressifAdc2Devname { get; private set; } = null!;
    public Choice<EspressifAdc2Attenuation> SelectedEspressifAdc2Attenuation { get; private set; } = null!;
    public Config<int> EspressifAdc2Attenuation2 { get; private set; } = null!;
    public Choice<EspressifAdc2Mode> SelectedEspressifAdc2Mode { get; private set; } = null!;
    public Esp32Adc2ChannelSelectionMenu Adc2ChannelSelection { get; private set; } = null!;

    internal Esp32AdcConfigurationMenu() : base("ADC Configuration")
    {
        if (Symbols.EspressifAdc1.Value)
        {
            EspressifAdc1Devname = this.Config<string>("ESPRESSIF_ADC_1_DEVNAME")
                .Prompt("ADC 1 Device Name")
                .Default("/dev/adc0");

            SelectedEspressifAdc1Attenuation = this.Choice<EspressifAdc1Attenuation>("ESPRESSIF_ADC_1_ATTENUATION", choice =>
            {
                choice.Prompt("ADC 1 Input Attenuation");
                choice.Default(EspressifAdc1Attenuation.Value12);
                choice.Help("Select input attenuation for the ADC unit.\nRelates to maximum measurable input voltage.\nSee ESP32 Technical Reference Manual for details.");

                choice.Option(EspressifAdc1Attenuation.Value0, "ESPRESSIF_ADC_1_ATTEN_0", "0 dB (1.1 V)");

                choice.Option(EspressifAdc1Attenuation.Value25, "ESPRESSIF_ADC_1_ATTEN_2_5", "2.5 dB (1.47 V)");

                choice.Option(EspressifAdc1Attenuation.Value6, "ESPRESSIF_ADC_1_ATTEN_6", "6 dB (2.2 V)");

                choice.Option(EspressifAdc1Attenuation.Value12, "ESPRESSIF_ADC_1_ATTEN_12", "12 dB (4.4 V)");
            });

            EspressifAdc1Attenuation2 = this.Config<int>("ESPRESSIF_ADC_1_ATTENUATION")
                .Default(0, when: () => SelectedEspressifAdc1Attenuation.Is(EspressifAdc1Attenuation.Value0))
                .Default(1, when: () => SelectedEspressifAdc1Attenuation.Is(EspressifAdc1Attenuation.Value25))
                .Default(2, when: () => SelectedEspressifAdc1Attenuation.Is(EspressifAdc1Attenuation.Value6))
                .Default(3, when: () => SelectedEspressifAdc1Attenuation.Is(EspressifAdc1Attenuation.Value12));

            SelectedEspressifAdc1Mode = this.Choice<EspressifAdc1Mode>("ESPRESSIF_ADC_1_MODE", choice =>
            {
                choice.Prompt("ADC 1 Mode");
                choice.Default(EspressifAdc1Mode.OneShot);
                choice.Help("Select operating mode for ADC 1.");

                choice.Option(EspressifAdc1Mode.OneShot, "ESPRESSIF_ADC_1_MODE_ONE_SHOT", "One-Shot Mode");

                choice.Option(EspressifAdc1Mode.Continuous, "ESPRESSIF_ADC_1_MODE_CONTINUOUS", "Continuous Mode");
            });

            Adc1ChannelSelection = this.Add(new Esp32Adc1ChannelSelectionMenu());
        }

        if (Symbols.EspressifAdc2.Value)
        {
            EspressifAdc2Devname = this.Config<string>("ESPRESSIF_ADC_2_DEVNAME")
                .Prompt("ADC 2 Device Name")
                .Default("/dev/adc1");

            SelectedEspressifAdc2Attenuation = this.Choice<EspressifAdc2Attenuation>("ESPRESSIF_ADC_2_ATTENUATION", choice =>
            {
                choice.Prompt("ADC 2 Input Attenuation");
                choice.Default(EspressifAdc2Attenuation.Value12);
                choice.Help("Select input attenuation for the ADC unit.\nRelates to maximum measurable input voltage (Vmax) and the internal ADC reference voltage (approx. 1100 mV).\nSee ESP32 Technical Reference Manual for details.");

                choice.Option(EspressifAdc2Attenuation.Value0, "ESPRESSIF_ADC_2_ATTEN_0", "0 dB (1.1 V)");

                choice.Option(EspressifAdc2Attenuation.Value25, "ESPRESSIF_ADC_2_ATTEN_2_5", "2.5 dB (1.47 V)");

                choice.Option(EspressifAdc2Attenuation.Value6, "ESPRESSIF_ADC_2_ATTEN_6", "6 dB (2.2 V)");

                choice.Option(EspressifAdc2Attenuation.Value12, "ESPRESSIF_ADC_2_ATTEN_12", "12 dB (4.4 V)");
            });

            EspressifAdc2Attenuation2 = this.Config<int>("ESPRESSIF_ADC_2_ATTENUATION")
                .Default(0, when: () => SelectedEspressifAdc2Attenuation.Is(EspressifAdc2Attenuation.Value0))
                .Default(1, when: () => SelectedEspressifAdc2Attenuation.Is(EspressifAdc2Attenuation.Value25))
                .Default(2, when: () => SelectedEspressifAdc2Attenuation.Is(EspressifAdc2Attenuation.Value6))
                .Default(3, when: () => SelectedEspressifAdc2Attenuation.Is(EspressifAdc2Attenuation.Value12));

            SelectedEspressifAdc2Mode = this.Choice<EspressifAdc2Mode>("ESPRESSIF_ADC_2_MODE", choice =>
            {
                choice.Prompt("ADC 2 Mode");
                choice.Default(EspressifAdc2Mode.OneShot);
                choice.Help("Select operating mode for ADC 2.");

                choice.Option(EspressifAdc2Mode.OneShot, "ESPRESSIF_ADC_2_MODE_ONE_SHOT", "One-Shot Mode");

                choice.Option(EspressifAdc2Mode.Continuous, "ESPRESSIF_ADC_2_MODE_CONTINUOUS", "Continuous Mode");
            });

            Adc2ChannelSelection = this.Add(new Esp32Adc2ChannelSelectionMenu());
        }
    }
}

internal sealed class Esp32BootloaderAndImageConfigurationMenu : Menu
{
    public enum TargetSlotForImageFlashing { Primary, Secondary }
    public Config<bool> EspressifSimpleBoot { get; private set; } = null!;
    public Config<bool> Esp32AppFormatLegacy { get; private set; } = null!;
    public Config<bool> Esp32AppFormatMcuboot { get; private set; } = null!;
    public Choice<TargetSlotForImageFlashing> SelectedTargetSlotForImageFlashing { get; private set; } = null!;
    public Config<string> Esp32McubootVersion { get; private set; } = null!;
    public Config<int> Esp32AppMcubootHeaderSize { get; private set; } = null!;
    public Config<Hex> Esp32PartitionTableOffsetDefault { get; private set; } = null!;
    public Config<bool> Esp32CustomPartitionTableOffset { get; private set; } = null!;
    public Config<Hex> Esp32PartitionTableOffset { get; private set; } = null!;
    public Config<Hex> Esp32PartitionTableOffset2 { get; private set; } = null!;
    public Config<Hex> Esp32UserImageOffset { get; private set; } = null!;
    public Config<bool> Esp32UserDataExtmem { get; private set; } = null!;

    internal Esp32BootloaderAndImageConfigurationMenu() : base("Bootloader and Image Configuration")
    {
        if (!Symbols.Esp32AppFormatMcuboot.Value && !Symbols.Esp32AppFormatLegacy.Value)
        {
            EspressifSimpleBoot = this.Config<bool>("ESPRESSIF_SIMPLE_BOOT")
                .Default(true);
        }

        Esp32AppFormatLegacy = this.Config<bool>("ESP32_APP_FORMAT_LEGACY")
            .Prompt("Enable legacy IDF bootloader format")
            .Default(true, when: static () => Symbols.BuildProtected.Value)
            .Help("This is the legacy application image format, as supported by the ESP-IDF\n2nd stage bootloader.");

        if (!Symbols.McubootBootloader.Value)
        {
            Esp32AppFormatMcuboot = this.Config<bool>("ESP32_APP_FORMAT_MCUBOOT")
                .Prompt("Enable MCUboot-bootable format")
                .Default(false)
                .Help("Enables the Espressif port of MCUboot to be used as 2nd stage bootloader.");
            if (Symbols.Esp32AppFormatMcuboot.Value)
            {
                Symbols.EspressifBootloaderMcuboot.Value = true;
                Symbols.Esp32HaveOtaPartition.Value = true;
            }
        }

        if (Symbols.Esp32HaveOtaPartition.Value)
        {
            SelectedTargetSlotForImageFlashing = this.Choice<TargetSlotForImageFlashing>(choice =>
            {
                choice.Prompt("Target slot for image flashing");
                choice.Default(TargetSlotForImageFlashing.Primary);
                choice.Help("Slot to which ESPTOOL will flash the generated binary image.");

                choice.Option(TargetSlotForImageFlashing.Primary, "ESP32_ESPTOOL_TARGET_PRIMARY", "Application image primary slot")
                    .Help("This assumes that the generated image is already pre-validated.\nThis is the recommended option for the initial stages of the\napplication firmware image development.");

                choice.Option(TargetSlotForImageFlashing.Secondary, "ESP32_ESPTOOL_TARGET_SECONDARY", "Application image secondary slot")
                    .Help("The application needs to confirm the generated image as valid,\notherwise the bootloader may consider it invalid and perform the\nrollback of the update after a reset.\nThis is the choice most suitable for the development and verification\nof a secure firmware update workflow.");
            });
        }

        if (Esp32AppFormatMcuboot.Value)
        {
            Esp32McubootVersion = this.Config<string>("ESP32_MCUBOOT_VERSION")
                .Prompt("MCUboot version")
                .Default("8a07053d42e592c85cb35b79c4de1b7749943387");
        }

        if (Esp32AppFormatMcuboot.Value)
        {
            Esp32AppMcubootHeaderSize = this.Config<int>("ESP32_APP_MCUBOOT_HEADER_SIZE")
                .Prompt("Application image header size (in bytes)")
                .Default(32);
        }

        if (Esp32AppFormatLegacy.Value)
        {
            Esp32PartitionTableOffsetDefault = this.Config<Hex>("ESP32_PARTITION_TABLE_OFFSET_DEFAULT")
                .Default(static () => RuleValue.From("0x8000"));
        }

        if (Esp32AppFormatLegacy.Value)
        {
            Esp32CustomPartitionTableOffset = this.Config<bool>("ESP32_CUSTOM_PARTITION_TABLE_OFFSET")
                .Prompt("Customize partition table offset")
                .Default(false)
                .Help("Enable to select the offset of the partition table in the flash.");
        }

        if (Esp32CustomPartitionTableOffset.Value)
        {
            if (Esp32AppFormatLegacy.Value)
            {
                Esp32PartitionTableOffset = this.Config<Hex>("ESP32_PARTITION_TABLE_OFFSET")
                    .Prompt("Partition Table offset")
                    .Default(static () => Symbols.Esp32PartitionTableOffsetDefault.Raw);
            }
        }

        if (!Esp32CustomPartitionTableOffset.Value)
        {
            if (Esp32AppFormatLegacy.Value)
            {
                Esp32PartitionTableOffset2 = this.Config<Hex>("ESP32_PARTITION_TABLE_OFFSET")
                    .Default(static () => Symbols.Esp32PartitionTableOffsetDefault.Raw);
            }
        }

        if (Symbols.BuildProtected.Value)
        {
            Esp32UserImageOffset = this.Config<Hex>("ESP32_USER_IMAGE_OFFSET")
                .Prompt("User image offset")
                .Default(static () => RuleValue.From("0x90000"))
                .Help("Offset in SPI Flash for flashing the User application firmware image.");

            if (Symbols.Esp32Spiram.Value && Symbols.Experimental.Value)
            {
                Esp32UserDataExtmem = this.Config<bool>("ESP32_USER_DATA_EXTMEM")
                    .Prompt("Allocate user data in SPI RAM (READ HELP FIRST)")
                    .Default(false)
                    .Help("Allocate all data from User application firmware image in the external\nSPI RAM.\n\nEnabling this configuration comes with the restriction of running the Userspace\nwith high privilege (same as Kernel space), which in turn makes the execution\nunder Protected Mode not really protected.\n\nThis feature is intended to allow experimentation of Protected Mode on ESP32 and\nshould not be used in production. Protected mode on ESP32 is only supported with\nPSRAM disabled.");
            }
        }

        this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Arch.Xtensa.Src.Esp32.Esp32SecurityMenu>();
    }
}

internal sealed class Esp32McpwmMotorConfigurationMenu : Menu
{
    public Config<bool> EspMcpwmMotorBdc { get; private set; } = null!;
    public Config<bool> EspMcpwmMotorCh0 { get; private set; } = null!;
    public Config<int> EspMcpwmMotorCh0PwmaGpio { get; private set; } = null!;
    public Config<int> EspMcpwmMotorCh0PwmbGpio { get; private set; } = null!;
    public Config<int> EspMcpwmMotorCh0PwmFreq { get; private set; } = null!;
    public Config<bool> EspMcpmwMotorCh0Fault { get; private set; } = null!;
    public Config<int> EspMcpmwMotorCh0FaultGpio { get; private set; } = null!;
    public Config<bool> EspMcpwmMotorCh1 { get; private set; } = null!;
    public Config<int> EspMcpwmMotorCh1PwmaGpio { get; private set; } = null!;
    public Config<int> EspMcpwmMotorCh1PwmbGpio { get; private set; } = null!;

    internal Esp32McpwmMotorConfigurationMenu() : base("MCPWM Motor Configuration")
    {
        if (Symbols.EspMcpwm.Value)
        {
            if (Symbols.EspMcpwmMotor.Value)
            {
                EspMcpwmMotorBdc = this.Config<bool>("ESP_MCPWM_MOTOR_BDC")
                    .Prompt("Brushed DC Motor Control")
                    .Default(false)
                    .Help("Enables the use of the MCPWM submodule for control of brushed DC\nmotor.");
                if (Symbols.EspMcpwmMotorBdc.Value)
                {
                    Symbols.Motor.Value = true;
                    Symbols.MotorUpper.Value = true;
                    Symbols.MotorUpperHaveSpeed.Value = true;
                }
            }
        }

        if (EspMcpwmMotorBdc.Value)
        {
            EspMcpwmMotorCh0 = this.Config<bool>("ESP_MCPWM_MOTOR_CH0")
                .Prompt("Motor Control Channel 0")
                .Default(false)
                .Help("Enables motor control on channel 0.");

            if (EspMcpwmMotorCh0.Value)
            {
                EspMcpwmMotorCh0PwmaGpio = this.Config<int>("ESP_MCPWM_MOTOR_CH0_PWMA_GPIO")
                    .Prompt("Output Pin PWM_A")
                    .Default(15)
                    .Help("Output pin assigned to channel 0 PWM output PWM_A.");

                EspMcpwmMotorCh0PwmbGpio = this.Config<int>("ESP_MCPWM_MOTOR_CH0_PWMB_GPIO")
                    .Prompt("Output Pin PWM_B")
                    .Default(16)
                    .Help("Output pin assigned to channel 0 PWM output PWM_B.");

                EspMcpwmMotorCh0PwmFreq = this.Config<int>("ESP_MCPWM_MOTOR_CH0_PWM_FREQ")
                    .Prompt("PWM output frequency for channel 0 [Hz]")
                    .Default(1000)
                    .Help("Select PWM frequency for channel 0.\nMinimum is 25 Hz and maximum is 3000 Hz.");

                EspMcpmwMotorCh0Fault = this.Config<bool>("ESP_MCPMW_MOTOR_CH0_FAULT")
                    .Prompt("Enable fault for channel 0")
                    .Default(false)
                    .Help("Enables the use of a fault pin to quickly stop the motor when\na GPIO pin pulled high.");

                if (EspMcpmwMotorCh0Fault.Value)
                {
                    EspMcpmwMotorCh0FaultGpio = this.Config<int>("ESP_MCPMW_MOTOR_CH0_FAULT_GPIO")
                        .Prompt("GPIO Pin for fault detection")
                        .Default(10)
                        .Help("Input pin assigned to channel 0 fault indicator.");
                }
            }

            EspMcpwmMotorCh1 = this.Config<bool>("ESP_MCPWM_MOTOR_CH1")
                .Prompt("Motor Control Channel 1")
                .Default(false)
                .Help("Enables motor control on channel 1.");

            if (EspMcpwmMotorCh1.Value)
            {
                EspMcpwmMotorCh1PwmaGpio = this.Config<int>("ESP_MCPWM_MOTOR_CH1_PWMA_GPIO")
                    .Prompt("Output Pin CH1 PWM_A")
                    .Default(15)
                    .Help("Output pin assigned to channel 1 PWM output PWM_A.");

                EspMcpwmMotorCh1PwmbGpio = this.Config<int>("ESP_MCPWM_MOTOR_CH1_PWMB_GPIO")
                    .Prompt("Output Pin CH1 PWM_B")
                    .Default(16)
                    .Help("Output pin assigned to channel 1 PWM output PWM_B.");
            }
        }
    }
}

internal sealed class Esp32Adc1ChannelSelectionMenu : Menu
{
    public Config<bool> EspressifAdc1Ch0 { get; private set; } = null!;
    public Config<bool> EspressifAdc1Ch1 { get; private set; } = null!;
    public Config<bool> EspressifAdc1Ch2 { get; private set; } = null!;
    public Config<bool> EspressifAdc1Ch3 { get; private set; } = null!;
    public Config<bool> EspressifAdc1Ch4 { get; private set; } = null!;
    public Config<bool> EspressifAdc1Ch5 { get; private set; } = null!;
    public Config<bool> EspressifAdc1Ch6 { get; private set; } = null!;
    public Config<bool> EspressifAdc1Ch7 { get; private set; } = null!;

    internal Esp32Adc1ChannelSelectionMenu() : base("ADC 1 Channel Selection")
    {
        EspressifAdc1Ch0 = this.Config<bool>("ESPRESSIF_ADC_1_CH0")
            .Prompt("Channel 0")
            .Default(true);

        EspressifAdc1Ch1 = this.Config<bool>("ESPRESSIF_ADC_1_CH1")
            .Prompt("Channel 1")
            .Default(false);

        EspressifAdc1Ch2 = this.Config<bool>("ESPRESSIF_ADC_1_CH2")
            .Prompt("Channel 2")
            .Default(false);

        EspressifAdc1Ch3 = this.Config<bool>("ESPRESSIF_ADC_1_CH3")
            .Prompt("Channel 3")
            .Default(true);

        EspressifAdc1Ch4 = this.Config<bool>("ESPRESSIF_ADC_1_CH4")
            .Prompt("Channel 4")
            .Default(true);

        EspressifAdc1Ch5 = this.Config<bool>("ESPRESSIF_ADC_1_CH5")
            .Prompt("Channel 5")
            .Default(false);

        EspressifAdc1Ch6 = this.Config<bool>("ESPRESSIF_ADC_1_CH6")
            .Prompt("Channel 6")
            .Default(false);

        EspressifAdc1Ch7 = this.Config<bool>("ESPRESSIF_ADC_1_CH7")
            .Prompt("Channel 7")
            .Default(false);
    }
}

internal sealed class Esp32Adc2ChannelSelectionMenu : Menu
{
    public Config<bool> EspressifAdc2Ch0 { get; private set; } = null!;
    public Config<bool> EspressifAdc2Ch1 { get; private set; } = null!;
    public Config<bool> EspressifAdc2Ch2 { get; private set; } = null!;
    public Config<bool> EspressifAdc2Ch3 { get; private set; } = null!;
    public Config<bool> EspressifAdc2Ch4 { get; private set; } = null!;
    public Config<bool> EspressifAdc2Ch5 { get; private set; } = null!;
    public Config<bool> EspressifAdc2Ch6 { get; private set; } = null!;
    public Config<bool> EspressifAdc2Ch7 { get; private set; } = null!;
    public Config<bool> EspressifAdc2Ch8 { get; private set; } = null!;
    public Config<bool> EspressifAdc2Ch9 { get; private set; } = null!;

    internal Esp32Adc2ChannelSelectionMenu() : base("ADC 2 Channel Selection")
    {
        EspressifAdc2Ch0 = this.Config<bool>("ESPRESSIF_ADC_2_CH0")
            .Prompt("Channel 0")
            .Default(true);

        EspressifAdc2Ch1 = this.Config<bool>("ESPRESSIF_ADC_2_CH1")
            .Prompt("Channel 1")
            .Default(false);

        EspressifAdc2Ch2 = this.Config<bool>("ESPRESSIF_ADC_2_CH2")
            .Prompt("Channel 2")
            .Default(true);

        EspressifAdc2Ch3 = this.Config<bool>("ESPRESSIF_ADC_2_CH3")
            .Prompt("Channel 3")
            .Default(true);

        EspressifAdc2Ch4 = this.Config<bool>("ESPRESSIF_ADC_2_CH4")
            .Prompt("Channel 4")
            .Default(false);

        EspressifAdc2Ch5 = this.Config<bool>("ESPRESSIF_ADC_2_CH5")
            .Prompt("Channel 5")
            .Default(false);

        EspressifAdc2Ch6 = this.Config<bool>("ESPRESSIF_ADC_2_CH6")
            .Prompt("Channel 6")
            .Default(false);

        EspressifAdc2Ch7 = this.Config<bool>("ESPRESSIF_ADC_2_CH7")
            .Prompt("Channel 7")
            .Default(false);

        EspressifAdc2Ch8 = this.Config<bool>("ESPRESSIF_ADC_2_CH8")
            .Prompt("Channel 8")
            .Default(false);

        EspressifAdc2Ch9 = this.Config<bool>("ESPRESSIF_ADC_2_CH9")
            .Prompt("Channel 9")
            .Default(false);
    }
}
