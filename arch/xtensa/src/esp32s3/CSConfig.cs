using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Arch.Xtensa.Src.Esp32s3;

internal sealed class Esp32s3Menu : Menu
{
    public enum Esp32S3ChipSelection { Esp32s3wroom1n4, Esp32s3wroom1n8r2, Esp32s3wroom1n8r8, Esp32s3wroom1n16r8, Esp32s3wroom1n16r16v, Esp32s3wroom2n16r8v, Esp32s3wroom2n32r8v, Esp32s3mini1n8, Esp32s3custom }
    public enum Esp32s3DefaultCpuFreq { Value80, Value160, Value240 }
    public enum Esp32s3UniversalMacAddresses { Two, Four }
    public Choice<Esp32S3ChipSelection> SelectedEsp32S3ChipSelection { get; private set; } = null!;
    public Config<string> EspressifChipSeries { get; private set; } = null!;
    public Config<int> EspressifNumCpus { get; private set; } = null!;
    public Choice<Esp32s3DefaultCpuFreq> SelectedEsp32s3DefaultCpuFreq { get; private set; } = null!;
    public Config<int> Esp32s3DefaultCpuFreqMhz { get; private set; } = null!;
    public Esp32s3CacheConfigurationMenu CacheConfiguration { get; private set; } = null!;
    public Config<bool> Esp32s3UlpCoprocEnabled { get; private set; } = null!;
    public Config<int> Esp32s3UlpCoprocReserveMem { get; private set; } = null!;
    public Config<bool> Esp32s3Flash4m { get; private set; } = null!;
    public Config<bool> Esp32s3Flash8m { get; private set; } = null!;
    public Config<bool> Esp32s3Flash16m { get; private set; } = null!;
    public Config<bool> Esp32s3Flash32m { get; private set; } = null!;
    public Config<bool> Esp32s3EsptoolpyNoStub { get; private set; } = null!;
    public Config<bool> Esp32s3FlashDetect { get; private set; } = null!;
    public Config<bool> Esp32s3Psram2m { get; private set; } = null!;
    public Config<bool> Esp32s3Psram8m { get; private set; } = null!;
    public Config<bool> Esp32s3Psram16m { get; private set; } = null!;
    public Config<bool> Esp32s3RunIram { get; private set; } = null!;
    public Esp32s3Esp32S3PeripheralSelectionMenu Esp32S3PeripheralSelection { get; private set; } = null!;
    public Esp32s3InterruptConfigurationMenu InterruptConfiguration { get; private set; } = null!;
    public Esp32s3SpiRamConfigurationMenu SpiRamConfiguration { get; private set; } = null!;
    public Esp32s3MemoryConfigurationMenu MemoryConfiguration { get; private set; } = null!;
    public Config<bool> Esp32s3GpioIrq { get; private set; } = null!;
    public Config<bool> Esp32s3RtcioIrq { get; private set; } = null!;
    public Esp32s3SpiConfigurationMenu SpiConfiguration { get; private set; } = null!;
    public Esp32s3UartConfigurationMenu UartConfiguration { get; private set; } = null!;
    public Esp32s3I2cConfigurationMenu I2cConfiguration { get; private set; } = null!;
    public Esp32s3TwaiDriverOptionsMenu TwaiDriverOptions { get; private set; } = null!;
    public Config<bool> Esp32s3Openeth { get; private set; } = null!;
    public Config<int> Esp32s3OpenethDmaRxBufferNum { get; private set; } = null!;
    public Choice<Esp32s3UniversalMacAddresses> SelectedEsp32s3UniversalMacAddresses { get; private set; } = null!;
    public Config<int> Esp32s3UniversalMacAddresses2 { get; private set; } = null!;
    public Esp32s3PhyMenu Phy { get; private set; } = null!;
    public Esp32s3TimerCounterConfigurationMenu TimerCounterConfiguration { get; private set; } = null!;
    public Esp32s3RtcConfigurationMenu RtcConfiguration { get; private set; } = null!;
    public Config<bool> Esp32s3Tickless { get; private set; } = null!;
    public Config<bool> Esp32s3Spiflash { get; private set; } = null!;
    public Esp32s3SpiFlashConfigurationMenu SpiFlashConfiguration { get; private set; } = null!;
    public Esp32s3LedcConfigurationMenu LedcConfiguration { get; private set; } = null!;
    public Esp32s3McpwmConfigurationMenu McpwmConfiguration { get; private set; } = null!;
    public Esp32s3AdcConfigurationMenu AdcConfiguration { get; private set; } = null!;
    public Esp32s3UsbOtgConfigurationMenu UsbOtgConfiguration { get; private set; } = null!;
    public Esp32s3LcdControllerConfigurationMenu LcdControllerConfiguration { get; private set; } = null!;
    public Esp32s3CameraDvpConfigurationMenu CameraDvpConfiguration { get; private set; } = null!;
    public Esp32s3SdMmcConfigurationMenu SdMmcConfiguration { get; private set; } = null!;
    public Esp32s3BootloaderAndImageConfigurationMenu BootloaderAndImageConfiguration { get; private set; } = null!;
    public Esp32s3AesAccelerateMenu AesAccelerate { get; private set; } = null!;

    internal Esp32s3Menu()
    {
        if (Symbols.ArchChipEsp32s3.Value)
        {
            this.Comment("ESP32-S3 Configuration Options");

            SelectedEsp32S3ChipSelection = this.Choice<Esp32S3ChipSelection>(choice =>
            {
                choice.Prompt("ESP32-S3 Chip Selection");
                choice.Default(Esp32S3ChipSelection.Esp32s3wroom1n4);

                choice.Option(Esp32S3ChipSelection.Esp32s3wroom1n4, "ARCH_CHIP_ESP32S3WROOM1N4", "ESP32-S3-WROOM-1-N4")
                    .Help("Generic module with an embedded ESP32-S3.\n\nThis chip comes with 4MB SPI Flash (quad).");
                if (choice.Is(Esp32S3ChipSelection.Esp32s3wroom1n4))
                {
                    Symbols.Esp32s3Flash4M.Value = true;
                    Symbols.ArchHaveI2creset.Value = true;
                }

                choice.Option(Esp32S3ChipSelection.Esp32s3wroom1n8r2, "ARCH_CHIP_ESP32S3WROOM1N8R2", "ESP32-S3-WROOM-1-N8R2")
                    .Help("Generic module with an embedded ESP32-S3.\n\nThis module comes with 8MB SPI Flash (quad) and 2MB PSRAM (quad).");
                if (choice.Is(Esp32S3ChipSelection.Esp32s3wroom1n8r2))
                {
                    Symbols.Esp32s3Flash8M.Value = true;
                    Symbols.Esp32s3Psram2M.Value = true;
                    Symbols.ArchHaveI2creset.Value = true;
                }

                choice.Option(Esp32S3ChipSelection.Esp32s3wroom1n8r8, "ARCH_CHIP_ESP32S3WROOM1N8R8", "ESP32-S3-WROOM-1-N8R8")
                    .Help("Generic module with an embedded ESP32-S3.\n\nThis module comes with 8MB SPI Flash (quad) and 8MB PSRAM (octal).");
                if (choice.Is(Esp32S3ChipSelection.Esp32s3wroom1n8r8))
                {
                    Symbols.Esp32s3Flash8M.Value = true;
                    Symbols.Esp32s3Psram8M.Value = true;
                    Symbols.ArchHaveI2creset.Value = true;
                }

                choice.Option(Esp32S3ChipSelection.Esp32s3wroom1n16r8, "ARCH_CHIP_ESP32S3WROOM1N16R8", "ESP32-S3-WROOM-1-N16R8")
                    .Help("Generic module with an embedded ESP32-S3.\n\nThis module comes with 16MB SPI Flash (quad) and 8MB PSRAM (octal).");
                if (choice.Is(Esp32S3ChipSelection.Esp32s3wroom1n16r8))
                {
                    Symbols.Esp32s3Flash16M.Value = true;
                    Symbols.Esp32s3Psram8M.Value = true;
                    Symbols.ArchHaveI2creset.Value = true;
                }

                choice.Option(Esp32S3ChipSelection.Esp32s3wroom1n16r16v, "ARCH_CHIP_ESP32S3WROOM1N16R16V", "ESP32-S3-WROOM-1-N16R16")
                    .Help("Generic module with an embedded ESP32-S3.\n\nThis module comes with 16MB SPI Flash (quad) and 16MB PSRAM (octal).");
                if (choice.Is(Esp32S3ChipSelection.Esp32s3wroom1n16r16v))
                {
                    Symbols.Esp32s3Flash16M.Value = true;
                    Symbols.Esp32s3Psram16M.Value = true;
                    Symbols.ArchHaveI2creset.Value = true;
                }

                choice.Option(Esp32S3ChipSelection.Esp32s3wroom2n16r8v, "ARCH_CHIP_ESP32S3WROOM2N16R8V", "ESP32-S3-WROOM-2-N16R8V")
                    .Help("Generic module with an embedded ESP32-S3.\n\nThis module comes with 16MB SPI Flash (octal) and 8MB PSRAM (octal).");
                if (choice.Is(Esp32S3ChipSelection.Esp32s3wroom2n16r8v))
                {
                    Symbols.Esp32s3Flash16M.Value = true;
                    Symbols.Esp32s3Psram8M.Value = true;
                    Symbols.ArchHaveI2creset.Value = true;
                }

                choice.Option(Esp32S3ChipSelection.Esp32s3wroom2n32r8v, "ARCH_CHIP_ESP32S3WROOM2N32R8V", "ESP32-S3-WROOM-2-N32R8V")
                    .Help("Generic module with an embedded ESP32-S3.\n\nThis module comes with 32MB SPI Flash (octal) and 8MB PSRAM (octal).");
                if (choice.Is(Esp32S3ChipSelection.Esp32s3wroom2n32r8v))
                {
                    Symbols.Esp32s3Flash32M.Value = true;
                    Symbols.Esp32s3Psram8M.Value = true;
                    Symbols.ArchHaveI2creset.Value = true;
                }

                choice.Option(Esp32S3ChipSelection.Esp32s3mini1n8, "ARCH_CHIP_ESP32S3MINI1N8", "ESP32-S3-MINI-1-N8")
                    .Help("Generic module with an embedded ESP32-S3.\n\nThis module comes with 8MB SPI Flash (quad).");
                if (choice.Is(Esp32S3ChipSelection.Esp32s3mini1n8))
                {
                    Symbols.Esp32s3Flash8M.Value = true;
                    Symbols.ArchHaveI2creset.Value = true;
                }

                choice.Option(Esp32S3ChipSelection.Esp32s3custom, "ARCH_CHIP_ESP32S3CUSTOM", "ESP32-S3-Custom-Module")
                    .Help("Generic module with an embedded ESP32-S3. Chip Flash Size should be selected\nunder SPI Flash Menu.");
                if (choice.Is(Esp32S3ChipSelection.Esp32s3custom))
                {
                    Symbols.ArchHaveI2creset.Value = true;
                }
            });

            EspressifChipSeries = this.Config<string>("ESPRESSIF_CHIP_SERIES")
                .Default("esp32s3");

            EspressifNumCpus = this.Config<int>("ESPRESSIF_NUM_CPUS")
                .Default(2);

            SelectedEsp32s3DefaultCpuFreq = this.Choice<Esp32s3DefaultCpuFreq>("ESP32S3_DEFAULT_CPU_FREQ", choice =>
            {
                choice.Prompt("CPU frequency");
                choice.Default(Esp32s3DefaultCpuFreq.Value240);
                choice.Help("CPU frequency to be set on application startup.");

                choice.Option(Esp32s3DefaultCpuFreq.Value80, "ESP32S3_DEFAULT_CPU_FREQ_80", "80 MHz");

                choice.Option(Esp32s3DefaultCpuFreq.Value160, "ESP32S3_DEFAULT_CPU_FREQ_160", "160 MHz");

                choice.Option(Esp32s3DefaultCpuFreq.Value240, "ESP32S3_DEFAULT_CPU_FREQ_240", "240 MHz");
            });

            Esp32s3DefaultCpuFreqMhz = this.Config<int>("ESP32S3_DEFAULT_CPU_FREQ_MHZ")
                .Default(80, when: () => SelectedEsp32s3DefaultCpuFreq.Is(Esp32s3DefaultCpuFreq.Value80))
                .Default(160, when: () => SelectedEsp32s3DefaultCpuFreq.Is(Esp32s3DefaultCpuFreq.Value160))
                .Default(240, when: () => SelectedEsp32s3DefaultCpuFreq.Is(Esp32s3DefaultCpuFreq.Value240));

            CacheConfiguration = this.Add(new Esp32s3CacheConfigurationMenu());

            Esp32s3UlpCoprocEnabled = this.Config<bool>("ESP32S3_ULP_COPROC_ENABLED")
                .Prompt("Enable Ultra Low Power (ULP) Coprocessor")
                .Default(false)
                .Help("Set to 'y' if you plan to load a firmware for the coprocessor.");
            if (Symbols.Esp32s3UlpCoprocEnabled.Value)
            {
                Symbols.EspressifUseUlpRiscvCore.Value = true;
            }

            Esp32s3UlpCoprocReserveMem = this.Config<int>("ESP32S3_ULP_COPROC_RESERVE_MEM")
                .Prompt("RTC slow memory reserved for coprocessor", when: () => Esp32s3UlpCoprocEnabled.Value)
                .Default(512, when: () => Esp32s3UlpCoprocEnabled.Value)
                .Range(static () => RuleValue.From("32"), static () => RuleValue.From("8176"), when: () => Esp32s3UlpCoprocEnabled.Value)
                .Default(0, when: () => !Esp32s3UlpCoprocEnabled.Value)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("0"), when: () => !Esp32s3UlpCoprocEnabled.Value)
                .Help("Bytes of memory to reserve for ULP coprocessor firmware & data.\nData is reserved at the beginning of RTC slow memory.");

            Esp32s3Flash4m = this.Config<bool>("ESP32S3_FLASH_4M")
                .Default(false);

            Esp32s3Flash8m = this.Config<bool>("ESP32S3_FLASH_8M")
                .Default(false);

            Esp32s3Flash16m = this.Config<bool>("ESP32S3_FLASH_16M")
                .Default(false);

            Esp32s3Flash32m = this.Config<bool>("ESP32S3_FLASH_32M")
                .Default(false);
            if (Symbols.Esp32s3Flash32M.Value)
            {
                Symbols.Esp32s3SpiFlashUse32BitAddress.Value = true;
            }

            Esp32s3EsptoolpyNoStub = this.Config<bool>("ESP32S3_ESPTOOLPY_NO_STUB")
                .Prompt("Disable download stub")
                .Default(false)
                .Help("The flasher tool sends a precompiled download stub first by default.\nThat stub allows things like compressed downloads and more.\nUsually you should not need to disable that feature.\nIt is only required to be disabled in certain scenarios when either\nSecure Boot V2 or Flash Encryption is enabled.");

            Esp32s3FlashDetect = this.Config<bool>("ESP32S3_FLASH_DETECT")
                .Prompt("Auto-detect FLASH size")
                .Default(true)
                .Help("Auto detect flash size when flashing.");

            Esp32s3Psram2m = this.Config<bool>("ESP32S3_PSRAM_2M")
                .Prompt("ESP32S3 PSRAM 2M")
                .Default(false);

            Esp32s3Psram8m = this.Config<bool>("ESP32S3_PSRAM_8M")
                .Prompt("ESP32S3 PSRAM 8M")
                .Default(false);

            Esp32s3Psram16m = this.Config<bool>("ESP32S3_PSRAM_16M")
                .Prompt("ESP32S3 PSRAM 16M")
                .Default(false);

            Esp32s3RunIram = this.Config<bool>("ESP32S3_RUN_IRAM")
                .Prompt("Run from IRAM")
                .Default(false)
                .Help("This loads all of NuttX inside IRAM. Used to test somewhat small\nimages that can fit entirely in IRAM.");

            Esp32S3PeripheralSelection = this.Add(new Esp32s3Esp32S3PeripheralSelectionMenu());

            InterruptConfiguration = this.Add(new Esp32s3InterruptConfigurationMenu());

            if (Symbols.Esp32s3Spiram.Value)
            {
                SpiRamConfiguration = this.Add(new Esp32s3SpiRamConfigurationMenu());
            }

            MemoryConfiguration = this.Add(new Esp32s3MemoryConfigurationMenu());

            Esp32s3GpioIrq = this.Config<bool>("ESP32S3_GPIO_IRQ")
                .Prompt("GPIO pin interrupts")
                .Default(false)
                .Help("This is a deprecated configuration symbol. Its kept for retrocompatibility only.\nUse \"CONFIG_ESPRESSIF_GPIO_IRQ\" instead.");
            if (Symbols.Esp32s3GpioIrq.Value)
            {
                Symbols.EspressifGpioIrq.Value = true;
            }

            Esp32s3RtcioIrq = this.Config<bool>("ESP32S3_RTCIO_IRQ")
                .Prompt("RTC IO interrupts")
                .Default(false)
                .Help("Enable support for RTC peripherals interrupts.");

            if (Symbols.Esp32s3Spi.Value)
            {
                SpiConfiguration = this.Add(new Esp32s3SpiConfigurationMenu());
            }

            if (Symbols.Esp32s3Uart.Value)
            {
                UartConfiguration = this.Add(new Esp32s3UartConfigurationMenu());
            }

            if (Symbols.Esp32s3I2c.Value)
            {
                I2cConfiguration = this.Add(new Esp32s3I2cConfigurationMenu());
            }

            if (Symbols.Esp32s3Twai.Value)
            {
                TwaiDriverOptions = this.Add(new Esp32s3TwaiDriverOptionsMenu());
            }

            if (!Symbols.EspressifWifi.Value)
            {
                Esp32s3Openeth = this.Config<bool>("ESP32S3_OPENETH")
                    .Prompt("Opencores Ethernet MAC")
                    .Default(false)
                    .Help("Enable ESP32S3 ethernet opencores support for use with QEMU.\nDisable this if you are using the real device.");
                if (Symbols.Esp32s3Openeth.Value)
                {
                    Symbols.Net.Value = true;
                    Symbols.SchedWorkqueue.Value = true;
                }
            }

            if (Esp32s3Openeth.Value)
            {
                Esp32s3OpenethDmaRxBufferNum = this.Config<int>("ESP32S3_OPENETH_DMA_RX_BUFFER_NUM")
                    .Prompt("Number of Ethernet DMA Rx buffers")
                    .Range(static () => RuleValue.From("1"), static () => RuleValue.From("64"))
                    .Default(4)
                    .Help("Number of DMA receive buffers, each buffer is 1600 bytes.");
            }

            if (Symbols.EspressifWifi.Value || Symbols.EspressifBle.Value)
            {
                SelectedEsp32s3UniversalMacAddresses = this.Choice<Esp32s3UniversalMacAddresses>("ESP32S3_UNIVERSAL_MAC_ADDRESSES", choice =>
                {
                    choice.Prompt("Number of universally administered (by IEEE) MAC address");
                    choice.Default(Esp32s3UniversalMacAddresses.Four);
                    choice.Help("Configure the number of universally administered (by IEEE) MAC addresses.\nDuring initialization, MAC addresses for each network interface are generated or derived from a\nsingle base MAC address.\nIf the number of universal MAC addresses is four, all four interfaces (WiFi station, WiFi softap,\nBluetooth and Ethernet) receive a universally administered MAC address. These are generated\nsequentially by adding 0, 1, 2 and 3 (respectively) to the final octet of the base MAC address.\nIf the number of universal MAC addresses is two, only two interfaces (WiFi station and Bluetooth)\nreceive a universally administered MAC address. These are generated sequentially by adding 0\nand 1 (respectively) to the base MAC address. The remaining two interfaces (WiFi softap and Ethernet)\nreceive local MAC addresses. These are derived from the universal WiFi station and Bluetooth MAC\naddresses, respectively.\nWhen using the default (Espressif-assigned) base MAC address, either setting can be used. When using\na custom universal MAC address range, the correct setting will depend on the allocation of MAC\naddresses in this range (either 2 or 4 per device.)");

                    choice.Option(Esp32s3UniversalMacAddresses.Two, "ESP32S3_UNIVERSAL_MAC_ADDRESSES_TWO", "Two");
                    if (choice.Is(Esp32s3UniversalMacAddresses.Two))
                    {
                        Symbols.EspMacAddrUniverseWifiSta.Raw = "y";
                        Symbols.EspMacAddrUniverseBt.Raw = "y";
                    }

                    choice.Option(Esp32s3UniversalMacAddresses.Four, "ESP32S3_UNIVERSAL_MAC_ADDRESSES_FOUR", "Four");
                    if (choice.Is(Esp32s3UniversalMacAddresses.Four))
                    {
                        Symbols.EspMacAddrUniverseWifiSta.Raw = "y";
                        Symbols.EspMacAddrUniverseWifiAp.Raw = "y";
                        Symbols.EspMacAddrUniverseBt.Raw = "y";
                        Symbols.EspMacAddrUniverseEth.Raw = "y";
                    }
                });
            }

            Esp32s3UniversalMacAddresses2 = this.Config<int>("ESP32S3_UNIVERSAL_MAC_ADDRESSES")
                .Default(2, when: () => SelectedEsp32s3UniversalMacAddresses.Is(Esp32s3UniversalMacAddresses.Two))
                .Default(4, when: () => SelectedEsp32s3UniversalMacAddresses.Is(Esp32s3UniversalMacAddresses.Four));

            if (Symbols.Esp32s3PartitionTable.Value)
            {
                Phy = this.Add(new Esp32s3PhyMenu());
            }

            if (Symbols.Esp32s3Timer.Value)
            {
                TimerCounterConfiguration = this.Add(new Esp32s3TimerCounterConfigurationMenu());
            }

            if (Symbols.Esp32s3Rtc.Value)
            {
                RtcConfiguration = this.Add(new Esp32s3RtcConfigurationMenu());
            }

            Esp32s3Tickless = this.Config<bool>("ESP32S3_TICKLESS")
                .Prompt("Enable Tickless OS")
                .Default(false);
            if (Symbols.Esp32s3Tickless.Value)
            {
                Symbols.ArchHaveTickless.Value = true;
                Symbols.SchedTickless.Value = true;
            }

            Esp32s3Spiflash = this.Config<bool>("ESP32S3_SPIFLASH")
                .Prompt("SPI Flash MTD Partition")
                .Default(false);
            if (Symbols.Esp32s3Spiflash.Value)
            {
                if (!Symbols.Esp32s3PartitionTable.Value && !Symbols.Esp32s3Spiram.Value)
                {
                    Symbols.EspressifSpiflash.Value = true;
                }
            }

            SpiFlashConfiguration = this.Add(new Esp32s3SpiFlashConfigurationMenu());

            if (Symbols.Esp32s3Ledc.Value)
            {
                LedcConfiguration = this.Add(new Esp32s3LedcConfigurationMenu());
            }

            if (Symbols.EspMcpwm.Value)
            {
                McpwmConfiguration = this.Add(new Esp32s3McpwmConfigurationMenu());
            }

            if (Symbols.EspressifAdc.Value)
            {
                AdcConfiguration = this.Add(new Esp32s3AdcConfigurationMenu());
            }

            if (Symbols.Esp32s3Otg.Value)
            {
                UsbOtgConfiguration = this.Add(new Esp32s3UsbOtgConfigurationMenu());
            }

            if (Symbols.Esp32s3Lcd.Value)
            {
                LcdControllerConfiguration = this.Add(new Esp32s3LcdControllerConfigurationMenu());
            }

            if (Symbols.Esp32s3Cam.Value)
            {
                CameraDvpConfiguration = this.Add(new Esp32s3CameraDvpConfigurationMenu());
            }

            SdMmcConfiguration = this.Add(new Esp32s3SdMmcConfigurationMenu());

            BootloaderAndImageConfiguration = this.Add(new Esp32s3BootloaderAndImageConfigurationMenu());

            if (Symbols.Esp32s3AesAccelerator.Value)
            {
                AesAccelerate = this.Add(new Esp32s3AesAccelerateMenu());
            }
        }
    }
}

internal sealed class Esp32s3CacheConfigurationMenu : Menu
{
    public enum InstructionCacheSize { Value16kb, Value32kb }
    public enum Esp32s3IcacheAssociatedWays { Value4ways, Value8ways }
    public enum Esp32s3InstructionCacheLineSize { Value16b, Value32b }
    public enum DataCacheSize { Value16kb, Value32kb, Value64kb }
    public enum Esp32s3DcacheAssociatedWays { Value4ways, Value8ways }
    public enum Esp32s3DataCacheLineSize { Value16b, Value32b, Value64b }
    public Choice<InstructionCacheSize> SelectedInstructionCacheSize { get; private set; } = null!;
    public Config<Hex> Esp32s3InstructionCacheSize { get; private set; } = null!;
    public Choice<Esp32s3IcacheAssociatedWays> SelectedEsp32s3IcacheAssociatedWays { get; private set; } = null!;
    public Config<int> Esp32s3IcacheAssociatedWays2 { get; private set; } = null!;
    public Choice<Esp32s3InstructionCacheLineSize> SelectedEsp32s3InstructionCacheLineSize { get; private set; } = null!;
    public Config<int> Esp32s3InstructionCacheLineSize2 { get; private set; } = null!;
    public Choice<DataCacheSize> SelectedDataCacheSize { get; private set; } = null!;
    public Config<Hex> Esp32s3DataCacheSize { get; private set; } = null!;
    public Choice<Esp32s3DcacheAssociatedWays> SelectedEsp32s3DcacheAssociatedWays { get; private set; } = null!;
    public Config<int> Esp32s3DcacheAssociatedWays2 { get; private set; } = null!;
    public Choice<Esp32s3DataCacheLineSize> SelectedEsp32s3DataCacheLineSize { get; private set; } = null!;
    public Config<int> Esp32s3DataCacheLineSize2 { get; private set; } = null!;

    internal Esp32s3CacheConfigurationMenu() : base("Cache configuration")
    {
        SelectedInstructionCacheSize = this.Choice<InstructionCacheSize>(choice =>
        {
            choice.Prompt("Instruction cache size");
            choice.Default(InstructionCacheSize.Value16kb);
            choice.Help("Instruction cache size to be set on application startup.\nIf you use 16KB instruction cache rather than 32KB instruction cache,\nthen the other 16KB will be managed by heap allocator.");

            choice.Option(InstructionCacheSize.Value16kb, "ESP32S3_INSTRUCTION_CACHE_16KB", "16KB")
                .Help("Use 16KB of SRAM as Instruction Cache");

            choice.Option(InstructionCacheSize.Value32kb, "ESP32S3_INSTRUCTION_CACHE_32KB", "32KB")
                .Help("Use 32KB of SRAM as Instruction Cache");
        });

        Esp32s3InstructionCacheSize = this.Config<Hex>("ESP32S3_INSTRUCTION_CACHE_SIZE")
            .Default(static () => RuleValue.From("0x4000"), when: () => SelectedInstructionCacheSize.Is(InstructionCacheSize.Value16kb))
            .Default(static () => RuleValue.From("0x8000"), when: () => SelectedInstructionCacheSize.Is(InstructionCacheSize.Value32kb));

        SelectedEsp32s3IcacheAssociatedWays = this.Choice<Esp32s3IcacheAssociatedWays>("ESP32S3_ICACHE_ASSOCIATED_WAYS", choice =>
        {
            choice.Prompt("Instruction cache associated ways");
            choice.Default(Esp32s3IcacheAssociatedWays.Value8ways);
            choice.Help("Instruction cache associated ways to be set on application startup.");

            choice.Option(Esp32s3IcacheAssociatedWays.Value4ways, "ESP32S3_INSTRUCTION_CACHE_4WAYS", "4 ways");

            choice.Option(Esp32s3IcacheAssociatedWays.Value8ways, "ESP32S3_INSTRUCTION_CACHE_8WAYS", "8 ways");
        });

        Esp32s3IcacheAssociatedWays2 = this.Config<int>("ESP32S3_ICACHE_ASSOCIATED_WAYS")
            .Default(4, when: () => SelectedEsp32s3IcacheAssociatedWays.Is(Esp32s3IcacheAssociatedWays.Value4ways))
            .Default(8, when: () => SelectedEsp32s3IcacheAssociatedWays.Is(Esp32s3IcacheAssociatedWays.Value8ways));

        SelectedEsp32s3InstructionCacheLineSize = this.Choice<Esp32s3InstructionCacheLineSize>("ESP32S3_INSTRUCTION_CACHE_LINE_SIZE", choice =>
        {
            choice.Prompt("Instruction cache line size");
            choice.Default(Esp32s3InstructionCacheLineSize.Value32b);
            choice.Help("Instruction cache line size to be set on application startup.");

            if (SelectedInstructionCacheSize.Is(InstructionCacheSize.Value16kb))
            {
                choice.Option(Esp32s3InstructionCacheLineSize.Value16b, "ESP32S3_INSTRUCTION_CACHE_LINE_16B", "16 Bytes");
            }

            choice.Option(Esp32s3InstructionCacheLineSize.Value32b, "ESP32S3_INSTRUCTION_CACHE_LINE_32B", "32 Bytes");
        });

        Esp32s3InstructionCacheLineSize2 = this.Config<int>("ESP32S3_INSTRUCTION_CACHE_LINE_SIZE")
            .Default(16, when: () => SelectedEsp32s3InstructionCacheLineSize.Is(Esp32s3InstructionCacheLineSize.Value16b))
            .Default(32, when: () => SelectedEsp32s3InstructionCacheLineSize.Is(Esp32s3InstructionCacheLineSize.Value32b));

        SelectedDataCacheSize = this.Choice<DataCacheSize>(choice =>
        {
            choice.Prompt("Data cache size");
            choice.Default(DataCacheSize.Value32kb);
            choice.Help("Data cache size to be set on application startup.\nIf you use 32KB data cache rather than 64KB data cache,\nthe other 32KB will be added to the heap.");

            choice.Option(DataCacheSize.Value16kb, "ESP32S3_DATA_CACHE_16KB", "16KB")
                .Help("Use 16KB of SRAM as Data Cache");

            choice.Option(DataCacheSize.Value32kb, "ESP32S3_DATA_CACHE_32KB", "32KB")
                .Help("Use 32KB of SRAM as Data Cache");

            choice.Option(DataCacheSize.Value64kb, "ESP32S3_DATA_CACHE_64KB", "64KB")
                .Help("Use 64KB of SRAM as Data Cache");
        });

        Esp32s3DataCacheSize = this.Config<Hex>("ESP32S3_DATA_CACHE_SIZE")
            .Default(static () => RuleValue.From("0x8000"), when: () => SelectedDataCacheSize.Is(DataCacheSize.Value16kb))
            .Default(static () => RuleValue.From("0x8000"), when: () => SelectedDataCacheSize.Is(DataCacheSize.Value32kb))
            .Default(static () => RuleValue.From("0x10000"), when: () => SelectedDataCacheSize.Is(DataCacheSize.Value64kb));

        SelectedEsp32s3DcacheAssociatedWays = this.Choice<Esp32s3DcacheAssociatedWays>("ESP32S3_DCACHE_ASSOCIATED_WAYS", choice =>
        {
            choice.Prompt("Data cache associated ways");
            choice.Default(Esp32s3DcacheAssociatedWays.Value8ways);
            choice.Help("Data cache associated ways to be set on application startup.");

            choice.Option(Esp32s3DcacheAssociatedWays.Value4ways, "ESP32S3_DATA_CACHE_4WAYS", "4 ways");

            choice.Option(Esp32s3DcacheAssociatedWays.Value8ways, "ESP32S3_DATA_CACHE_8WAYS", "8 ways");
        });

        Esp32s3DcacheAssociatedWays2 = this.Config<int>("ESP32S3_DCACHE_ASSOCIATED_WAYS")
            .Default(4, when: () => SelectedEsp32s3DcacheAssociatedWays.Is(Esp32s3DcacheAssociatedWays.Value4ways))
            .Default(8, when: () => SelectedEsp32s3DcacheAssociatedWays.Is(Esp32s3DcacheAssociatedWays.Value8ways));

        SelectedEsp32s3DataCacheLineSize = this.Choice<Esp32s3DataCacheLineSize>("ESP32S3_DATA_CACHE_LINE_SIZE", choice =>
        {
            choice.Prompt("Data cache line size");
            choice.Default(Esp32s3DataCacheLineSize.Value32b);
            choice.Help("Data cache line size to be set on application startup.");

            if (SelectedDataCacheSize.Is(DataCacheSize.Value16kb) || SelectedDataCacheSize.Is(DataCacheSize.Value32kb))
            {
                choice.Option(Esp32s3DataCacheLineSize.Value16b, "ESP32S3_DATA_CACHE_LINE_16B", "16 Bytes");
            }

            choice.Option(Esp32s3DataCacheLineSize.Value32b, "ESP32S3_DATA_CACHE_LINE_32B", "32 Bytes");

            choice.Option(Esp32s3DataCacheLineSize.Value64b, "ESP32S3_DATA_CACHE_LINE_64B", "64 Bytes");
        });

        Esp32s3DataCacheLineSize2 = this.Config<int>("ESP32S3_DATA_CACHE_LINE_SIZE")
            .Default(16, when: () => SelectedEsp32s3DataCacheLineSize.Is(Esp32s3DataCacheLineSize.Value16b))
            .Default(32, when: () => SelectedEsp32s3DataCacheLineSize.Is(Esp32s3DataCacheLineSize.Value32b))
            .Default(64, when: () => SelectedEsp32s3DataCacheLineSize.Is(Esp32s3DataCacheLineSize.Value64b));
    }
}

internal sealed class Esp32s3Esp32S3PeripheralSelectionMenu : Menu
{
    public enum I2s0Role { Master, Slave }
    public enum BitWidth { Value8bit, Value16bit, Value24bit, Value32bit }
    public enum I2s1Role { Master, Slave }
    public enum BitWidth2 { Value8bit, Value16bit, Value24bit, Value32bit }
    public enum Esp32s3I2c0Mode { MasterMode, SlaveMode }
    public enum Esp32s3I2c1Mode { MasterMode, SlaveMode }
    public Config<bool> Esp32s3Adc { get; private set; } = null!;
    public Config<bool> Esp32s3AdcVol950 { get; private set; } = null!;
    public Config<bool> Esp32s3AdcVol1250 { get; private set; } = null!;
    public Config<bool> Esp32s3AdcVol1750 { get; private set; } = null!;
    public Config<bool> Esp32s3AdcVol3100 { get; private set; } = null!;
    public Config<bool> Esp32s3Adc1Channel0 { get; private set; } = null!;
    public Config<bool> Esp32s3Adc1Channel1 { get; private set; } = null!;
    public Config<bool> Esp32s3Adc1Channel2 { get; private set; } = null!;
    public Config<bool> Esp32s3Adc1Channel3 { get; private set; } = null!;
    public Config<bool> Esp32s3Adc1Channel4 { get; private set; } = null!;
    public Config<bool> Esp32s3Adc1Channel5 { get; private set; } = null!;
    public Config<bool> Esp32s3Adc1Channel6 { get; private set; } = null!;
    public Config<bool> Esp32s3Adc1Channel7 { get; private set; } = null!;
    public Config<bool> Esp32s3Adc1Channel8 { get; private set; } = null!;
    public Config<bool> Esp32s3Adc1Channel9 { get; private set; } = null!;
    public Config<bool> Esp32s3Uart { get; private set; } = null!;
    public Config<bool> Esp32s3Timer { get; private set; } = null!;
    public Config<bool> Esp32s3I2c { get; private set; } = null!;
    public Config<bool> Esp32s3I2s { get; private set; } = null!;
    public Config<int> Esp32s3I2sMaxinflight { get; private set; } = null!;
    public Config<bool> Esp32s3I2s0 { get; private set; } = null!;
    public Config<bool> Esp32s3I2s0Rx { get; private set; } = null!;
    public Config<bool> Esp32s3I2s0Tx { get; private set; } = null!;
    public Choice<I2s0Role> SelectedI2s0Role { get; private set; } = null!;
    public Choice<BitWidth> SelectedBitWidth { get; private set; } = null!;
    public Config<int> Esp32s3I2s0DataBitWidth { get; private set; } = null!;
    public Config<int> Esp32s3I2s0SampleRate { get; private set; } = null!;
    public Config<int> Esp32s3I2s0Bclkpin { get; private set; } = null!;
    public Config<int> Esp32s3I2s0Wspin { get; private set; } = null!;
    public Config<int> Esp32s3I2s0Dinpin { get; private set; } = null!;
    public Config<int> Esp32s3I2s0Doutpin { get; private set; } = null!;
    public Config<bool> Esp32s3I2s0Mclk { get; private set; } = null!;
    public Config<int> Esp32s3I2s0Mclkpin { get; private set; } = null!;
    public Config<bool> Esp32s3I2s1 { get; private set; } = null!;
    public Config<bool> Esp32s3I2s1Rx { get; private set; } = null!;
    public Config<bool> Esp32s3I2s1Tx { get; private set; } = null!;
    public Choice<I2s1Role> SelectedI2s1Role { get; private set; } = null!;
    public Choice<BitWidth2> SelectedBitWidth2 { get; private set; } = null!;
    public Config<int> Esp32s3I2s1DataBitWidth { get; private set; } = null!;
    public Config<int> Esp32s3I2s1SampleRate { get; private set; } = null!;
    public Config<int> Esp32s3I2s1Bclkpin { get; private set; } = null!;
    public Config<int> Esp32s3I2s1Wspin { get; private set; } = null!;
    public Config<int> Esp32s3I2s1Dinpin { get; private set; } = null!;
    public Config<int> Esp32s3I2s1Doutpin { get; private set; } = null!;
    public Config<bool> Esp32s3I2s1Mclk { get; private set; } = null!;
    public Config<int> Esp32s3I2s1Mclkpin { get; private set; } = null!;
    public Config<int> I2sDmadescNum { get; private set; } = null!;
    public Config<bool> Esp32s3Spi { get; private set; } = null!;
    public Config<bool> Esp32s3Efuse { get; private set; } = null!;
    public Config<bool> Esp32s3Wdt { get; private set; } = null!;
    public Config<bool> Esp32s3Rng { get; private set; } = null!;
    public Config<bool> Esp32s3Spiram { get; private set; } = null!;
    public Config<bool> Esp32s3Spi2 { get; private set; } = null!;
    public Config<bool> Esp32s3Spi3 { get; private set; } = null!;
    public Config<bool> Esp32s3Dma { get; private set; } = null!;
    public Config<bool> Esp32s3Rtc { get; private set; } = null!;
    public Config<bool> Esp32s3Uart0 { get; private set; } = null!;
    public Config<bool> Esp32s3Uart1 { get; private set; } = null!;
    public Config<bool> Esp32s3Uart2 { get; private set; } = null!;
    public Config<bool> Esp32s3I2c0 { get; private set; } = null!;
    public Config<bool> Esp32s3I2c1 { get; private set; } = null!;
    public Config<bool> Esp32s3RtcI2c { get; private set; } = null!;
    public Config<bool> Esp32s3I2cPeriphMasterMode { get; private set; } = null!;
    public Config<bool> Esp32s3I2cPeriphSlaveMode { get; private set; } = null!;
    public Choice<Esp32s3I2c0Mode> SelectedEsp32s3I2c0Mode { get; private set; } = null!;
    public Choice<Esp32s3I2c1Mode> SelectedEsp32s3I2c1Mode { get; private set; } = null!;
    public Config<bool> Esp32s3Twai { get; private set; } = null!;
    public Config<bool> Esp32s3Ledc { get; private set; } = null!;
    public Config<bool> Esp32s3Usbserial { get; private set; } = null!;
    public Config<bool> Esp32s3Otg { get; private set; } = null!;
    public Config<bool> Esp32s3Timer0 { get; private set; } = null!;
    public Config<bool> Esp32s3Timer1 { get; private set; } = null!;
    public Config<bool> Esp32s3Timer2 { get; private set; } = null!;
    public Config<bool> Esp32s3Timer3 { get; private set; } = null!;
    public Config<bool> Esp32s3Mwdt0 { get; private set; } = null!;
    public Config<bool> Esp32s3Mwdt1 { get; private set; } = null!;
    public Config<bool> Esp32s3Rwdt { get; private set; } = null!;
    public Config<bool> Esp32s3Xtwdt { get; private set; } = null!;
    public Config<bool> Esp32s3XtwdtBackupClkEnable { get; private set; } = null!;
    public Config<bool> Esp32s3RtTimer { get; private set; } = null!;
    public Config<bool> Esp32s3Wcl { get; private set; } = null!;
    public Config<bool> Esp32s3Lcd { get; private set; } = null!;
    public Config<bool> Esp32s3Cam { get; private set; } = null!;
    public Config<bool> Esp32s3AesAccelerator { get; private set; } = null!;

    internal Esp32s3Esp32S3PeripheralSelectionMenu() : base("ESP32-S3 Peripheral Selection")
    {
        this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Arch.Xtensa.Src.Common.Espressif.EspressifMenu>();

        Esp32s3Adc = this.Config<bool>("ESP32S3_ADC");
        if (Symbols.Esp32s3Adc.Value)
        {
            Symbols.EspressifAdc.Value = true;
            Symbols.EspressifAdc1.Value = true;
        }

        if (Esp32s3Adc.Value)
        {
            Esp32s3AdcVol950 = this.Config<bool>("ESP32S3_ADC_VOL_950");

            Esp32s3AdcVol1250 = this.Config<bool>("ESP32S3_ADC_VOL_1250");

            Esp32s3AdcVol1750 = this.Config<bool>("ESP32S3_ADC_VOL_1750");

            Esp32s3AdcVol3100 = this.Config<bool>("ESP32S3_ADC_VOL_3100");

            Esp32s3Adc1Channel0 = this.Config<bool>("ESP32S3_ADC1_CHANNEL0");
            if (Symbols.Esp32s3Adc1Channel0.Value)
            {
                Symbols.EspressifAdc1Ch0.Value = true;
            }

            Esp32s3Adc1Channel1 = this.Config<bool>("ESP32S3_ADC1_CHANNEL1");
            if (Symbols.Esp32s3Adc1Channel1.Value)
            {
                Symbols.EspressifAdc1Ch1.Value = true;
            }

            Esp32s3Adc1Channel2 = this.Config<bool>("ESP32S3_ADC1_CHANNEL2");
            if (Symbols.Esp32s3Adc1Channel2.Value)
            {
                Symbols.EspressifAdc1Ch2.Value = true;
            }

            Esp32s3Adc1Channel3 = this.Config<bool>("ESP32S3_ADC1_CHANNEL3");
            if (Symbols.Esp32s3Adc1Channel3.Value)
            {
                Symbols.EspressifAdc1Ch3.Value = true;
            }

            Esp32s3Adc1Channel4 = this.Config<bool>("ESP32S3_ADC1_CHANNEL4");
            if (Symbols.Esp32s3Adc1Channel4.Value)
            {
                Symbols.EspressifAdc1Ch4.Value = true;
            }

            Esp32s3Adc1Channel5 = this.Config<bool>("ESP32S3_ADC1_CHANNEL5");
            if (Symbols.Esp32s3Adc1Channel5.Value)
            {
                Symbols.EspressifAdc1Ch5.Value = true;
            }

            Esp32s3Adc1Channel6 = this.Config<bool>("ESP32S3_ADC1_CHANNEL6");
            if (Symbols.Esp32s3Adc1Channel6.Value)
            {
                Symbols.EspressifAdc1Ch6.Value = true;
            }

            Esp32s3Adc1Channel7 = this.Config<bool>("ESP32S3_ADC1_CHANNEL7");
            if (Symbols.Esp32s3Adc1Channel7.Value)
            {
                Symbols.EspressifAdc1Ch7.Value = true;
            }

            Esp32s3Adc1Channel8 = this.Config<bool>("ESP32S3_ADC1_CHANNEL8");
            if (Symbols.Esp32s3Adc1Channel8.Value)
            {
                Symbols.EspressifAdc1Ch8.Value = true;
            }

            Esp32s3Adc1Channel9 = this.Config<bool>("ESP32S3_ADC1_CHANNEL9");
            if (Symbols.Esp32s3Adc1Channel9.Value)
            {
                Symbols.EspressifAdc1Ch9.Value = true;
            }
        }

        Esp32s3Uart = this.Config<bool>("ESP32S3_UART")
            .Default(false);

        Esp32s3Timer = this.Config<bool>("ESP32S3_TIMER")
            .Default(false);

        Esp32s3I2c = this.Config<bool>("ESP32S3_I2C")
            .Default(false);

        Esp32s3I2s = this.Config<bool>("ESP32S3_I2S")
            .Prompt("I2S (legacy implementation: read help)")
            .Help("This is a deprecated configuration symbol. Its kept for retrocompatibility only.\nUse \"CONFIG_ESPRESSIF_I2S\" instead.");
        if (Symbols.Esp32s3I2s.Value)
        {
            Symbols.I2s.Value = true;
        }

        if (Esp32s3I2s.Value)
        {
            Esp32s3I2sMaxinflight = this.Config<int>("ESP32S3_I2S_MAXINFLIGHT")
                .Prompt("I2S queue size")
                .Default(4)
                .Help("This is the total number of transfers, both RX and TX, that can be\nenqueued before the caller is required to wait.  This setting\ndetermines the number certain queue data structures that will be\npre-allocated.");

            Esp32s3I2s0 = this.Config<bool>("ESP32S3_I2S0")
                .Prompt("I2S 0")
                .Default(false);
            if (Symbols.Esp32s3I2s0.Value)
            {
                Symbols.Esp32s3Dma.Value = true;
                Symbols.EspressifGpioIrq.Value = true;
                Symbols.SchedHpwork.Value = true;
                Symbols.EspressifI2s0.Value = true;
            }

            if (Esp32s3I2s0.Value)
            {
                Esp32s3I2s0Rx = this.Config<bool>("ESP32S3_I2S0_RX")
                    .Prompt("Enable I2S receiver")
                    .Default(true)
                    .Help("Enable I2S receiver (port 0)");

                Esp32s3I2s0Tx = this.Config<bool>("ESP32S3_I2S0_TX")
                    .Prompt("Enable I2S transmitter")
                    .Default(true)
                    .Help("Enable I2S transmitter (port 0)");

                SelectedI2s0Role = this.Choice<I2s0Role>(choice =>
                {
                    choice.Prompt("I2S0 role");
                    choice.Default(I2s0Role.Master);
                    choice.Help("Selects the operation role of the I2S0.");

                    choice.Option(I2s0Role.Master, "ESP32S3_I2S0_ROLE_MASTER", "Master");

                    choice.Option(I2s0Role.Slave, "ESP32S3_I2S0_ROLE_SLAVE", "Slave");
                });

                SelectedBitWidth = this.Choice<BitWidth>(choice =>
                {
                    choice.Prompt("Bit width");
                    choice.Default(BitWidth.Value16bit);
                    choice.Help("Selects the valid data bits per sample.\nNote that this option may be overwritten by the audio\naccording to the bit width of the file being played");

                    choice.Option(BitWidth.Value8bit, "ESP32S3_I2S0_DATA_BIT_WIDTH_8BIT", "8 bits");

                    choice.Option(BitWidth.Value16bit, "ESP32S3_I2S0_DATA_BIT_WIDTH_16BIT", "16 bits");

                    choice.Option(BitWidth.Value24bit, "ESP32S3_I2S0_DATA_BIT_WIDTH_24BIT", "24 bits");

                    choice.Option(BitWidth.Value32bit, "ESP32S3_I2S0_DATA_BIT_WIDTH_32BIT", "32 bits");
                });

                Esp32s3I2s0DataBitWidth = this.Config<int>("ESP32S3_I2S0_DATA_BIT_WIDTH")
                    .Default(8, when: () => SelectedBitWidth.Is(BitWidth.Value8bit))
                    .Default(16, when: () => SelectedBitWidth.Is(BitWidth.Value16bit))
                    .Default(24, when: () => SelectedBitWidth.Is(BitWidth.Value24bit))
                    .Default(32, when: () => SelectedBitWidth.Is(BitWidth.Value32bit));

                Esp32s3I2s0SampleRate = this.Config<int>("ESP32S3_I2S0_SAMPLE_RATE")
                    .Prompt("I2S0 sample rate")
                    .Default(44100)
                    .Range(static () => RuleValue.From("8000"), static () => RuleValue.From("48000"))
                    .Help("Selects the sample rate.\nNote that this option may be overwritten by the audio\naccording to the bit width of the file being played");

                Esp32s3I2s0Bclkpin = this.Config<int>("ESP32S3_I2S0_BCLKPIN")
                    .Prompt("I2S0 BCLK pin")
                    .Default(4)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("48"));

                Esp32s3I2s0Wspin = this.Config<int>("ESP32S3_I2S0_WSPIN")
                    .Prompt("I2S0 WS pin")
                    .Default(5)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("48"));

                if (Esp32s3I2s0Rx.Value)
                {
                    Esp32s3I2s0Dinpin = this.Config<int>("ESP32S3_I2S0_DINPIN")
                        .Prompt("I2S0 DIN pin")
                        .Default(19)
                        .Range(static () => RuleValue.From("0"), static () => RuleValue.From("48"));
                }

                if (Esp32s3I2s0Tx.Value)
                {
                    Esp32s3I2s0Doutpin = this.Config<int>("ESP32S3_I2S0_DOUTPIN")
                        .Prompt("I2S0 DOUT pin")
                        .Default(18)
                        .Range(static () => RuleValue.From("0"), static () => RuleValue.From("48"));
                }

                if (SelectedI2s0Role.Is(I2s0Role.Master))
                {
                    Esp32s3I2s0Mclk = this.Config<bool>("ESP32S3_I2S0_MCLK")
                        .Prompt("Enable I2S Master Clock")
                        .Default(false)
                        .Help("Enable I2S master clock");
                }

                if (Esp32s3I2s0Mclk.Value)
                {
                    Esp32s3I2s0Mclkpin = this.Config<int>("ESP32S3_I2S0_MCLKPIN")
                        .Prompt("I2S MCLK pin")
                        .Default(0)
                        .Range(static () => RuleValue.From("0"), static () => RuleValue.From("48"));
                }
            }

            Esp32s3I2s1 = this.Config<bool>("ESP32S3_I2S1")
                .Prompt("I2S 1")
                .Default(false);
            if (Symbols.Esp32s3I2s1.Value)
            {
                Symbols.Esp32s3Dma.Value = true;
                Symbols.EspressifGpioIrq.Value = true;
                Symbols.SchedHpwork.Value = true;
                Symbols.EspressifI2s1.Value = true;
            }

            if (Esp32s3I2s1.Value)
            {
                Esp32s3I2s1Rx = this.Config<bool>("ESP32S3_I2S1_RX")
                    .Prompt("Enable I2S receiver")
                    .Default(true)
                    .Help("Enable I2S receiver (port 1)");

                Esp32s3I2s1Tx = this.Config<bool>("ESP32S3_I2S1_TX")
                    .Prompt("Enable I2S transmitter")
                    .Default(true)
                    .Help("Enable I2S transmitter (port 1)");

                SelectedI2s1Role = this.Choice<I2s1Role>(choice =>
                {
                    choice.Prompt("I2S1 role");
                    choice.Default(I2s1Role.Master);
                    choice.Help("Selects the operation role of the I2S1.");

                    choice.Option(I2s1Role.Master, "ESP32S3_I2S1_ROLE_MASTER", "Master");

                    choice.Option(I2s1Role.Slave, "ESP32S3_I2S1_ROLE_SLAVE", "Slave");
                });

                SelectedBitWidth2 = this.Choice<BitWidth2>(choice =>
                {
                    choice.Prompt("Bit width");
                    choice.Default(BitWidth2.Value16bit);
                    choice.Help("Selects the valid data bits per sample.\nNote that this option may be overwritten by the audio\naccording to the bit width of the file being played");

                    choice.Option(BitWidth2.Value8bit, "ESP32S3_I2S1_DATA_BIT_WIDTH_8BIT", "8 bits");

                    choice.Option(BitWidth2.Value16bit, "ESP32S3_I2S1_DATA_BIT_WIDTH_16BIT", "16 bits");

                    choice.Option(BitWidth2.Value24bit, "ESP32S3_I2S1_DATA_BIT_WIDTH_24BIT", "24 bits");

                    choice.Option(BitWidth2.Value32bit, "ESP32S3_I2S1_DATA_BIT_WIDTH_32BIT", "32 bits");
                });

                Esp32s3I2s1DataBitWidth = this.Config<int>("ESP32S3_I2S1_DATA_BIT_WIDTH")
                    .Default(8, when: () => SelectedBitWidth2.Is(BitWidth2.Value8bit))
                    .Default(16, when: () => SelectedBitWidth2.Is(BitWidth2.Value16bit))
                    .Default(24, when: () => SelectedBitWidth2.Is(BitWidth2.Value24bit))
                    .Default(32, when: () => SelectedBitWidth2.Is(BitWidth2.Value32bit));

                Esp32s3I2s1SampleRate = this.Config<int>("ESP32S3_I2S1_SAMPLE_RATE")
                    .Prompt("I2S1 sample rate")
                    .Default(44100)
                    .Range(static () => RuleValue.From("8000"), static () => RuleValue.From("48000"))
                    .Help("Selects the sample rate.\nNote that this option may be overwritten by the audio\naccording to the bit width of the file being played");

                Esp32s3I2s1Bclkpin = this.Config<int>("ESP32S3_I2S1_BCLKPIN")
                    .Prompt("I2S1 BCLK pin")
                    .Default(22)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("48"));

                Esp32s3I2s1Wspin = this.Config<int>("ESP32S3_I2S1_WSPIN")
                    .Prompt("I2S1 WS pin")
                    .Default(23)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("48"));

                if (Esp32s3I2s1Rx.Value)
                {
                    Esp32s3I2s1Dinpin = this.Config<int>("ESP32S3_I2S1_DINPIN")
                        .Prompt("I2S1 DIN pin")
                        .Default(26)
                        .Range(static () => RuleValue.From("0"), static () => RuleValue.From("48"));
                }

                if (Esp32s3I2s1Tx.Value)
                {
                    Esp32s3I2s1Doutpin = this.Config<int>("ESP32S3_I2S1_DOUTPIN")
                        .Prompt("I2S1 DOUT pin")
                        .Default(25)
                        .Range(static () => RuleValue.From("0"), static () => RuleValue.From("48"));
                }

                if (SelectedI2s1Role.Is(I2s1Role.Master))
                {
                    Esp32s3I2s1Mclk = this.Config<bool>("ESP32S3_I2S1_MCLK")
                        .Prompt("Enable I2S Master Clock")
                        .Default(false)
                        .Help("Enable I2S master clock");
                }

                if (Esp32s3I2s1Mclk.Value)
                {
                    Esp32s3I2s1Mclkpin = this.Config<int>("ESP32S3_I2S1_MCLKPIN")
                        .Prompt("I2S MCLK pin")
                        .Default(1)
                        .Range(static () => RuleValue.From("0"), static () => RuleValue.From("48"));
                }
            }

            I2sDmadescNum = this.Config<int>("I2S_DMADESC_NUM")
                .Prompt("I2S DMA maximum number of descriptors")
                .Default(2)
                .Help("Configure the maximum number of out-link/in-link descriptors to\nbe chained for a I2S DMA transfer.");
        }

        Esp32s3Spi = this.Config<bool>("ESP32S3_SPI")
            .Default(false);

        Esp32s3Efuse = this.Config<bool>("ESP32S3_EFUSE");
        if (Symbols.Esp32s3Efuse.Value)
        {
            Symbols.EspressifEfuse.Value = true;
        }

        Esp32s3Wdt = this.Config<bool>("ESP32S3_WDT")
            .Default(false);

        Esp32s3Rng = this.Config<bool>("ESP32S3_RNG")
            .Prompt("Random Number Generator (RNG)")
            .Default(false)
            .Help("ESP32-S3 supports a RNG that passed on Dieharder test suite.");
        if (Symbols.Esp32s3Rng.Value)
        {
            Symbols.ArchHaveRng.Value = true;
        }

        Esp32s3Spiram = this.Config<bool>("ESP32S3_SPIRAM")
            .Prompt("SPI RAM Support")
            .Default(false);

        Esp32s3Spi2 = this.Config<bool>("ESP32S3_SPI2")
            .Prompt("SPI 2")
            .Default(false);
        if (Symbols.Esp32s3Spi2.Value)
        {
            Symbols.Esp32s3Spi.Value = true;
            Symbols.Spi.Value = true;
            if (Symbols.SpiSlave.Value)
            {
                Symbols.EspressifGpioIrq.Value = true;
            }
            Symbols.EspressifSpiPeriph.Value = true;
        }

        Esp32s3Spi3 = this.Config<bool>("ESP32S3_SPI3")
            .Prompt("SPI 3")
            .Default(false);
        if (Symbols.Esp32s3Spi3.Value)
        {
            Symbols.Esp32s3Spi.Value = true;
            Symbols.Spi.Value = true;
            if (Symbols.SpiSlave.Value)
            {
                Symbols.EspressifGpioIrq.Value = true;
            }
            Symbols.EspressifSpiPeriph.Value = true;
        }

        Esp32s3Dma = this.Config<bool>("ESP32S3_DMA")
            .Prompt("General DMA (GDMA)")
            .Default(false);
        if (Symbols.Esp32s3Dma.Value)
        {
            Symbols.ArchDma.Value = true;
        }

        Esp32s3Rtc = this.Config<bool>("ESP32S3_RTC")
            .Prompt("Real Time Clock (RTC)")
            .Default(true);

        Esp32s3Uart0 = this.Config<bool>("ESP32S3_UART0")
            .Prompt("UART 0")
            .Default(false);
        if (Symbols.Esp32s3Uart0.Value)
        {
            Symbols.Esp32s3Uart.Value = true;
            Symbols.Uart0Serialdriver.Value = true;
            Symbols.ArchHaveSerialTermios.Value = true;
        }

        Esp32s3Uart1 = this.Config<bool>("ESP32S3_UART1")
            .Prompt("UART 1")
            .Default(false);
        if (Symbols.Esp32s3Uart1.Value)
        {
            Symbols.Esp32s3Uart.Value = true;
            Symbols.Uart1Serialdriver.Value = true;
            Symbols.ArchHaveSerialTermios.Value = true;
        }

        Esp32s3Uart2 = this.Config<bool>("ESP32S3_UART2")
            .Prompt("UART 2")
            .Default(false);
        if (Symbols.Esp32s3Uart2.Value)
        {
            Symbols.Esp32s3Uart.Value = true;
            Symbols.Uart2Serialdriver.Value = true;
            Symbols.ArchHaveSerialTermios.Value = true;
        }

        Esp32s3I2c0 = this.Config<bool>("ESP32S3_I2C0")
            .Prompt("I2C 0")
            .Default(false);
        if (Symbols.Esp32s3I2c0.Value)
        {
            Symbols.Esp32s3I2c.Value = true;
            Symbols.I2c.Value = true;
        }

        Esp32s3I2c1 = this.Config<bool>("ESP32S3_I2C1")
            .Prompt("I2C 1")
            .Default(false);
        if (Symbols.Esp32s3I2c1.Value)
        {
            Symbols.Esp32s3I2c.Value = true;
            Symbols.I2c.Value = true;
        }

        Esp32s3RtcI2c = this.Config<bool>("ESP32S3_RTC_I2C")
            .Prompt("RTC I2C")
            .Default(false);
        if (Symbols.Esp32s3RtcI2c.Value)
        {
            Symbols.Esp32s3I2c.Value = true;
            Symbols.I2c.Value = true;
        }

        if (Symbols.Esp32s3I2c0MasterMode.Value || Symbols.Esp32s3I2c1MasterMode.Value || Esp32s3RtcI2c.Value)
        {
            Esp32s3I2cPeriphMasterMode = this.Config<bool>("ESP32S3_I2C_PERIPH_MASTER_MODE")
                .Default(true, when: () => Esp32s3RtcI2c.Value)
                .Default(false);
            if (Symbols.Esp32s3I2cPeriphMasterMode.Value)
            {
                Symbols.EspressifI2cPeriphMasterMode.Value = true;
            }
        }

        if (Symbols.Esp32s3I2c0SlaveMode.Value || Symbols.Esp32s3I2c1SlaveMode.Value)
        {
            Esp32s3I2cPeriphSlaveMode = this.Config<bool>("ESP32S3_I2C_PERIPH_SLAVE_MODE")
                .Default(false);
            if (Symbols.Esp32s3I2cPeriphSlaveMode.Value)
            {
                Symbols.EspressifI2cPeriphSlaveMode.Value = true;
                if (Symbols.Esp32s3I2c0SlaveMode.Value)
                {
                    Symbols.EspressifI2c0Slave.Value = true;
                }
                if (Symbols.Esp32s3I2c1SlaveMode.Value)
                {
                    Symbols.EspressifI2c1Slave.Value = true;
                }
            }
        }

        if (Esp32s3I2c0.Value)
        {
            SelectedEsp32s3I2c0Mode = this.Choice<Esp32s3I2c0Mode>("ESP32S3_I2C0_MODE", choice =>
            {
                choice.Prompt("I2C0 Mode");
                choice.Default(Esp32s3I2c0Mode.MasterMode);

                choice.Option(Esp32s3I2c0Mode.MasterMode, "ESP32S3_I2C0_MASTER_MODE", "I2C0 Master Mode");
                if (choice.Is(Esp32s3I2c0Mode.MasterMode))
                {
                    Symbols.Esp32s3I2cPeriphMasterMode.Value = true;
                }

                choice.Option(Esp32s3I2c0Mode.SlaveMode, "ESP32S3_I2C0_SLAVE_MODE", "I2C0 Slave Mode");
                if (choice.Is(Esp32s3I2c0Mode.SlaveMode))
                {
                    Symbols.I2cSlave.Value = true;
                    Symbols.I2cSlaveDriver.Value = true;
                    Symbols.Esp32s3I2cPeriphSlaveMode.Value = true;
                }
            });
        }

        if (Esp32s3I2c1.Value)
        {
            SelectedEsp32s3I2c1Mode = this.Choice<Esp32s3I2c1Mode>("ESP32S3_I2C1_MODE", choice =>
            {
                choice.Prompt("I2C1 Mode");
                choice.Default(Esp32s3I2c1Mode.MasterMode);

                choice.Option(Esp32s3I2c1Mode.MasterMode, "ESP32S3_I2C1_MASTER_MODE", "I2C1 Master Mode");
                if (choice.Is(Esp32s3I2c1Mode.MasterMode))
                {
                    Symbols.Esp32s3I2cPeriphMasterMode.Value = true;
                }

                choice.Option(Esp32s3I2c1Mode.SlaveMode, "ESP32S3_I2C1_SLAVE_MODE", "I2C1 Slave Mode");
                if (choice.Is(Esp32s3I2c1Mode.SlaveMode))
                {
                    Symbols.I2cSlave.Value = true;
                    Symbols.I2cSlaveDriver.Value = true;
                    Symbols.Esp32s3I2cPeriphSlaveMode.Value = true;
                }
            });
        }

        Esp32s3Twai = this.Config<bool>("ESP32S3_TWAI")
            .Prompt("TWAI (CAN)")
            .Default(false);
        if (Symbols.Esp32s3Twai.Value)
        {
            Symbols.Can.Value = true;
        }

        Esp32s3Ledc = this.Config<bool>("ESP32S3_LEDC")
            .Prompt("LEDC (PWM)")
            .Default(false)
            .Help("Enable support to PWM on ESP32S3 using LEDC peripheral.");
        if (Symbols.Esp32s3Ledc.Value)
        {
            Symbols.Pwm.Value = true;
            Symbols.EspressifLedc.Value = true;
        }

        Esp32s3Usbserial = this.Config<bool>("ESP32S3_USBSERIAL")
            .Prompt("USB-Serial Driver")
            .Default(false);
        if (Symbols.Esp32s3Usbserial.Value)
        {
            Symbols.OtherUartSerialdriver.Value = true;
            Symbols.ArchHaveSerialTermios.Value = true;
        }

        Esp32s3Otg = this.Config<bool>("ESP32S3_OTG")
            .Prompt("USB OTG")
            .Default(false);

        Esp32s3Timer0 = this.Config<bool>("ESP32S3_TIMER0")
            .Prompt("54-bit Timer 0 (Group 0 Timer 0)")
            .Default(false)
            .Help("Enables Timer 0");
        if (Symbols.Esp32s3Timer0.Value)
        {
            Symbols.Esp32s3Timer.Value = true;
        }

        Esp32s3Timer1 = this.Config<bool>("ESP32S3_TIMER1")
            .Prompt("54-bit Timer 1 (Group 0 Timer 1)")
            .Default(false)
            .Help("Enables Timer 1");
        if (Symbols.Esp32s3Timer1.Value)
        {
            Symbols.Esp32s3Timer.Value = true;
        }

        Esp32s3Timer2 = this.Config<bool>("ESP32S3_TIMER2")
            .Prompt("54-bit Timer 2 (Group 1 Timer 0)")
            .Default(false)
            .Help("Enables Timer 2");
        if (Symbols.Esp32s3Timer2.Value)
        {
            Symbols.Esp32s3Timer.Value = true;
        }

        Esp32s3Timer3 = this.Config<bool>("ESP32S3_TIMER3")
            .Prompt("54-bit Timer 3 (Group 1 Timer 1)")
            .Default(false)
            .Help("Enables Timer 3");
        if (Symbols.Esp32s3Timer3.Value)
        {
            Symbols.Esp32s3Timer.Value = true;
        }

        Esp32s3Mwdt0 = this.Config<bool>("ESP32S3_MWDT0")
            .Prompt("Main System Watchdog Timer (Group 0)")
            .Default(false)
            .Help("Includes MWDT0. This watchdog timer is part of the Group 0\ntimer submodule.");
        if (Symbols.Esp32s3Mwdt0.Value)
        {
            Symbols.Esp32s3Wdt.Value = true;
        }

        Esp32s3Mwdt1 = this.Config<bool>("ESP32S3_MWDT1")
            .Prompt("Main System Watchdog Timer (Group 1)")
            .Default(false)
            .Help("Includes MWDT1. This watchdog timer is part of the Group 0\ntimer submodule.");
        if (Symbols.Esp32s3Mwdt1.Value)
        {
            Symbols.Esp32s3Wdt.Value = true;
        }

        Esp32s3Rwdt = this.Config<bool>("ESP32S3_RWDT")
            .Prompt("RTC Watchdog Timer")
            .Default(false)
            .Help("Includes RWDT. This watchdog timer is from the RTC module.\nWhen it is selected, if the developer sets it to reset on expiration\nit will reset Main System and the RTC module. If you don't want\nto have the RTC module reset, please, use the Timers' Module WDTs.\nThey will only reset Main System.");
        if (Symbols.Esp32s3Rwdt.Value)
        {
            Symbols.Esp32s3Wdt.Value = true;
            Symbols.Esp32s3RtcioIrq.Value = true;
        }

        if (Symbols.Esp32s3RtcClkExtOsc.Value || Symbols.Esp32s3RtcClkExtXtal.Value)
        {
            Esp32s3Xtwdt = this.Config<bool>("ESP32S3_XTWDT")
                .Prompt("XTAL32K Watchdog Timer")
                .Default(false)
                .Help("Includes XTWDT. This watchdog timer monitors the status of the\nexternal 32 kHz crystal oscillator (XTAL32K). When XTAL32K_CLK works\nas the clock source of RTC_SLOW_CLK and it stops oscillating, the\nXTAL32K watchdog timer first switches to BACKUP32K_CLK derived from\nRC_SLOW_CLK (if ESP32S3_XTWDT_BACKUP_CLK_ENABLE) and, then, generates\nan interrupt that could be captured by WDIOC_CAPTURE.");
            if (Symbols.Esp32s3Xtwdt.Value)
            {
                Symbols.Esp32s3Wdt.Value = true;
                Symbols.Esp32s3RtcioIrq.Value = true;
            }
        }

        if (Esp32s3Xtwdt.Value)
        {
            Esp32s3XtwdtBackupClkEnable = this.Config<bool>("ESP32S3_XTWDT_BACKUP_CLK_ENABLE")
                .Prompt("Automatically switch to BACKUP32K_CLK when timer expires")
                .Default(true)
                .Help("Enable this to automatically switch to BACKUP32K_CLK as the source of\nRTC_SLOW_CLK when the watchdog timer expires.");
        }

        Esp32s3RtTimer = this.Config<bool>("ESP32S3_RT_TIMER")
            .Prompt("Real-Time Timer")
            .Default(false)
            .Help("Deprecated: Use ESPRESSIF_HR_TIMER instead.\nThis option is kept for backward compatibility and automatically\nselects the common ESPRESSIF_HR_TIMER configuration.");
        if (Symbols.Esp32s3RtTimer.Value)
        {
            Symbols.EspressifHrTimer.Value = true;
        }

        Esp32s3Wcl = this.Config<bool>("ESP32S3_WCL")
            .Prompt("World Controller")
            .Default(false);
        if (Symbols.Esp32s3Wcl.Value)
        {
            Symbols.ArchUseMpu.Value = true;
            if (Symbols.BuildProtected.Value)
            {
                Symbols.XtensaHaveGeneralExceptionHooks.Value = true;
            }
        }

        Esp32s3Lcd = this.Config<bool>("ESP32S3_LCD")
            .Prompt("LCD")
            .Default(false)
            .Help("LCD controller that outputs parallel data and supports RGB interface.");
        if (Symbols.Esp32s3Lcd.Value)
        {
            Symbols.DriversVideo.Value = true;
            Symbols.VideoFb.Value = true;
            Symbols.FbUpdate.Value = true;
        }

        Esp32s3Cam = this.Config<bool>("ESP32S3_CAM")
            .Prompt("Camera (DVP)")
            .Default(false)
            .Help("Camera controller that receives parallel DVP data from image sensors.");
        if (Symbols.Esp32s3Cam.Value)
        {
            Symbols.Esp32s3Dma.Value = true;
            Symbols.DriversVideo.Value = true;
        }

        Esp32s3AesAccelerator = this.Config<bool>("ESP32S3_AES_ACCELERATOR")
            .Prompt("AES Accelerator (legacy implementation: read help)")
            .Default(false)
            .Help("This is a deprecated configuration symbol. Its kept for retrocompatibility only.\nUse \"CONFIG_ESPRESSIF_AES_ACCELERATOR\" instead.");
        if (Symbols.Esp32s3AesAccelerator.Value)
        {
            Symbols.EspressifAesAccelerator.Value = true;
        }
    }
}

internal sealed class Esp32s3InterruptConfigurationMenu : Menu
{
    public Config<bool> Esp32s3IramIsrDebug { get; private set; } = null!;

    internal Esp32s3InterruptConfigurationMenu() : base("Interrupt Configuration")
    {
        Esp32s3IramIsrDebug = this.Config<bool>("ESP32S3_IRAM_ISR_DEBUG")
            .Prompt("Enable debugging of the IRAM-enabled interrupts")
            .Default(false)
            .Help("This option enables keeping track of the IRAM-enabled interrupts by\nregistering its execution when non-IRAM interrupts are disabled. It\nkeeps track of the IRQ executed and register how many times since\nboot it was executed.\n\nThis option is kept for backwards compatibility and automatically\nselects CONFIG_ESPRESSIF_IRAM_ISR_DEBUG.");
        if (Symbols.Esp32s3IramIsrDebug.Value)
        {
            Symbols.EspressifIramIsrDebug.Value = true;
        }
    }
}

internal sealed class Esp32s3SpiRamConfigurationMenu : Menu
{
    public enum Esp32s3SpiramMode { Quad, Oct }
    public enum Esp32s3SpiramType { Auto, Esppsram16, Esppsram32, Esppsram64 }
    public enum Esp32s3SpiramSpeed { Value40m, Value80m, Value120m }
    public Choice<Esp32s3SpiramMode> SelectedEsp32s3SpiramMode { get; private set; } = null!;
    public Config<int> Esp32s3DefaultPsramClkIo { get; private set; } = null!;
    public Config<int> Esp32s3DefaultPsramCsIo { get; private set; } = null!;
    public Choice<Esp32s3SpiramType> SelectedEsp32s3SpiramType { get; private set; } = null!;
    public Config<int> Esp32s3SpiramSize { get; private set; } = null!;
    public Config<bool> Esp32s3SpiramFetchInstructions { get; private set; } = null!;
    public Config<bool> Esp32s3SpiramRodata { get; private set; } = null!;
    public Choice<Esp32s3SpiramSpeed> SelectedEsp32s3SpiramSpeed { get; private set; } = null!;
    public Config<int> Esp32s3SpiramSpeed2 { get; private set; } = null!;
    public Config<bool> Esp32s3SpiramEccEnable { get; private set; } = null!;
    public Config<bool> Esp32s3SpiramBootInit { get; private set; } = null!;
    public Config<bool> Esp32s3SpiramIgnoreNotfound { get; private set; } = null!;
    public Config<bool> Esp32s3SpiramMemtest { get; private set; } = null!;

    internal Esp32s3SpiRamConfigurationMenu() : base("SPI RAM Configuration")
    {
        SelectedEsp32s3SpiramMode = this.Choice<Esp32s3SpiramMode>("ESP32S3_SPIRAM_MODE", choice =>
        {
            choice.Prompt("Mode (QUAD/OCT) of SPI RAM chip");
            choice.Default(Esp32s3SpiramMode.Quad);

            choice.Option(Esp32s3SpiramMode.Quad, "ESP32S3_SPIRAM_MODE_QUAD", "Quad Mode PSRAM");

            choice.Option(Esp32s3SpiramMode.Oct, "ESP32S3_SPIRAM_MODE_OCT", "Octal Mode PSRAM");
        });

        Esp32s3DefaultPsramClkIo = this.Config<int>("ESP32S3_DEFAULT_PSRAM_CLK_IO")
            .Prompt("PSRAM CLK pin")
            .Default(30);

        Esp32s3DefaultPsramCsIo = this.Config<int>("ESP32S3_DEFAULT_PSRAM_CS_IO")
            .Prompt("PSRAM CS pin")
            .Default(26);

        SelectedEsp32s3SpiramType = this.Choice<Esp32s3SpiramType>("ESP32S3_SPIRAM_TYPE", choice =>
        {
            choice.Prompt("Type of SPI RAM chip in use");
            choice.Default(Esp32s3SpiramType.Auto);

            choice.Option(Esp32s3SpiramType.Auto, "ESP32S3_SPIRAM_TYPE_AUTO", "Auto-detect");

            choice.Option(Esp32s3SpiramType.Esppsram16, "ESP32S3_SPIRAM_TYPE_ESPPSRAM16", "ESP-PSRAM16 or APS1604");

            choice.Option(Esp32s3SpiramType.Esppsram32, "ESP32S3_SPIRAM_TYPE_ESPPSRAM32", "ESP-PSRAM32 or IS25WP032");

            choice.Option(Esp32s3SpiramType.Esppsram64, "ESP32S3_SPIRAM_TYPE_ESPPSRAM64", "ESP-PSRAM64, LY68L6400 or APS6408");
        });

        Esp32s3SpiramSize = this.Config<int>("ESP32S3_SPIRAM_SIZE")
            .Default(-1, when: () => SelectedEsp32s3SpiramType.Is(Esp32s3SpiramType.Auto))
            .Default(2097152, when: () => SelectedEsp32s3SpiramType.Is(Esp32s3SpiramType.Esppsram16))
            .Default(4194304, when: () => SelectedEsp32s3SpiramType.Is(Esp32s3SpiramType.Esppsram32))
            .Default(8388608, when: () => SelectedEsp32s3SpiramType.Is(Esp32s3SpiramType.Esppsram64))
            .Default(16777216, when: static () => Symbols.Esp32s3SpiramTypeEsppsram128.Raw)
            .Default(33554432, when: static () => Symbols.Esp32s3SpiramTypeEsppsram256.Raw)
            .Default(0);

        Esp32s3SpiramFetchInstructions = this.Config<bool>("ESP32S3_SPIRAM_FETCH_INSTRUCTIONS")
            .Prompt("Cache fetch instructions from SPI RAM")
            .Default(false)
            .Help("If enabled, instruction in flash will be copied into SPIRAM.\nIf ESP32S3_SPIRAM_RODATA is also enabled, you can run the instruction\nwhen erasing or programming the flash.");

        Esp32s3SpiramRodata = this.Config<bool>("ESP32S3_SPIRAM_RODATA")
            .Prompt("Cache load read only data from SPI RAM")
            .Default(false)
            .Help("If enabled, rodata in flash will be copied into SPIRAM.\nIf ESP32S3_SPIRAM_FETCH_INSTRUCTIONS is also enabled,\nyou can run the instruction when erasing or programming the\nflash.");

        SelectedEsp32s3SpiramSpeed = this.Choice<Esp32s3SpiramSpeed>("ESP32S3_SPIRAM_SPEED", choice =>
        {
            choice.Prompt("Set RAM clock speed");
            choice.Default(Esp32s3SpiramSpeed.Value40m);
            choice.Help("Select the speed for the SPI RAM chip.");

            choice.Option(Esp32s3SpiramSpeed.Value40m, "ESP32S3_SPIRAM_SPEED_40M", "40MHz clock speed");

            choice.Option(Esp32s3SpiramSpeed.Value80m, "ESP32S3_SPIRAM_SPEED_80M", "80MHz clock speed");

            if (SelectedEsp32s3SpiramMode.Is(Esp32s3SpiramMode.Quad))
            {
                choice.Option(Esp32s3SpiramSpeed.Value120m, "ESP32S3_SPIRAM_SPEED_120M", "120MHz clock speed");
            }
        });

        Esp32s3SpiramSpeed2 = this.Config<int>("ESP32S3_SPIRAM_SPEED")
            .Default(120, when: () => SelectedEsp32s3SpiramSpeed.Is(Esp32s3SpiramSpeed.Value120m))
            .Default(80, when: () => SelectedEsp32s3SpiramSpeed.Is(Esp32s3SpiramSpeed.Value80m))
            .Default(40, when: () => SelectedEsp32s3SpiramSpeed.Is(Esp32s3SpiramSpeed.Value40m));

        if (SelectedEsp32s3SpiramMode.Is(Esp32s3SpiramMode.Oct))
        {
            Esp32s3SpiramEccEnable = this.Config<bool>("ESP32S3_SPIRAM_ECC_ENABLE")
                .Prompt("Enable SPI RAM ECC")
                .Default(false)
                .Help("Enable MSPI Error-Correcting Code function when accessing SPIRAM.\nIf enabled, 1/16 of the SPI RAM total size will be reserved for error-correcting code.");
        }

        if (Symbols.Esp32s3Spiram.Value)
        {
            Esp32s3SpiramBootInit = this.Config<bool>("ESP32S3_SPIRAM_BOOT_INIT")
                .Prompt("Initialize SPI RAM during startup")
                .Default(true)
                .Help("If this is enabled, the SPI RAM will be enabled during initial\nboot. Unless you have specific requirements, you'll want to leave\nthis enabled so memory allocated during boot-up can also be\nplaced in SPI RAM.");
        }

        if (Esp32s3SpiramBootInit.Value && !Symbols.BootSdramData.Value)
        {
            Esp32s3SpiramIgnoreNotfound = this.Config<bool>("ESP32S3_SPIRAM_IGNORE_NOTFOUND")
                .Prompt("Ignore PSRAM when not found")
                .Default(false)
                .Help("Normally, if psram initialization is enabled during compile time\nbut not found at runtime, it is seen as an error making the CPU\npanic. If this is enabled, booting will complete but no PSRAM\nwill be available.");
        }

        if (Esp32s3SpiramBootInit.Value)
        {
            Esp32s3SpiramMemtest = this.Config<bool>("ESP32S3_SPIRAM_MEMTEST")
                .Prompt("Write-Read test on SPIRAM during startup")
                .Default(true)
                .Help("If enabled, SPI RAM will be tested during initial boot.\nDisabling this test will reduce startup time at the expense\nof testing the external memory.");
        }
    }
}

internal sealed class Esp32s3MemoryConfigurationMenu : Menu
{
    public enum Esp32s3SpiramHeap { CommonHeap, UserHeap }
    public Choice<Esp32s3SpiramHeap> SelectedEsp32s3SpiramHeap { get; private set; } = null!;
    public Config<bool> Esp32s3RtcHeap { get; private set; } = null!;
    public Config<bool> Esp32s3DontUseRomLibc { get; private set; } = null!;
    public Config<bool> Esp32s3SpiramMap { get; private set; } = null!;
    public Config<Hex> Esp32s3SpiramVaddrOffset { get; private set; } = null!;
    public Config<Hex> Esp32s3SpiramVaddrMapSize { get; private set; } = null!;
    public Config<bool> Esp32s3SpiramBankswitchEnable { get; private set; } = null!;
    public Config<int> SpiramBankswitchReserve { get; private set; } = null!;

    internal Esp32s3MemoryConfigurationMenu() : base("Memory Configuration")
    {
        this.Comment("Additional Heaps");

        if (Symbols.Esp32s3Spiram.Value)
        {
            SelectedEsp32s3SpiramHeap = this.Choice<Esp32s3SpiramHeap>("ESP32S3_SPIRAM_HEAP", choice =>
            {
                choice.Prompt("SPI RAM heap function");
                choice.Default(Esp32s3SpiramHeap.CommonHeap, when: static () => Symbols.BuildFlat.Value);
                choice.Default(Esp32s3SpiramHeap.UserHeap, when: static () => Symbols.BuildProtected.Value);
                choice.Help("Select how the SPI RAM will be used as heap.");

                if (!Symbols.Esp32s3Spiflash.Value && !Symbols.EspressifWifi.Value && !Symbols.BuildProtected.Value)
                {
                    choice.Option(Esp32s3SpiramHeap.CommonHeap, "ESP32S3_SPIRAM_COMMON_HEAP", "Additional region to kernel heap");
                }

                if (Symbols.SchedLpwork.Value)
                {
                    choice.Option(Esp32s3SpiramHeap.UserHeap, "ESP32S3_SPIRAM_USER_HEAP", "Separated userspace heap");
                    if (choice.Is(Esp32s3SpiramHeap.UserHeap))
                    {
                        if (Symbols.Esp32s3Spiflash.Value)
                        {
                            Symbols.Esp32s3SpiFlashSupportPsramStack.Value = true;
                        }
                        Symbols.MmKernelHeap.Value = true;
                        Symbols.Esp32s3DontUseRomLibc.Value = true;
                    }
                }
            });
        }

        Esp32s3RtcHeap = this.Config<bool>("ESP32S3_RTC_HEAP")
            .Prompt("Use the RTC memory as a separate heap")
            .Default(false);
        if (Symbols.Esp32s3RtcHeap.Value)
        {
            Symbols.ArchHaveExtraHeaps.Value = true;
        }

        Esp32s3DontUseRomLibc = this.Config<bool>("ESP32S3_DONT_USE_ROM_LIBC")
            .Prompt("Don't use ROM libc functions")
            .Default(false)
            .Help("If enabled, NuttX libc will be used instead of ROM newlib\nfunctions (strdup, strndup, atoi, etc.).\n\nThis is required when using flat build with USER_HEAP mode\nto avoid heap allocation issues with ROM strdup.");

        if (Symbols.Esp32s3Spiram.Value)
        {
            Esp32s3SpiramMap = this.Config<bool>("ESP32S3_SPIRAM_MAP")
                .Prompt("Remap the size and offset of SPIRAM virtual address")
                .Default(false);
        }

        if (Esp32s3SpiramMap.Value)
        {
            Esp32s3SpiramVaddrOffset = this.Config<Hex>("ESP32S3_SPIRAM_VADDR_OFFSET")
                .Prompt("Map virtual address offset")
                .Default(static () => RuleValue.From("0x30000"))
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("0x1FF0000"));
        }

        if (Esp32s3SpiramMap.Value)
        {
            Esp32s3SpiramVaddrMapSize = this.Config<Hex>("ESP32S3_SPIRAM_VADDR_MAP_SIZE")
                .Prompt("Map virtual address size")
                .Default(static () => RuleValue.From("0x400000"))
                .Range(static () => RuleValue.From("0x10000"), static () => RuleValue.From("0x2000000"));
        }

        if (Esp32s3SpiramMap.Value)
        {
            Esp32s3SpiramBankswitchEnable = this.Config<bool>("ESP32S3_SPIRAM_BANKSWITCH_ENABLE")
                .Prompt("Enable bank switching for external RAM")
                .Default(false)
                .Help("The MMU table of ESP32-S3 is up to 512, and the page size of each MMU\nis 64KB. The MMU table can be used for mapping instructions and data.\nExternal RAM mapped into data space in 64 KB blocks no larger than 32MB.\nThe hardware does support larger memories, but these have to be\nbank-switched in and out of this address space. Enabling this allows\nyou to reserve some MMU pages for this, which allows the use of the\nesp32s3_himem api to manage these\nbanks.");
        }

        if (Esp32s3SpiramBankswitchEnable.Value)
        {
            SpiramBankswitchReserve = this.Config<int>("SPIRAM_BANKSWITCH_RESERVE")
                .Prompt("Amount of 64K pages to reserve for bank switching")
                .Default(4)
                .Range(static () => RuleValue.From("1"), static () => RuleValue.From("256"))
                .Help("Select the amount of banks reserved for bank switching. Note\nthat the amount of RAM allocatable with malloc will decrease\nby 64KB for each page reserved here.\nNote that the amount of banks reserved is smaller than the number\nof 64KB blocks of configured external RAM mapped to the data space.\nNote that this reservation is only actually done if your\nprogram actually uses the himem API. Without any himem\ncalls, the reservation is not done and the original amount\nof memory will be available.");
        }
    }
}

internal sealed class Esp32s3SpiConfigurationMenu : Menu
{
    public enum SpiIOMode { Spi, Qio }
    public Choice<SpiIOMode> SelectedSpiIOMode { get; private set; } = null!;
    public Config<bool> Esp32s3SpiSwcs { get; private set; } = null!;
    public Config<bool> Esp32s3SpiUdcs { get; private set; } = null!;
    public Config<bool> Esp32s3SpiDma { get; private set; } = null!;
    public Config<int> Esp32s3SpiDmaBufsize { get; private set; } = null!;
    public Config<int> Esp32s3SpiDmathreshold { get; private set; } = null!;
    public Config<int> Esp32s3SpiSlaveBufsize { get; private set; } = null!;
    public Config<int> Esp32s3Spi2Cspin { get; private set; } = null!;
    public Config<int> Esp32s3Spi2Clkpin { get; private set; } = null!;
    public Config<int> Esp32s3Spi2Mosipin { get; private set; } = null!;
    public Config<int> Esp32s3Spi2Misopin { get; private set; } = null!;
    public Config<int> Esp32s3Spi2Io2pin { get; private set; } = null!;
    public Config<int> Esp32s3Spi2Io3pin { get; private set; } = null!;
    public Config<int> Esp32s3Spi3Cspin { get; private set; } = null!;
    public Config<int> Esp32s3Spi3Clkpin { get; private set; } = null!;
    public Config<int> Esp32s3Spi3Mosipin { get; private set; } = null!;
    public Config<int> Esp32s3Spi3Misopin { get; private set; } = null!;
    public Config<int> Esp32s3Spi3Io2pin { get; private set; } = null!;
    public Config<int> Esp32s3Spi3Io3pin { get; private set; } = null!;

    internal Esp32s3SpiConfigurationMenu() : base("SPI configuration")
    {
        SelectedSpiIOMode = this.Choice<SpiIOMode>(choice =>
        {
            choice.Prompt("SPI I/O Mode");
            choice.Default(SpiIOMode.Spi);

            choice.Option(SpiIOMode.Spi, "ESP32S3_SPI_IO_SPI", "SPI (4-line)");

            choice.Option(SpiIOMode.Qio, "ESP32S3_SPI_IO_QIO", "QIO (6-line)");
        });

        if (SelectedSpiIOMode.Is(SpiIOMode.Spi))
        {
            Esp32s3SpiSwcs = this.Config<bool>("ESP32S3_SPI_SWCS")
                .Prompt("SPI software CS")
                .Default(false)
                .Help("Use SPI software CS.");
        }

        if (Esp32s3SpiSwcs.Value)
        {
            Esp32s3SpiUdcs = this.Config<bool>("ESP32S3_SPI_UDCS")
                .Prompt("User defined CS")
                .Default(false)
                .Help("Use user-defined CS.");
        }

        Esp32s3SpiDma = this.Config<bool>("ESP32S3_SPI_DMA")
            .Prompt("SPI use GDMA")
            .Default(false)
            .Help("Enable support for transfers using the GDMA engine.");
        if (Symbols.Esp32s3SpiDma.Value)
        {
            Symbols.Esp32s3Dma.Value = true;
        }

        if (Esp32s3SpiDma.Value)
        {
            Esp32s3SpiDmaBufsize = this.Config<int>("ESP32S3_SPI_DMA_BUFSIZE")
                .Prompt("SPI Master GDMA buffer size")
                .Default(2048)
                .Help("This is used to calculate and allocate DMA description buffer,\nnot really allocate TX/RX buffer.");
        }

        if (Esp32s3SpiDma.Value && SelectedSpiIOMode.Is(SpiIOMode.Spi))
        {
            Esp32s3SpiDmathreshold = this.Config<int>("ESP32S3_SPI_DMATHRESHOLD")
                .Prompt("SPI Master GDMA threshold")
                .Default(64)
                .Help("When SPI GDMA is enabled, GDMA transfers whose size are below the\ndefined threshold will be performed by polling logic.");
        }

        if (Symbols.SpiSlave.Value)
        {
            Esp32s3SpiSlaveBufsize = this.Config<int>("ESP32S3_SPI_SLAVE_BUFSIZE")
                .Prompt("SPI Slave buffer size")
                .Default(2048);
        }

        if (Symbols.Esp32s3Spi2.Value)
        {
            Esp32s3Spi2Cspin = this.Config<int>("ESP32S3_SPI2_CSPIN")
                .Prompt("SPI2 CS Pin")
                .Default(10)
                .Range(static () => RuleValue.From("-1"), static () => RuleValue.From("48"));

            Esp32s3Spi2Clkpin = this.Config<int>("ESP32S3_SPI2_CLKPIN")
                .Prompt("SPI2 CLK Pin")
                .Default(12)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("48"));

            Esp32s3Spi2Mosipin = this.Config<int>("ESP32S3_SPI2_MOSIPIN")
                .Prompt("SPI2 MOSI Pin")
                .Default(11)
                .Range(static () => RuleValue.From("-1"), static () => RuleValue.From("48"));

            Esp32s3Spi2Misopin = this.Config<int>("ESP32S3_SPI2_MISOPIN")
                .Prompt("SPI2 MISO Pin")
                .Default(13)
                .Range(static () => RuleValue.From("-1"), static () => RuleValue.From("48"));

            if (SelectedSpiIOMode.Is(SpiIOMode.Qio))
            {
                Esp32s3Spi2Io2pin = this.Config<int>("ESP32S3_SPI2_IO2PIN")
                    .Prompt("SPI2 IO2 Pin")
                    .Default(14)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("48"));
            }

            if (SelectedSpiIOMode.Is(SpiIOMode.Qio))
            {
                Esp32s3Spi2Io3pin = this.Config<int>("ESP32S3_SPI2_IO3PIN")
                    .Prompt("SPI2 IO3 Pin")
                    .Default(9)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("48"));
            }
        }

        if (Symbols.Esp32s3Spi3.Value)
        {
            Esp32s3Spi3Cspin = this.Config<int>("ESP32S3_SPI3_CSPIN")
                .Prompt("SPI3 CS Pin")
                .Default(10)
                .Range(static () => RuleValue.From("-1"), static () => RuleValue.From("48"));

            Esp32s3Spi3Clkpin = this.Config<int>("ESP32S3_SPI3_CLKPIN")
                .Prompt("SPI3 CLK Pin")
                .Default(6)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("48"));

            Esp32s3Spi3Mosipin = this.Config<int>("ESP32S3_SPI3_MOSIPIN")
                .Prompt("SPI3 MOSI Pin")
                .Default(7)
                .Range(static () => RuleValue.From("-1"), static () => RuleValue.From("48"));

            Esp32s3Spi3Misopin = this.Config<int>("ESP32S3_SPI3_MISOPIN")
                .Prompt("SPI3 MISO Pin")
                .Default(2)
                .Range(static () => RuleValue.From("-1"), static () => RuleValue.From("48"));

            if (SelectedSpiIOMode.Is(SpiIOMode.Qio))
            {
                Esp32s3Spi3Io2pin = this.Config<int>("ESP32S3_SPI3_IO2PIN")
                    .Prompt("SPI3 IO2 Pin")
                    .Default(3)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("48"));
            }

            if (SelectedSpiIOMode.Is(SpiIOMode.Qio))
            {
                Esp32s3Spi3Io3pin = this.Config<int>("ESP32S3_SPI3_IO3PIN")
                    .Prompt("SPI3 IO3 Pin")
                    .Default(4)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("48"));
            }
        }
    }
}

internal sealed class Esp32s3UartConfigurationMenu : Menu
{
    public Config<int> Esp32s3RxFifoThrd { get; private set; } = null!;
    public Config<int> Esp32s3RxFifoTout { get; private set; } = null!;
    public Config<bool> Esp32s3Uart0Rs485 { get; private set; } = null!;
    public Config<int> Esp32s3Uart0Rs485DirPin { get; private set; } = null!;
    public Config<int> Esp32s3Uart0Rs485DirPolarity { get; private set; } = null!;
    public Config<int> Esp32s3Uart0Txpin { get; private set; } = null!;
    public Config<int> Esp32s3Uart0Rxpin { get; private set; } = null!;
    public Config<int> Esp32s3Uart0Rtspin { get; private set; } = null!;
    public Config<int> Esp32s3Uart0Ctspin { get; private set; } = null!;
    public Config<bool> Esp32s3Uart1Rs485 { get; private set; } = null!;
    public Config<int> Esp32s3Uart1Rs485DirPin { get; private set; } = null!;
    public Config<int> Esp32s3Uart1Rs485DirPolarity { get; private set; } = null!;
    public Config<int> Esp32s3Uart1Txpin { get; private set; } = null!;
    public Config<int> Esp32s3Uart1Rxpin { get; private set; } = null!;
    public Config<int> Esp32s3Uart1Rtspin { get; private set; } = null!;
    public Config<int> Esp32s3Uart1Ctspin { get; private set; } = null!;
    public Config<bool> Esp32s3Uart2Rs485 { get; private set; } = null!;
    public Config<int> Esp32s3Uart2Rs485DirPin { get; private set; } = null!;
    public Config<int> Esp32s3Uart2Rs485DirPolarity { get; private set; } = null!;
    public Config<int> Esp32s3Uart2Txpin { get; private set; } = null!;
    public Config<int> Esp32s3Uart2Rxpin { get; private set; } = null!;
    public Config<int> Esp32s3Uart2Rtspin { get; private set; } = null!;
    public Config<int> Esp32s3Uart2Ctspin { get; private set; } = null!;

    internal Esp32s3UartConfigurationMenu() : base("UART Configuration")
    {
        Esp32s3RxFifoThrd = this.Config<int>("ESP32S3_RX_FIFO_THRD")
            .Prompt("RX Fifo full threshold")
            .Default(120)
            .Help("Set how many received bytes must accumulate in the hardware RX FIFO\nbefore an RX FIFO full interrupt is generated. The ESP32-S3 UART FIFO\ncan hold 128 bytes, so leaving some headroom here helps prevent overflow\nwhile the interrupt handler drains the buffer.");

        Esp32s3RxFifoTout = this.Config<int>("ESP32S3_RX_FIFO_TOUT")
            .Prompt("RX Fifo timeout")
            .Default(10)
            .Help("Generate an RX timeout interrupt when the UART RX line stays idle for\nthis many bit periods and the FIFO has not reached the full threshold.\nLower values move data to the software FIFO sooner; higher values reduce\nthe interrupt rate on continuous transfers.");

        if (Symbols.Esp32s3Uart0.Value)
        {
            Esp32s3Uart0Rs485 = this.Config<bool>("ESP32S3_UART0_RS485")
                .Prompt("RS-485 on UART0")
                .Default(false)
                .Help("Enable RS-485 interface on UART0. Your board config will have to\nprovide GPIO_UART0_RS485_DIR pin definition.");

            if (Esp32s3Uart0Rs485.Value)
            {
                Esp32s3Uart0Rs485DirPin = this.Config<int>("ESP32S3_UART0_RS485_DIR_PIN")
                    .Prompt("UART0 RS-485 DIR pin")
                    .Default(25)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("48"))
                    .Help("DIR pin for RS-485 on UART0. This pin will control the RS485 enable\nTX of the RS485 transceiver.");
            }

            if (Esp32s3Uart0Rs485.Value)
            {
                Esp32s3Uart0Rs485DirPolarity = this.Config<int>("ESP32S3_UART0_RS485_DIR_POLARITY")
                    .Prompt("UART0 RS-485 DIR pin polarity")
                    .Default(1)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                    .Help("Polarity of DIR pin for RS-485 on UART0. Set to state on DIR pin which\nenables TX (0 - low / nTXEN, 1 - high / TXEN).");
            }

            Esp32s3Uart0Txpin = this.Config<int>("ESP32S3_UART0_TXPIN")
                .Prompt("UART0 Tx Pin")
                .Default(43)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("48"));

            Esp32s3Uart0Rxpin = this.Config<int>("ESP32S3_UART0_RXPIN")
                .Prompt("UART0 Rx Pin")
                .Default(44)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("48"));

            if (Symbols.SerialIflowcontrol.Value)
            {
                Esp32s3Uart0Rtspin = this.Config<int>("ESP32S3_UART0_RTSPIN")
                    .Prompt("UART0 RTS Pin")
                    .Default(15)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("48"));
            }

            if (Symbols.SerialOflowcontrol.Value)
            {
                Esp32s3Uart0Ctspin = this.Config<int>("ESP32S3_UART0_CTSPIN")
                    .Prompt("UART0 CTS Pin")
                    .Default(16)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("48"));
            }
        }

        if (Symbols.Esp32s3Uart1.Value)
        {
            Esp32s3Uart1Rs485 = this.Config<bool>("ESP32S3_UART1_RS485")
                .Prompt("RS-485 on UART1")
                .Default(false)
                .Help("Enable RS-485 interface on UART1. Your board config will have to\nprovide GPIO_UART1_RS485_DIR pin definition.");

            if (Esp32s3Uart1Rs485.Value)
            {
                Esp32s3Uart1Rs485DirPin = this.Config<int>("ESP32S3_UART1_RS485_DIR_PIN")
                    .Prompt("UART1 RS-485 DIR pin")
                    .Default(26)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("48"))
                    .Help("DIR pin for RS-485 on UART1. This pin will control the RS485 enable\nTX of the RS485 transceiver.");
            }

            if (Esp32s3Uart1Rs485.Value)
            {
                Esp32s3Uart1Rs485DirPolarity = this.Config<int>("ESP32S3_UART1_RS485_DIR_POLARITY")
                    .Prompt("UART1 RS-485 DIR pin polarity")
                    .Default(1)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                    .Help("Polarity of DIR pin for RS-485 on UART1. Set to state on DIR pin which\nenables TX (0 - low / nTXEN, 1 - high / TXEN).");
            }

            Esp32s3Uart1Txpin = this.Config<int>("ESP32S3_UART1_TXPIN")
                .Prompt("UART1 Tx Pin")
                .Default(17)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("48"));

            Esp32s3Uart1Rxpin = this.Config<int>("ESP32S3_UART1_RXPIN")
                .Prompt("UART1 Rx Pin")
                .Default(18)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("48"));

            if (Symbols.SerialIflowcontrol.Value)
            {
                Esp32s3Uart1Rtspin = this.Config<int>("ESP32S3_UART1_RTSPIN")
                    .Prompt("UART1 RTS Pin")
                    .Default(19)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("48"));
            }

            if (Symbols.SerialOflowcontrol.Value)
            {
                Esp32s3Uart1Ctspin = this.Config<int>("ESP32S3_UART1_CTSPIN")
                    .Prompt("UART1 CTS Pin")
                    .Default(20)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("48"));
            }
        }

        if (Symbols.Esp32s3Uart2.Value)
        {
            Esp32s3Uart2Rs485 = this.Config<bool>("ESP32S3_UART2_RS485")
                .Prompt("RS-485 on UART2")
                .Default(false)
                .Help("Enable RS-485 interface on UART2. Your board config will have to\nprovide GPIO_UART2_RS485_DIR pin definition.");

            if (Esp32s3Uart2Rs485.Value)
            {
                Esp32s3Uart2Rs485DirPin = this.Config<int>("ESP32S3_UART2_RS485_DIR_PIN")
                    .Prompt("UART2 RS-485 DIR pin")
                    .Default(27)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("48"))
                    .Help("DIR pin for RS-485 on UART2. This pin will control the RS485 enable\nTX of the RS485 transceiver.");
            }

            if (Esp32s3Uart2Rs485.Value)
            {
                Esp32s3Uart2Rs485DirPolarity = this.Config<int>("ESP32S3_UART2_RS485_DIR_POLARITY")
                    .Prompt("UART2 RS-485 DIR pin polarity")
                    .Default(1)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                    .Help("Polarity of DIR pin for RS-485 on UART2. Set to state on DIR pin which\nenables TX (0 - low / nTXEN, 1 - high / TXEN).");
            }

            Esp32s3Uart2Txpin = this.Config<int>("ESP32S3_UART2_TXPIN")
                .Prompt("UART2 Tx Pin")
                .Default(21)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("48"));

            Esp32s3Uart2Rxpin = this.Config<int>("ESP32S3_UART2_RXPIN")
                .Prompt("UART2 Rx Pin")
                .Default(22)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("48"));

            if (Symbols.SerialIflowcontrol.Value)
            {
                Esp32s3Uart2Rtspin = this.Config<int>("ESP32S3_UART2_RTSPIN")
                    .Prompt("UART2 RTS Pin")
                    .Default(23)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("48"));
            }

            if (Symbols.SerialOflowcontrol.Value)
            {
                Esp32s3Uart2Ctspin = this.Config<int>("ESP32S3_UART2_CTSPIN")
                    .Prompt("UART2 CTS Pin")
                    .Default(24)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("48"));
            }
        }
    }
}

internal sealed class Esp32s3I2cConfigurationMenu : Menu
{
    public enum RtcI2cSclPin { Value0, Value2 }
    public enum RtcI2cSdaPin { Value1, Value3 }
    public Config<int> Esp32s3I2c0Sclpin { get; private set; } = null!;
    public Config<int> Esp32s3I2c0Sdapin { get; private set; } = null!;
    public Config<int> Esp32s3I2c1Sclpin { get; private set; } = null!;
    public Config<int> Esp32s3I2c1Sdapin { get; private set; } = null!;
    public Choice<RtcI2cSclPin> SelectedRtcI2cSclPin { get; private set; } = null!;
    public Config<int> Esp32s3RtcI2cSclpin { get; private set; } = null!;
    public Choice<RtcI2cSdaPin> SelectedRtcI2cSdaPin { get; private set; } = null!;
    public Config<int> Esp32s3RtcI2cSdapin { get; private set; } = null!;
    public Config<int> Esp32s3I2ctimeosec { get; private set; } = null!;
    public Config<int> Esp32s3I2ctimeoms { get; private set; } = null!;

    internal Esp32s3I2cConfigurationMenu() : base("I2C Configuration")
    {
        if (Symbols.Esp32s3I2c0.Value)
        {
            Esp32s3I2c0Sclpin = this.Config<int>("ESP32S3_I2C0_SCLPIN")
                .Prompt("I2C0 SCL Pin")
                .Default(18, when: static () => Symbols.ArchChipEsp32s3wroom2n16r8v.Value)
                .Default(48, when: static () => Symbols.ArchChipEsp32s3wroom1n16r16v.Value)
                .Default(2, when: static () => !Symbols.ArchChipEsp32s3wroom2n16r8v.Value && !Symbols.ArchChipEsp32s3wroom2n16r8v.Value)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("48"));

            Esp32s3I2c0Sdapin = this.Config<int>("ESP32S3_I2C0_SDAPIN")
                .Prompt("I2C0 SDA Pin")
                .Default(8, when: static () => Symbols.ArchChipEsp32s3wroom2n16r8v.Value)
                .Default(47, when: static () => Symbols.ArchChipEsp32s3wroom1n16r16v.Value)
                .Default(1, when: static () => !Symbols.ArchChipEsp32s3wroom2n16r8v.Value && !Symbols.ArchChipEsp32s3wroom2n16r8v.Value)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("48"));
        }

        if (Symbols.Esp32s3I2c1.Value)
        {
            Esp32s3I2c1Sclpin = this.Config<int>("ESP32S3_I2C1_SCLPIN")
                .Prompt("I2C1 SCL Pin")
                .Default(5)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("48"));

            Esp32s3I2c1Sdapin = this.Config<int>("ESP32S3_I2C1_SDAPIN")
                .Prompt("I2C1 SDA Pin")
                .Default(4)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("48"));
        }

        if (Symbols.Esp32s3RtcI2c.Value)
        {
            SelectedRtcI2cSclPin = this.Choice<RtcI2cSclPin>(choice =>
            {
                choice.Prompt("RTC I2C SCL Pin");
                choice.Default(RtcI2cSclPin.Value0, when: static () => Symbols.Esp32s3I2c0.Value);
                choice.Default(RtcI2cSclPin.Value2, when: static () => !Symbols.Esp32s3I2c0.Value);

                choice.Option(RtcI2cSclPin.Value0, "ESP32S3_RTC_I2C_SCLPIN_0", "Use GPIO0 as RTC I2C SCL Pin");

                choice.Option(RtcI2cSclPin.Value2, "ESP32S3_RTC_I2C_SCLPIN_2", "Use GPIO2 as RTC I2C SCL Pin");
            });

            Esp32s3RtcI2cSclpin = this.Config<int>("ESP32S3_RTC_I2C_SCLPIN")
                .Default(0, when: () => SelectedRtcI2cSclPin.Is(RtcI2cSclPin.Value0))
                .Default(2, when: () => SelectedRtcI2cSclPin.Is(RtcI2cSclPin.Value2));

            SelectedRtcI2cSdaPin = this.Choice<RtcI2cSdaPin>(choice =>
            {
                choice.Prompt("RTC I2C SDA Pin");
                choice.Default(RtcI2cSdaPin.Value3);

                choice.Option(RtcI2cSdaPin.Value1, "ESP32S3_RTC_I2C_SDAPIN_1", "Use GPIO1 as RTC I2C SDA Pin");

                choice.Option(RtcI2cSdaPin.Value3, "ESP32S3_RTC_I2C_SDAPIN_3", "Use GPIO3 as RTC I2C SDA Pin");
            });

            Esp32s3RtcI2cSdapin = this.Config<int>("ESP32S3_RTC_I2C_SDAPIN")
                .Default(1, when: () => SelectedRtcI2cSdaPin.Is(RtcI2cSdaPin.Value1))
                .Default(3, when: () => SelectedRtcI2cSdaPin.Is(RtcI2cSdaPin.Value3));
        }

        if (Symbols.Esp32s3I2cPeriphMasterMode.Value)
        {
            Esp32s3I2ctimeosec = this.Config<int>("ESP32S3_I2CTIMEOSEC")
                .Prompt("Timeout seconds")
                .Default(0);
        }

        if (Symbols.Esp32s3I2cPeriphMasterMode.Value)
        {
            Esp32s3I2ctimeoms = this.Config<int>("ESP32S3_I2CTIMEOMS")
                .Prompt("Timeout milliseconds")
                .Default(500);
        }
    }
}

internal sealed class Esp32s3TwaiDriverOptionsMenu : Menu
{
    public Config<int> Esp32s3TwaiTxpin { get; private set; } = null!;
    public Config<int> Esp32s3TwaiRxpin { get; private set; } = null!;
    public Config<int> Esp32s3TwaiBitrate { get; private set; } = null!;
    public Config<int> Esp32s3TwaiSamplep { get; private set; } = null!;
    public Config<int> Esp32s3TwaiSjw { get; private set; } = null!;
    public Config<bool> Esp32s3TwaiSam { get; private set; } = null!;
    public Config<bool> Esp32s3TwaiRegdebug { get; private set; } = null!;

    internal Esp32s3TwaiDriverOptionsMenu() : base("TWAI driver options")
    {
        if (Symbols.Esp32s3Twai.Value)
        {
            Esp32s3TwaiTxpin = this.Config<int>("ESP32S3_TWAI_TXPIN")
                .Prompt("TWAI TX Pin")
                .Default(0);

            Esp32s3TwaiRxpin = this.Config<int>("ESP32S3_TWAI_RXPIN")
                .Prompt("TWAI RX Pin")
                .Default(2);

            Esp32s3TwaiBitrate = this.Config<int>("ESP32S3_TWAI_BITRATE")
                .Prompt("TWAI bitrate")
                .Default(1000000)
                .Help("TWAI bit rate.");

            Esp32s3TwaiSamplep = this.Config<int>("ESP32S3_TWAI_SAMPLEP")
                .Prompt("TWAI sample point")
                .Default(80)
                .Help("TWAI sample point location as a percent value.");

            Esp32s3TwaiSjw = this.Config<int>("ESP32S3_TWAI_SJW")
                .Prompt("TWAI synchronization jump width")
                .Default(3)
                .Help("SJW limits the number of Time Quanta corrections during bit\nResynchronization.");

            Esp32s3TwaiSam = this.Config<bool>("ESP32S3_TWAI_SAM")
                .Prompt("TWAI sampling")
                .Default(false)
                .Help("The bus is sampled 3 times (recommended for low to medium speed buses\nto spikes on the bus-line).");
        }

        if (Symbols.DebugCanInfo.Value)
        {
            Esp32s3TwaiRegdebug = this.Config<bool>("ESP32S3_TWAI_REGDEBUG")
                .Prompt("TWAI register level debug")
                .Default(false)
                .Help("Output detailed register-level TWAI debug information. Requires also\nCONFIG_DEBUG_CAN_INFO.");
        }
    }
}

internal sealed class Esp32s3PhyMenu : Menu
{
    public Config<bool> Esp32s3PhyInitDataInPartition { get; private set; } = null!;
    public Config<bool> Esp32s3PhyDefaultInitIfInvalid { get; private set; } = null!;
    public Config<bool> Esp32s3SupportMultiplePhyInitData { get; private set; } = null!;
    public Config<bool> Esp32s3PhyInitDataError { get; private set; } = null!;

    internal Esp32s3PhyMenu() : base("PHY")
    {
        Esp32s3PhyInitDataInPartition = this.Config<bool>("ESP32S3_PHY_INIT_DATA_IN_PARTITION", isMenu: true)
            .Prompt("Use a partition to store PHY init data")
            .Default(false)
            .Help("If enabled, PHY init data will be loaded from a partition. Otherwise,\nPHY init data will be embedded into the application binary.\n\nWhen using a custom partition table, make sure that the PHY data\npartition is included (type: 'data', subtype: 'phy').\n\nIf PHY init data is stored in a partition, it has to be flashed there,\notherwise runtime error will occur.");

        if (Esp32s3PhyInitDataInPartition.Value)
        {
            Esp32s3PhyDefaultInitIfInvalid = this.Config<bool>("ESP32S3_PHY_DEFAULT_INIT_IF_INVALID")
                .Prompt("Reset default PHY init data if invalid")
                .Default(false)
                .Help("If enabled, PHY init data will be restored to default if\nit cannot be verified successfully to avoid endless bootloops.\n\nIf unsure, choose 'n'.");
        }

        if (Esp32s3PhyInitDataInPartition.Value)
        {
            if (Esp32s3PhyInitDataInPartition.Value)
            {
                Esp32s3SupportMultiplePhyInitData = this.Config<bool>("ESP32S3_SUPPORT_MULTIPLE_PHY_INIT_DATA")
                    .Prompt("Support multiple PHY init data bin")
                    .Default(false)
                    .Help("If enabled, the corresponding PHY init data type can be automatically switched\naccording to the country code. China's PHY init data bin is used by default.\nCan be modified by country information in API esp_wifi_set_country().\nThe priority of switching the PHY init data type is:\n1. Country configured by API esp_wifi_set_country()\nand the parameter policy is WIFI_COUNTRY_POLICY_MANUAL.\n2. Country notified by the connected AP.\n3. Country configured by API esp_wifi_set_country()\nand the parameter policy is WIFI_COUNTRY_POLICY_AUTO.");
            }

            if (Esp32s3SupportMultiplePhyInitData.Value)
            {
                Esp32s3PhyInitDataError = this.Config<bool>("ESP32S3_PHY_INIT_DATA_ERROR")
                    .Prompt("Terminate operation when PHY init data error")
                    .Default(false)
                    .Help("If enabled, when an error occurs while the PHY init data is updated,\nthe program will terminate and restart.\nIf not enabled, the PHY init data will not be updated when an error occurs.");
            }
        }
    }
}

internal sealed class Esp32s3TimerCounterConfigurationMenu : Menu
{
    public Config<bool> Esp32s3Oneshot { get; private set; } = null!;
    public Config<bool> Esp32s3Freerun { get; private set; } = null!;

    internal Esp32s3TimerCounterConfigurationMenu() : base("Timer/Counter Configuration")
    {
        Esp32s3Oneshot = this.Config<bool>("ESP32S3_ONESHOT")
            .Prompt("One-shot wrapper")
            .Default(false)
            .Help("Enable a wrapper around the low level timer/counter functions to\nsupport one-shot timer.");

        Esp32s3Freerun = this.Config<bool>("ESP32S3_FREERUN")
            .Prompt("Free-running wrapper")
            .Default(false)
            .Help("Enable a wrapper around the low level timer/counter functions to\nsupport a free-running timer.");
    }
}

internal sealed class Esp32s3RtcConfigurationMenu : Menu
{
    public enum Esp32s3RtcClkSrc { IntRc, ExtXtal, ExtOsc, Int8md256 }
    public Choice<Esp32s3RtcClkSrc> SelectedEsp32s3RtcClkSrc { get; private set; } = null!;
    public Config<bool> Esp32s3SystemBbpllRecalib { get; private set; } = null!;

    internal Esp32s3RtcConfigurationMenu() : base("RTC Configuration")
    {
        SelectedEsp32s3RtcClkSrc = this.Choice<Esp32s3RtcClkSrc>("ESP32S3_RTC_CLK_SRC", choice =>
        {
            choice.Prompt("RTC clock source");
            choice.Default(Esp32s3RtcClkSrc.IntRc);
            choice.Help("Choose which clock is used as RTC clock source.\n\n- \"Internal 150kHz oscillator\" option provides lowest deep sleep current\n        consumption, and does not require extra external components. However\n        frequency stability with respect to temperature is poor, so time may\n        drift in deep/light sleep modes.\n- \"External 32kHz crystal\" provides better frequency stability, at the\n        expense of slightly higher (1uA) deep sleep current consumption.\n- \"External 32kHz oscillator\" allows using 32kHz clock generated by an\n        external circuit. In this case, external clock signal must be connected\n        to 32K_XN pin. Amplitude should be <1.2V in case of sine wave signal,\n        and <1V in case of square wave signal. Common mode voltage should be\n        0.1 < Vcm < 0.5Vamp, where Vamp is the signal amplitude.\n        Additionally, 1nF capacitor must be connected between 32K_XP pin and\n        ground. 32K_XP pin can not be used as a GPIO in this case.\n- \"Internal 8.5MHz oscillator divided by 256\" option results in higher\n        deep sleep current (by 5uA) but has better frequency stability than\n        the internal 150kHz oscillator. It does not require external components.");

            choice.Option(Esp32s3RtcClkSrc.IntRc, "ESP32S3_RTC_CLK_INT_RC", "Internal 150kHz RC oscillator");

            choice.Option(Esp32s3RtcClkSrc.ExtXtal, "ESP32S3_RTC_CLK_EXT_XTAL", "External 32kHz crystal");
            if (choice.Is(Esp32s3RtcClkSrc.ExtXtal))
            {
                Symbols.EspSystemRtcExtXtal.Raw = "y";
            }

            choice.Option(Esp32s3RtcClkSrc.ExtOsc, "ESP32S3_RTC_CLK_EXT_OSC", "External 32kHz oscillator at 32K_XN pin");
            if (choice.Is(Esp32s3RtcClkSrc.ExtOsc))
            {
                Symbols.EspSystemRtcExtXtal.Raw = "y";
            }

            choice.Option(Esp32s3RtcClkSrc.Int8md256, "ESP32S3_RTC_CLK_INT_8MD256", "Internal 8.5MHz oscillator, divided by 256 (~33kHz)");
        });

        Esp32s3SystemBbpllRecalib = this.Config<bool>("ESP32S3_SYSTEM_BBPLL_RECALIB")
            .Prompt("Re-calibration BBPLL at startup")
            .Default(true)
            .Help("This configuration helps to address an BBPLL inaccurate issue when boot from certain\nbootloader version, which may increase about the boot-up time by about 200 us.\nDisable this when your bootloader is built with ESP-IDF version v5.2 and above.");
    }
}

internal sealed class Esp32s3SpiFlashConfigurationMenu : Menu
{
    public enum Esp32s3FlashMode { Dio, Dout, Qio, Qout, Oct }
    public enum Esp32s3FlashFreq { Value120m, Value80m, Value40m, Value20m }
    public enum Esp32s3FlashSampleMode { Dtr, Str }
    public enum Esp32s3FlashSize { Value4m, Value8m, Value16m, Value32m }
    public Choice<Esp32s3FlashMode> SelectedEsp32s3FlashMode { get; private set; } = null!;
    public Choice<Esp32s3FlashFreq> SelectedEsp32s3FlashFreq { get; private set; } = null!;
    public Config<int> Esp32s3FlashFreq2 { get; private set; } = null!;
    public Choice<Esp32s3FlashSampleMode> SelectedEsp32s3FlashSampleMode { get; private set; } = null!;
    public Config<bool> Esp32s3SpiFlashDontUseRomCode { get; private set; } = null!;
    public Config<bool> Esp32s3SpiFlashUse32bitAddress { get; private set; } = null!;
    public Choice<Esp32s3FlashSize> SelectedEsp32s3FlashSize { get; private set; } = null!;
    public Config<bool> Esp32s3HaveOtaPartition { get; private set; } = null!;
    public Config<Hex> Esp32s3OtaPrimarySlotOffset { get; private set; } = null!;
    public Config<string> Esp32s3OtaPrimarySlotDevpath { get; private set; } = null!;
    public Config<Hex> Esp32s3OtaSecondarySlotOffset { get; private set; } = null!;
    public Config<string> Esp32s3OtaSecondarySlotDevpath { get; private set; } = null!;
    public Config<Hex> Esp32s3OtaSlotSize { get; private set; } = null!;
    public Config<Hex> Esp32s3OtaScratchOffset { get; private set; } = null!;
    public Config<Hex> Esp32s3OtaScratchSize { get; private set; } = null!;
    public Config<string> Esp32s3OtaScratchDevpath { get; private set; } = null!;
    public Config<bool> Esp32s3Mtd { get; private set; } = null!;
    public Config<int> Esp32s3SpiflashMtdBlksize { get; private set; } = null!;
    public Config<bool> Esp32s3StorageMtdDebug { get; private set; } = null!;
    public Config<int> Esp32s3SpiflashOpTaskStacksize { get; private set; } = null!;
    public Config<bool> Esp32s3SpiFlashSupportPsramStack { get; private set; } = null!;
    public Config<bool> Esp32s3PartitionTable { get; private set; } = null!;
    public Config<string> Esp32s3PartitionMountpt { get; private set; } = null!;

    internal Esp32s3SpiFlashConfigurationMenu() : base("SPI Flash configuration")
    {
        SelectedEsp32s3FlashMode = this.Choice<Esp32s3FlashMode>("ESP32S3_FLASH_MODE", choice =>
        {
            choice.Prompt("SPI Flash mode");
            choice.Default(Esp32s3FlashMode.Dio);
            choice.Help("These options control how many I/O pins are used for communication\nwith the attached SPI Flash chip.\nThe option selected here is then used by esptool when flashing.");

            choice.Option(Esp32s3FlashMode.Dio, "ESP32S3_FLASH_MODE_DIO", "Dual IO (DIO)");

            choice.Option(Esp32s3FlashMode.Dout, "ESP32S3_FLASH_MODE_DOUT", "Dual Output (DOUT)");

            choice.Option(Esp32s3FlashMode.Qio, "ESP32S3_FLASH_MODE_QIO", "Quad IO (QIO)");

            choice.Option(Esp32s3FlashMode.Qout, "ESP32S3_FLASH_MODE_QOUT", "Quad Output (QOUT)");

            choice.Option(Esp32s3FlashMode.Oct, "ESP32S3_FLASH_MODE_OCT", "Octal");
            if (choice.Is(Esp32s3FlashMode.Oct))
            {
                Symbols.Esp32s3SpiFlashDontUseRomCode.Value = true;
            }
        });

        SelectedEsp32s3FlashFreq = this.Choice<Esp32s3FlashFreq>("ESP32S3_FLASH_FREQ", choice =>
        {
            choice.Prompt("SPI Flash frequency");
            choice.Default(Esp32s3FlashFreq.Value40m);
            choice.Help("SPI Flash frequency");

            choice.Option(Esp32s3FlashFreq.Value120m, "ESP32S3_FLASH_FREQ_120M", "120 MHz");

            choice.Option(Esp32s3FlashFreq.Value80m, "ESP32S3_FLASH_FREQ_80M", "80 MHz");

            choice.Option(Esp32s3FlashFreq.Value40m, "ESP32S3_FLASH_FREQ_40M", "40 MHz");

            choice.Option(Esp32s3FlashFreq.Value20m, "ESP32S3_FLASH_FREQ_20M", "20 MHz");
        });

        Esp32s3FlashFreq2 = this.Config<int>("ESP32S3_FLASH_FREQ")
            .Default(120, when: () => SelectedEsp32s3FlashFreq.Is(Esp32s3FlashFreq.Value120m))
            .Default(80, when: () => SelectedEsp32s3FlashFreq.Is(Esp32s3FlashFreq.Value80m))
            .Default(40, when: () => SelectedEsp32s3FlashFreq.Is(Esp32s3FlashFreq.Value40m))
            .Default(20, when: () => SelectedEsp32s3FlashFreq.Is(Esp32s3FlashFreq.Value20m));

        SelectedEsp32s3FlashSampleMode = this.Choice<Esp32s3FlashSampleMode>("ESP32S3_FLASH_SAMPLE_MODE", choice =>
        {
            choice.Prompt("Flash Sampling Mode");
            choice.Default(Esp32s3FlashSampleMode.Dtr, when: () => SelectedEsp32s3FlashMode.Is(Esp32s3FlashMode.Oct));
            choice.Default(Esp32s3FlashSampleMode.Str, when: () => !SelectedEsp32s3FlashMode.Is(Esp32s3FlashMode.Oct));

            if (SelectedEsp32s3FlashMode.Is(Esp32s3FlashMode.Oct))
            {
                choice.Option(Esp32s3FlashSampleMode.Dtr, "ESP32S3_FLASH_SAMPLE_MODE_DTR", "DTR Mode");
            }

            choice.Option(Esp32s3FlashSampleMode.Str, "ESP32S3_FLASH_SAMPLE_MODE_STR", "STR Mode");
        });

        Esp32s3SpiFlashDontUseRomCode = this.Config<bool>("ESP32S3_SPI_FLASH_DONT_USE_ROM_CODE")
            .Prompt("Don't use SPI flash driver in ROM")
            .Default(true)
            .Help("Use source code for SPI flash driver instead of functions\nin ROM.");

        Esp32s3SpiFlashUse32bitAddress = this.Config<bool>("ESP32S3_SPI_FLASH_USE_32BIT_ADDRESS")
            .Prompt("SPI flash uses 32-bit address")
            .Default(false)
            .Help("SPI flash driver in ROM only support 24-bit address access,\nif select the option, it will force to use source code instead\nof functions in ROM, so that SPI flash driver can access full\n32-bit address.");
        if (Symbols.Esp32s3SpiFlashUse32BitAddress.Value)
        {
            Symbols.Esp32s3SpiFlashDontUseRomCode.Value = true;
        }

        if (Symbols.ArchChipEsp32s3custom.Value)
        {
            SelectedEsp32s3FlashSize = this.Choice<Esp32s3FlashSize>("ESP32S3_FLASH_SIZE", choice =>
            {
                choice.Prompt("ESP32S3 Custom Module Flash Size");
                choice.Default(Esp32s3FlashSize.Value4m);

                choice.Option(Esp32s3FlashSize.Value4m, "ESP32S3CUSTOM_FLASH_4M", "ESP32S3 Flash 4MB");
                if (choice.Is(Esp32s3FlashSize.Value4m))
                {
                    Symbols.Esp32s3Flash4M.Value = true;
                }

                choice.Option(Esp32s3FlashSize.Value8m, "ESP32S3CUSTOM_FLASH_8M", "ESP32S3 Flash 8MB");
                if (choice.Is(Esp32s3FlashSize.Value8m))
                {
                    Symbols.Esp32s3Flash8M.Value = true;
                }

                choice.Option(Esp32s3FlashSize.Value16m, "ESP32S3CUSTOM_FLASH_16M", "ESP32S3 Flash 16MB");
                if (choice.Is(Esp32s3FlashSize.Value16m))
                {
                    Symbols.Esp32s3Flash16M.Value = true;
                }

                choice.Option(Esp32s3FlashSize.Value32m, "ESP32S3CUSTOM_FLASH_32M", "ESP32S3 Flash 32MB");
                if (choice.Is(Esp32s3FlashSize.Value32m))
                {
                    Symbols.Esp32s3Flash32M.Value = true;
                    Symbols.Esp32s3SpiFlashUse32BitAddress.Value = true;
                }
            });
        }

        Esp32s3HaveOtaPartition = this.Config<bool>("ESP32S3_HAVE_OTA_PARTITION")
            .Default(false);

        if (Esp32s3HaveOtaPartition.Value)
        {
            this.Comment("Application Image OTA Update support");

            Esp32s3OtaPrimarySlotOffset = this.Config<Hex>("ESP32S3_OTA_PRIMARY_SLOT_OFFSET")
                .Prompt("Application image primary slot offset")
                .Default(static () => RuleValue.From("0x20000"));

            Esp32s3OtaPrimarySlotDevpath = this.Config<string>("ESP32S3_OTA_PRIMARY_SLOT_DEVPATH")
                .Prompt("Application image primary slot device path")
                .Default("/dev/ota0");

            Esp32s3OtaSecondarySlotOffset = this.Config<Hex>("ESP32S3_OTA_SECONDARY_SLOT_OFFSET")
                .Prompt("Application image secondary slot offset")
                .Default(static () => RuleValue.From("0x120000"));

            Esp32s3OtaSecondarySlotDevpath = this.Config<string>("ESP32S3_OTA_SECONDARY_SLOT_DEVPATH")
                .Prompt("Application image secondary slot device path")
                .Default("/dev/ota1");

            Esp32s3OtaSlotSize = this.Config<Hex>("ESP32S3_OTA_SLOT_SIZE")
                .Prompt("Application image slot size (in bytes)")
                .Default(static () => RuleValue.From("0x100000"));

            Esp32s3OtaScratchOffset = this.Config<Hex>("ESP32S3_OTA_SCRATCH_OFFSET")
                .Prompt("Scratch partition offset")
                .Default(static () => RuleValue.From("0x220000"));

            Esp32s3OtaScratchSize = this.Config<Hex>("ESP32S3_OTA_SCRATCH_SIZE")
                .Prompt("Scratch partition size")
                .Default(static () => RuleValue.From("0x40000"));

            Esp32s3OtaScratchDevpath = this.Config<string>("ESP32S3_OTA_SCRATCH_DEVPATH")
                .Prompt("Scratch partition device path")
                .Default("/dev/otascratch");
        }

        if (Symbols.Esp32s3Spiflash.Value)
        {
            this.Comment("General storage MTD configuration");

            Esp32s3Mtd = this.Config<bool>("ESP32S3_MTD")
                .Prompt("MTD driver")
                .Default(true)
                .Help("Initialize an MTD driver for the ESP32-S3 SPI Flash, which will\nadd an entry at /dev for application access from userspace.");
            if (Symbols.Esp32s3Mtd.Value)
            {
                Symbols.Mtd.Value = true;
                Symbols.MtdByteWrite.Value = true;
                Symbols.MtdPartition.Value = true;
                if (!Symbols.Esp32s3PartitionTable.Value && !Symbols.Esp32s3Spiram.Value)
                {
                    Symbols.EspressifMtd.Value = true;
                }
            }

            if (Esp32s3Mtd.Value)
            {
                Esp32s3SpiflashMtdBlksize = this.Config<int>("ESP32S3_SPIFLASH_MTD_BLKSIZE")
                    .Prompt("Storage MTD block size")
                    .Default(256);
            }

            if (Esp32s3Mtd.Value && Symbols.DebugFsInfo.Value)
            {
                Esp32s3StorageMtdDebug = this.Config<bool>("ESP32S3_STORAGE_MTD_DEBUG")
                    .Prompt("Storage MTD Debug")
                    .Default(false)
                    .Help("If this option is enabled, Storage MTD driver read and write functions\nwill output input parameters and return values (if applicable).");
            }

            if (Symbols.Smp.Value)
            {
                Esp32s3SpiflashOpTaskStacksize = this.Config<int>("ESP32S3_SPIFLASH_OP_TASK_STACKSIZE")
                    .Prompt("The SPI flash operation task stack size")
                    .Default(768)
                    .Help("When SMP is enabled, it is needed to create two tasks (one for each\ncore) to be able to run IRAM-enabled interrupts. These tasks ensures\nthat the core that isn't performing the SPI flash operation is able\nto disable non-IRAM interrupts and wait for the SPI flash operation\nto be finished.");
            }

            Esp32s3SpiFlashSupportPsramStack = this.Config<bool>("ESP32S3_SPI_FLASH_SUPPORT_PSRAM_STACK")
                .Help("Enable this option, Tasks which use PSRAM as stack\ncan do SPI Flash read/write/erase/map/unmap. Otherwise,\nit may cause exception, the root cause is as following:\n        1. When operating SPI flash, cache is also disable,\n                then software can't access PSRAM by data cache.\n        2. SPI flash read/write/erase functions have instruction like\n                stack-pop and stack-push which may use stack buffer which is\n                PSRAM space or load/store temp variables which locate in PSRAM space too.\n        3. Once operation in step 2 triggers, CPU will trigger exception.\nSo related SPI flash functions should be sent and run in tasks which use SRAM as task stack.");

            this.Comment("Partition Table configuration");

            if (Esp32s3Mtd.Value)
            {
                Esp32s3PartitionTable = this.Config<bool>("ESP32S3_PARTITION_TABLE")
                    .Prompt("Create MTD partitions from Partition Table")
                    .Default(false)
                    .Help("Decode partition table and initialize partitions as MTD.");
                if (Symbols.Esp32s3PartitionTable.Value)
                {
                    Symbols.Esp32s3AppFormatLegacy.Value = true;
                }
            }

            if (Esp32s3PartitionTable.Value)
            {
                Esp32s3PartitionMountpt = this.Config<string>("ESP32S3_PARTITION_MOUNTPT")
                    .Prompt("Partition mount point")
                    .Default("/dev/esp/partition/");
            }
        }
    }
}

internal sealed class Esp32s3LedcConfigurationMenu : Menu
{
    public Config<bool> Esp32s3LedcTim0 { get; private set; } = null!;
    public Config<int> Esp32s3LedcTim0Channels { get; private set; } = null!;
    public Config<bool> Esp32s3LedcTim1 { get; private set; } = null!;
    public Config<int> Esp32s3LedcTim1Channels { get; private set; } = null!;
    public Config<bool> Esp32s3LedcTim2 { get; private set; } = null!;
    public Config<int> Esp32s3LedcTim2Channels { get; private set; } = null!;
    public Config<bool> Esp32s3LedcTim3 { get; private set; } = null!;
    public Config<int> Esp32s3LedcTim3Channels { get; private set; } = null!;
    public Config<int> Esp32s3LedcChannel0Pin { get; private set; } = null!;
    public Config<int> Esp32s3LedcChannel1Pin { get; private set; } = null!;
    public Config<int> Esp32s3LedcChannel2Pin { get; private set; } = null!;
    public Config<int> Esp32s3LedcChannel3Pin { get; private set; } = null!;
    public Config<int> Esp32s3LedcChannel4Pin { get; private set; } = null!;
    public Config<int> Esp32s3LedcChannel5Pin { get; private set; } = null!;
    public Config<int> Esp32s3LedcChannel6Pin { get; private set; } = null!;
    public Config<int> Esp32s3LedcChannel7Pin { get; private set; } = null!;

    internal Esp32s3LedcConfigurationMenu() : base("LEDC Configuration")
    {
        Esp32s3LedcTim0 = this.Config<bool>("ESP32S3_LEDC_TIM0", isMenu: true)
            .Prompt("Timer 0")
            .Default(false);

        if (Esp32s3LedcTim0.Value)
        {
            Esp32s3LedcTim0Channels = this.Config<int>("ESP32S3_LEDC_TIM0_CHANNELS")
                .Prompt("Number of Timer 0 channels")
                .Default(2);
        }

        Esp32s3LedcTim1 = this.Config<bool>("ESP32S3_LEDC_TIM1", isMenu: true)
            .Prompt("Timer 1")
            .Default(false);

        if (Esp32s3LedcTim1.Value)
        {
            Esp32s3LedcTim1Channels = this.Config<int>("ESP32S3_LEDC_TIM1_CHANNELS")
                .Prompt("Number of Timer 1 channels")
                .Default(2);
        }

        Esp32s3LedcTim2 = this.Config<bool>("ESP32S3_LEDC_TIM2", isMenu: true)
            .Prompt("Timer 2")
            .Default(false);

        if (Esp32s3LedcTim2.Value)
        {
            Esp32s3LedcTim2Channels = this.Config<int>("ESP32S3_LEDC_TIM2_CHANNELS")
                .Prompt("Number of Timer 2 channels")
                .Default(2);
        }

        Esp32s3LedcTim3 = this.Config<bool>("ESP32S3_LEDC_TIM3", isMenu: true)
            .Prompt("Timer 3")
            .Default(false);

        if (Esp32s3LedcTim3.Value)
        {
            Esp32s3LedcTim3Channels = this.Config<int>("ESP32S3_LEDC_TIM3_CHANNELS")
                .Prompt("Number of Timer 3 channels")
                .Default(2);
        }

        Esp32s3LedcChannel0Pin = this.Config<int>("ESP32S3_LEDC_CHANNEL0_PIN")
            .Prompt("Channel 0 pin")
            .Default(2);

        Esp32s3LedcChannel1Pin = this.Config<int>("ESP32S3_LEDC_CHANNEL1_PIN")
            .Prompt("Channel 1 pin")
            .Default(3);

        Esp32s3LedcChannel2Pin = this.Config<int>("ESP32S3_LEDC_CHANNEL2_PIN")
            .Prompt("Channel 2 pin")
            .Default(4);

        Esp32s3LedcChannel3Pin = this.Config<int>("ESP32S3_LEDC_CHANNEL3_PIN")
            .Prompt("Channel 3 pin")
            .Default(5);

        Esp32s3LedcChannel4Pin = this.Config<int>("ESP32S3_LEDC_CHANNEL4_PIN")
            .Prompt("Channel 4 pin")
            .Default(6);

        Esp32s3LedcChannel5Pin = this.Config<int>("ESP32S3_LEDC_CHANNEL5_PIN")
            .Prompt("Channel 5 pin")
            .Default(7);

        Esp32s3LedcChannel6Pin = this.Config<int>("ESP32S3_LEDC_CHANNEL6_PIN")
            .Prompt("Channel 6 pin")
            .Default(8);

        Esp32s3LedcChannel7Pin = this.Config<int>("ESP32S3_LEDC_CHANNEL7_PIN")
            .Prompt("Channel 7 pin")
            .Default(9);
    }
}

internal sealed class Esp32s3McpwmConfigurationMenu : Menu
{
    public Config<bool> EspMcpwmMotor { get; private set; } = null!;
    public Esp32s3McpwmMotorConfigurationMenu McpwmMotorConfiguration { get; private set; } = null!;
    public Config<bool> EspMcpwmCapture { get; private set; } = null!;
    public Config<bool> EspMcpwmCaptureCh0 { get; private set; } = null!;
    public Config<int> EspMcpwmCaptureCh0Gpio { get; private set; } = null!;
    public Config<bool> EspMcpwmCaptureCh1 { get; private set; } = null!;
    public Config<int> EspMcpwmCaptureCh1Gpio { get; private set; } = null!;
    public Config<bool> EspMcpwmCaptureCh2 { get; private set; } = null!;
    public Config<int> EspMcpwmCaptureCh2Gpio { get; private set; } = null!;
    public Config<bool> EspMcpwmTestLoopback { get; private set; } = null!;

    internal Esp32s3McpwmConfigurationMenu() : base("MCPWM Configuration")
    {
        EspMcpwmMotor = this.Config<bool>("ESP_MCPWM_MOTOR")
            .Prompt("MCPWM Motor Support")
            .Default(false);

        if (EspMcpwmMotor.Value)
        {
            McpwmMotorConfiguration = this.Add(new Esp32s3McpwmMotorConfigurationMenu());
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

internal sealed class Esp32s3AdcConfigurationMenu : Menu
{
    public enum EspressifAdc1Attenuation { Value0, Value25, Value6, Value12 }
    public enum EspressifAdc1Mode { OneShot, Continuous }
    public enum EspressifAdc2Attenuation { Value0, Value25, Value6, Value12 }
    public enum EspressifAdc2Mode { OneShot, Continuous }
    public Config<string> EspressifAdc1Devname { get; private set; } = null!;
    public Choice<EspressifAdc1Attenuation> SelectedEspressifAdc1Attenuation { get; private set; } = null!;
    public Config<int> EspressifAdc1Attenuation2 { get; private set; } = null!;
    public Choice<EspressifAdc1Mode> SelectedEspressifAdc1Mode { get; private set; } = null!;
    public Esp32s3Adc1ChannelSelectionMenu Adc1ChannelSelection { get; private set; } = null!;
    public Config<string> EspressifAdc2Devname { get; private set; } = null!;
    public Choice<EspressifAdc2Attenuation> SelectedEspressifAdc2Attenuation { get; private set; } = null!;
    public Config<int> EspressifAdc2Attenuation2 { get; private set; } = null!;
    public Choice<EspressifAdc2Mode> SelectedEspressifAdc2Mode { get; private set; } = null!;
    public Esp32s3Adc2ChannelSelectionMenu Adc2ChannelSelection { get; private set; } = null!;

    internal Esp32s3AdcConfigurationMenu() : base("ADC Configuration")
    {
        if (Symbols.EspressifAdc1.Value)
        {
            EspressifAdc1Devname = this.Config<string>("ESPRESSIF_ADC_1_DEVNAME")
                .Prompt("ADC 1 Device Name")
                .Default("/dev/adc0");

            if (!Symbols.Esp32s3Adc.Value)
            {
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
            }

            EspressifAdc1Attenuation2 = this.Config<int>("ESPRESSIF_ADC_1_ATTENUATION")
                .Default(0, when: () => SelectedEspressifAdc1Attenuation.Is(EspressifAdc1Attenuation.Value0) || Symbols.Esp32s3AdcVol950.Value)
                .Default(1, when: () => SelectedEspressifAdc1Attenuation.Is(EspressifAdc1Attenuation.Value25) || Symbols.Esp32s3AdcVol1250.Value)
                .Default(2, when: () => SelectedEspressifAdc1Attenuation.Is(EspressifAdc1Attenuation.Value6) || Symbols.Esp32s3AdcVol1750.Value)
                .Default(3, when: () => SelectedEspressifAdc1Attenuation.Is(EspressifAdc1Attenuation.Value12) || Symbols.Esp32s3AdcVol3100.Value);

            SelectedEspressifAdc1Mode = this.Choice<EspressifAdc1Mode>("ESPRESSIF_ADC_1_MODE", choice =>
            {
                choice.Prompt("ADC 1 Mode");
                choice.Default(EspressifAdc1Mode.OneShot);
                choice.Help("Select operating mode for ADC 1.");

                choice.Option(EspressifAdc1Mode.OneShot, "ESPRESSIF_ADC_1_MODE_ONE_SHOT", "One-Shot Mode");

                choice.Option(EspressifAdc1Mode.Continuous, "ESPRESSIF_ADC_1_MODE_CONTINUOUS", "Continuous Mode");
            });

            Adc1ChannelSelection = this.Add(new Esp32s3Adc1ChannelSelectionMenu());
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

            Adc2ChannelSelection = this.Add(new Esp32s3Adc2ChannelSelectionMenu());
        }
    }
}

internal sealed class Esp32s3UsbOtgConfigurationMenu : Menu
{
    public enum UsbOtgMode { Device }
    public Choice<UsbOtgMode> SelectedUsbOtgMode { get; private set; } = null!;
    public Config<int> Esp32s3OtgEndpointNum { get; private set; } = null!;
    public Config<bool> Esp32s3OtgDebugRegister { get; private set; } = null!;

    internal Esp32s3UsbOtgConfigurationMenu() : base("USB OTG Configuration")
    {
        SelectedUsbOtgMode = this.Choice<UsbOtgMode>(choice =>
        {
            choice.Prompt("USB OTG Mode");
            choice.Default(UsbOtgMode.Device);

            choice.Option(UsbOtgMode.Device, "ESP32S3_OTG_DEVICE", "Device");
            if (choice.Is(UsbOtgMode.Device))
            {
                Symbols.Usbdev.Value = true;
            }
        });

        if (SelectedUsbOtgMode.Is(UsbOtgMode.Device))
        {
            Esp32s3OtgEndpointNum = this.Config<int>("ESP32S3_OTG_ENDPOINT_NUM")
                .Prompt("Additional Endpoint Number Except Endpoint 0")
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("6"))
                .Default(3);
        }

        if (Symbols.DebugUsbInfo.Value)
        {
            Esp32s3OtgDebugRegister = this.Config<bool>("ESP32S3_OTG_DEBUG_REGISTER")
                .Prompt("Debug Register Get/Set")
                .Default(false);
        }
    }
}

internal sealed class Esp32s3LcdControllerConfigurationMenu : Menu
{
    public Esp32s3LcdPinConfigurationMenu LcdPinConfiguration { get; private set; } = null!;
    public Esp32s3LcdDisplayConfigurationMenu LcdDisplayConfiguration { get; private set; } = null!;
    public Config<bool> Esp32s3LcdRegdebug { get; private set; } = null!;

    internal Esp32s3LcdControllerConfigurationMenu() : base("LCD Controller Configuration")
    {
        LcdPinConfiguration = this.Add(new Esp32s3LcdPinConfigurationMenu());

        if (Symbols.Esp32s3Lcd.Value)
        {
            LcdDisplayConfiguration = this.Add(new Esp32s3LcdDisplayConfigurationMenu());
        }

        Esp32s3LcdRegdebug = this.Config<bool>("ESP32S3_LCD_REGDEBUG")
            .Prompt("LCD Debug Registers")
            .Default(false);
    }
}

internal sealed class Esp32s3CameraDvpConfigurationMenu : Menu
{
    public Config<int> Esp32s3CamXclkPin { get; private set; } = null!;
    public Config<int> Esp32s3CamPclkPin { get; private set; } = null!;
    public Config<int> Esp32s3CamVsyncPin { get; private set; } = null!;
    public Config<int> Esp32s3CamHrefPin { get; private set; } = null!;
    public Config<int> Esp32s3CamD0Pin { get; private set; } = null!;
    public Config<int> Esp32s3CamD1Pin { get; private set; } = null!;
    public Config<int> Esp32s3CamD2Pin { get; private set; } = null!;
    public Config<int> Esp32s3CamD3Pin { get; private set; } = null!;
    public Config<int> Esp32s3CamD4Pin { get; private set; } = null!;
    public Config<int> Esp32s3CamD5Pin { get; private set; } = null!;
    public Config<int> Esp32s3CamD6Pin { get; private set; } = null!;
    public Config<int> Esp32s3CamD7Pin { get; private set; } = null!;

    internal Esp32s3CameraDvpConfigurationMenu() : base("Camera (DVP) Configuration")
    {
        Esp32s3CamXclkPin = this.Config<int>("ESP32S3_CAM_XCLK_PIN")
            .Prompt("CAM XCLK Output Pin")
            .Default(5);

        Esp32s3CamPclkPin = this.Config<int>("ESP32S3_CAM_PCLK_PIN")
            .Prompt("CAM PCLK Input Pin")
            .Default(7);

        Esp32s3CamVsyncPin = this.Config<int>("ESP32S3_CAM_VSYNC_PIN")
            .Prompt("CAM VSYNC Input Pin")
            .Default(3);

        Esp32s3CamHrefPin = this.Config<int>("ESP32S3_CAM_HREF_PIN")
            .Prompt("CAM HREF Input Pin")
            .Default(46);

        Esp32s3CamD0Pin = this.Config<int>("ESP32S3_CAM_D0_PIN")
            .Prompt("CAM Data Bit-0 Pin")
            .Default(16);

        Esp32s3CamD1Pin = this.Config<int>("ESP32S3_CAM_D1_PIN")
            .Prompt("CAM Data Bit-1 Pin")
            .Default(18);

        Esp32s3CamD2Pin = this.Config<int>("ESP32S3_CAM_D2_PIN")
            .Prompt("CAM Data Bit-2 Pin")
            .Default(8);

        Esp32s3CamD3Pin = this.Config<int>("ESP32S3_CAM_D3_PIN")
            .Prompt("CAM Data Bit-3 Pin")
            .Default(17);

        Esp32s3CamD4Pin = this.Config<int>("ESP32S3_CAM_D4_PIN")
            .Prompt("CAM Data Bit-4 Pin")
            .Default(15);

        Esp32s3CamD5Pin = this.Config<int>("ESP32S3_CAM_D5_PIN")
            .Prompt("CAM Data Bit-5 Pin")
            .Default(6);

        Esp32s3CamD6Pin = this.Config<int>("ESP32S3_CAM_D6_PIN")
            .Prompt("CAM Data Bit-6 Pin")
            .Default(4);

        Esp32s3CamD7Pin = this.Config<int>("ESP32S3_CAM_D7_PIN")
            .Prompt("CAM Data Bit-7 Pin")
            .Default(9);
    }
}

internal sealed class Esp32s3SdMmcConfigurationMenu : Menu
{
    public Config<bool> Esp32s3Sdmmc { get; private set; } = null!;
    public Config<bool> Esp32s3SdmmcDma { get; private set; } = null!;
    public Config<int> Esp32s3SdmmcCmd { get; private set; } = null!;
    public Config<int> Esp32s3SdmmcClk { get; private set; } = null!;
    public Config<int> Esp32s3SdmmcD0 { get; private set; } = null!;
    public Config<int> Esp32s3SdmmcD1 { get; private set; } = null!;
    public Config<int> Esp32s3SdmmcD2 { get; private set; } = null!;
    public Config<int> Esp32s3SdmmcD3 { get; private set; } = null!;

    internal Esp32s3SdMmcConfigurationMenu() : base("SD/MMC Configuration")
    {
        Esp32s3Sdmmc = this.Config<bool>("ESP32S3_SDMMC")
            .Prompt("SD/MMC driver")
            .Default(false);
        if (Symbols.Esp32s3Sdmmc.Value)
        {
            Symbols.ArchHaveSdio.Value = true;
            Symbols.Mmcsd.Value = true;
            Symbols.MmcsdSdio.Value = true;
            Symbols.SdioBlocksetup.Value = true;
            Symbols.SchedWorkqueue.Value = true;
            Symbols.SchedHpwork.Value = true;
            Symbols.Esp32s3SdmmcDma.Value = true;
        }

        if (Esp32s3Sdmmc.Value)
        {
            Esp32s3SdmmcDma = this.Config<bool>("ESP32S3_SDMMC_DMA")
                .Prompt("Support DMA for SD/MMC")
                .Default(true);
            if (Symbols.Esp32s3SdmmcDma.Value)
            {
                Symbols.SdioDma.Value = true;
            }
        }

        if (Esp32s3Sdmmc.Value)
        {
            Esp32s3SdmmcCmd = this.Config<int>("ESP32S3_SDMMC_CMD")
                .Prompt("CMD GPIO")
                .Default(41);
        }

        if (Esp32s3Sdmmc.Value)
        {
            Esp32s3SdmmcClk = this.Config<int>("ESP32S3_SDMMC_CLK")
                .Prompt("CLK GPIO")
                .Default(39);
        }

        if (Esp32s3Sdmmc.Value)
        {
            Esp32s3SdmmcD0 = this.Config<int>("ESP32S3_SDMMC_D0")
                .Prompt("D0 GPIO")
                .Default(40);
        }

        if (Esp32s3Sdmmc.Value)
        {
            if (!Symbols.SdioWidthD1Only.Value)
            {
                Esp32s3SdmmcD1 = this.Config<int>("ESP32S3_SDMMC_D1")
                    .Prompt("D1 GPIO")
                    .Default(16);
            }
        }

        if (Esp32s3Sdmmc.Value)
        {
            if (!Symbols.SdioWidthD1Only.Value)
            {
                Esp32s3SdmmcD2 = this.Config<int>("ESP32S3_SDMMC_D2")
                    .Prompt("D2 GPIO")
                    .Default(8);
            }
        }

        if (Esp32s3Sdmmc.Value)
        {
            if (!Symbols.SdioWidthD1Only.Value)
            {
                Esp32s3SdmmcD3 = this.Config<int>("ESP32S3_SDMMC_D3")
                    .Prompt("D3 GPIO")
                    .Default(42);
            }
        }
    }
}

internal sealed class Esp32s3BootloaderAndImageConfigurationMenu : Menu
{
    public enum TargetSlotForImageFlashing { Primary, Secondary }
    public Config<bool> EspressifSimpleBoot { get; private set; } = null!;
    public Config<bool> Esp32s3AppFormatMcuboot { get; private set; } = null!;
    public Config<bool> Esp32s3AppFormatLegacy { get; private set; } = null!;
    public Choice<TargetSlotForImageFlashing> SelectedTargetSlotForImageFlashing { get; private set; } = null!;
    public Config<string> Esp32s3McubootVersion { get; private set; } = null!;
    public Config<int> Esp32s3AppMcubootHeaderSize { get; private set; } = null!;
    public Config<Hex> Esp32s3PartitionTableOffsetDefault { get; private set; } = null!;
    public Config<bool> Esp32s3CustomPartitionTableOffset { get; private set; } = null!;
    public Config<Hex> Esp32s3PartitionTableOffset { get; private set; } = null!;
    public Config<Hex> Esp32s3PartitionTableOffset2 { get; private set; } = null!;
    public Config<Hex> Esp32s3KernelOffset { get; private set; } = null!;
    public Config<Hex> Esp32s3KernelImageSize { get; private set; } = null!;
    public Config<Hex> Esp32s3KernelRamSize { get; private set; } = null!;

    internal Esp32s3BootloaderAndImageConfigurationMenu() : base("Bootloader and Image Configuration")
    {
        if (!Symbols.Esp32s3AppFormatMcuboot.Value)
        {
            if (!Symbols.Esp32s3AppFormatLegacy.Value)
            {
                EspressifSimpleBoot = this.Config<bool>("ESPRESSIF_SIMPLE_BOOT")
                    .Default(true);
            }
        }

        if (!Symbols.McubootBootloader.Value)
        {
            Esp32s3AppFormatMcuboot = this.Config<bool>("ESP32S3_APP_FORMAT_MCUBOOT")
                .Prompt("Enable MCUboot-bootable format")
                .Default(false)
                .Help("Enables the Espressif port of MCUboot to be used as 2nd stage bootloader.");
            if (Symbols.Esp32s3AppFormatMcuboot.Value)
            {
                Symbols.EspressifBootloaderMcuboot.Value = true;
                Symbols.Esp32s3HaveOtaPartition.Value = true;
            }
        }

        Esp32s3AppFormatLegacy = this.Config<bool>("ESP32S3_APP_FORMAT_LEGACY")
            .Prompt("Enable legacy IDF bootloader format")
            .Default(true, when: static () => Symbols.BuildProtected.Value)
            .Help("This is the legacy application image format, as supported by the ESP-IDF\n2nd stage bootloader. Please note that this requires ESP-IDF toolchain\nto be built properly.");

        if (Symbols.Esp32s3HaveOtaPartition.Value)
        {
            SelectedTargetSlotForImageFlashing = this.Choice<TargetSlotForImageFlashing>(choice =>
            {
                choice.Prompt("Target slot for image flashing");
                choice.Default(TargetSlotForImageFlashing.Primary);
                choice.Help("Slot to which ESPTOOL will flash the generated binary image.");

                choice.Option(TargetSlotForImageFlashing.Primary, "ESP32S3_ESPTOOL_TARGET_PRIMARY", "Application image primary slot")
                    .Help("This assumes that the generated image is already pre-validated.\nThis is the recommended option for the initial stages of the\napplication firmware image development.");

                choice.Option(TargetSlotForImageFlashing.Secondary, "ESP32S3_ESPTOOL_TARGET_SECONDARY", "Application image secondary slot")
                    .Help("The application needs to confirm the generated image as valid,\notherwise the bootloader may consider it invalid and perform the\nrollback of the update after a reset.\nThis is the choice most suitable for the development and verification\nof a secure firmware update workflow.");
            });
        }

        if (Esp32s3AppFormatMcuboot.Value)
        {
            Esp32s3McubootVersion = this.Config<string>("ESP32S3_MCUBOOT_VERSION")
                .Prompt("MCUboot version")
                .Default("8a07053d42e592c85cb35b79c4de1b7749943387");
        }

        if (Esp32s3AppFormatMcuboot.Value)
        {
            Esp32s3AppMcubootHeaderSize = this.Config<int>("ESP32S3_APP_MCUBOOT_HEADER_SIZE")
                .Prompt("Application image header size (in bytes)")
                .Default(32);
        }

        if (Esp32s3AppFormatLegacy.Value)
        {
            Esp32s3PartitionTableOffsetDefault = this.Config<Hex>("ESP32S3_PARTITION_TABLE_OFFSET_DEFAULT")
                .Default(static () => RuleValue.From("0x8000"));
        }

        if (Esp32s3AppFormatLegacy.Value)
        {
            Esp32s3CustomPartitionTableOffset = this.Config<bool>("ESP32S3_CUSTOM_PARTITION_TABLE_OFFSET")
                .Prompt("Customize partition table offset")
                .Default(false)
                .Help("Enable to select the offset of the partition table in the flash.");
        }

        if (Esp32s3CustomPartitionTableOffset.Value)
        {
            if (Esp32s3AppFormatLegacy.Value)
            {
                Esp32s3PartitionTableOffset = this.Config<Hex>("ESP32S3_PARTITION_TABLE_OFFSET")
                    .Prompt("Partition Table offset")
                    .Default(static () => Symbols.Esp32s3PartitionTableOffsetDefault.Raw);
            }
        }

        if (!Esp32s3CustomPartitionTableOffset.Value)
        {
            if (Esp32s3AppFormatLegacy.Value)
            {
                Esp32s3PartitionTableOffset2 = this.Config<Hex>("ESP32S3_PARTITION_TABLE_OFFSET")
                    .Default(static () => Symbols.Esp32s3PartitionTableOffsetDefault.Raw);
            }
        }

        if (Esp32s3AppFormatLegacy.Value)
        {
            Esp32s3KernelOffset = this.Config<Hex>("ESP32S3_KERNEL_OFFSET")
                .Default(static () => RuleValue.From("0x10000"));
        }

        if (Symbols.BuildProtected.Value)
        {
            if (Esp32s3AppFormatLegacy.Value)
            {
                Esp32s3KernelImageSize = this.Config<Hex>("ESP32S3_KERNEL_IMAGE_SIZE")
                    .Prompt("Kernel Image Size")
                    .Default(static () => RuleValue.From("0x100000"))
                    .Help("Max size of the kernel image. This parameter is used to 1) write to\nthe SPI flash, 2) calculate the offset for the user image and 3) set\nthe KIROM, KDROM, UIROM and UDROM parameters in the linker. Please\ncheck boards/xtensa/esp32s3/common/scripts/protected_memory.ld for\nmore information.");
            }

            if (Esp32s3AppFormatLegacy.Value)
            {
                Esp32s3KernelRamSize = this.Config<Hex>("ESP32S3_KERNEL_RAM_SIZE")
                    .Prompt("Kernel Allocated RAM")
                    .Default(static () => RuleValue.From("0x30000"))
                    .Range(static () => RuleValue.From("0x10000"), static () => RuleValue.From("0x54700"))
                    .Help("Selects the amount of RAM available to the kernel from the total\navailable amount (337,75KiB). The rest of the memory will be\nallocated to the user space. Respectively, this config will set the\nKDRAM and UDRAM parameters of the linker. Please check\nboards/xtensa/esp32s3/common/scripts/protected_memory.ld for more\ninformation.");
            }
        }
    }
}

internal sealed class Esp32s3AesAccelerateMenu : Menu
{
    public Config<bool> Esp32s3AesAcceleratorTest { get; private set; } = null!;

    internal Esp32s3AesAccelerateMenu() : base("AES accelerate")
    {
        Esp32s3AesAcceleratorTest = this.Config<bool>("ESP32S3_AES_ACCELERATOR_TEST")
            .Prompt("AES driver test")
            .Default(false);
    }
}

internal sealed class Esp32s3McpwmMotorConfigurationMenu : Menu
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

    internal Esp32s3McpwmMotorConfigurationMenu() : base("MCPWM Motor Configuration")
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

internal sealed class Esp32s3Adc1ChannelSelectionMenu : Menu
{
    public Config<bool> EspressifAdc1Ch0 { get; private set; } = null!;
    public Config<bool> EspressifAdc1Ch1 { get; private set; } = null!;
    public Config<bool> EspressifAdc1Ch2 { get; private set; } = null!;
    public Config<bool> EspressifAdc1Ch3 { get; private set; } = null!;
    public Config<bool> EspressifAdc1Ch4 { get; private set; } = null!;
    public Config<bool> EspressifAdc1Ch5 { get; private set; } = null!;
    public Config<bool> EspressifAdc1Ch6 { get; private set; } = null!;
    public Config<bool> EspressifAdc1Ch7 { get; private set; } = null!;
    public Config<bool> EspressifAdc1Ch8 { get; private set; } = null!;
    public Config<bool> EspressifAdc1Ch9 { get; private set; } = null!;

    internal Esp32s3Adc1ChannelSelectionMenu() : base("ADC 1 Channel Selection")
    {
        EspressifAdc1Ch0 = this.Config<bool>("ESPRESSIF_ADC_1_CH0")
            .Prompt("Channel 0")
            .Default(true);

        EspressifAdc1Ch1 = this.Config<bool>("ESPRESSIF_ADC_1_CH1")
            .Prompt("Channel 1")
            .Default(true);

        EspressifAdc1Ch2 = this.Config<bool>("ESPRESSIF_ADC_1_CH2")
            .Prompt("Channel 2")
            .Default(true);

        EspressifAdc1Ch3 = this.Config<bool>("ESPRESSIF_ADC_1_CH3")
            .Prompt("Channel 3")
            .Default(true);

        EspressifAdc1Ch4 = this.Config<bool>("ESPRESSIF_ADC_1_CH4")
            .Prompt("Channel 4")
            .Default(false);

        EspressifAdc1Ch5 = this.Config<bool>("ESPRESSIF_ADC_1_CH5")
            .Prompt("Channel 5")
            .Default(false);

        EspressifAdc1Ch6 = this.Config<bool>("ESPRESSIF_ADC_1_CH6")
            .Prompt("Channel 6")
            .Default(false);

        EspressifAdc1Ch7 = this.Config<bool>("ESPRESSIF_ADC_1_CH7")
            .Prompt("Channel 7")
            .Default(false);

        EspressifAdc1Ch8 = this.Config<bool>("ESPRESSIF_ADC_1_CH8")
            .Prompt("Channel 8")
            .Default(false);

        EspressifAdc1Ch9 = this.Config<bool>("ESPRESSIF_ADC_1_CH9")
            .Prompt("Channel 9")
            .Default(false);
    }
}

internal sealed class Esp32s3Adc2ChannelSelectionMenu : Menu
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

    internal Esp32s3Adc2ChannelSelectionMenu() : base("ADC 2 Channel Selection")
    {
        EspressifAdc2Ch0 = this.Config<bool>("ESPRESSIF_ADC_2_CH0")
            .Prompt("Channel 0")
            .Default(true);

        EspressifAdc2Ch1 = this.Config<bool>("ESPRESSIF_ADC_2_CH1")
            .Prompt("Channel 1")
            .Default(true);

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

internal sealed class Esp32s3LcdPinConfigurationMenu : Menu
{
    public Config<int> Esp32s3LcdPclkPin { get; private set; } = null!;
    public Config<int> Esp32s3LcdVsyncPin { get; private set; } = null!;
    public Config<int> Esp32s3LcdHsyncPin { get; private set; } = null!;
    public Config<int> Esp32s3LcdHePin { get; private set; } = null!;
    public Config<int> Esp32s3LcdData0Pin { get; private set; } = null!;
    public Config<int> Esp32s3LcdData1Pin { get; private set; } = null!;
    public Config<int> Esp32s3LcdData2Pin { get; private set; } = null!;
    public Config<int> Esp32s3LcdData3Pin { get; private set; } = null!;
    public Config<int> Esp32s3LcdData4Pin { get; private set; } = null!;
    public Config<int> Esp32s3LcdData5Pin { get; private set; } = null!;
    public Config<int> Esp32s3LcdData6Pin { get; private set; } = null!;
    public Config<int> Esp32s3LcdData7Pin { get; private set; } = null!;
    public Config<int> Esp32s3LcdData8Pin { get; private set; } = null!;
    public Config<int> Esp32s3LcdData9Pin { get; private set; } = null!;
    public Config<int> Esp32s3LcdData10Pin { get; private set; } = null!;
    public Config<int> Esp32s3LcdData11Pin { get; private set; } = null!;
    public Config<int> Esp32s3LcdData12Pin { get; private set; } = null!;
    public Config<int> Esp32s3LcdData13Pin { get; private set; } = null!;
    public Config<int> Esp32s3LcdData14Pin { get; private set; } = null!;
    public Config<int> Esp32s3LcdData15Pin { get; private set; } = null!;

    internal Esp32s3LcdPinConfigurationMenu() : base("LCD Pin Configuration")
    {
        Esp32s3LcdPclkPin = this.Config<int>("ESP32S3_LCD_PCLK_PIN")
            .Prompt("LCD Pixel Clock Signal Pin")
            .Default(9);

        Esp32s3LcdVsyncPin = this.Config<int>("ESP32S3_LCD_VSYNC_PIN")
            .Prompt("LCD Vertical Synchronization Pin")
            .Default(3);

        Esp32s3LcdHsyncPin = this.Config<int>("ESP32S3_LCD_HSYNC_PIN")
            .Prompt("LCD Horizontal Synchronization Pin")
            .Default(46);

        Esp32s3LcdHePin = this.Config<int>("ESP32S3_LCD_HE_PIN")
            .Prompt("LCD Horizontal Enable Pin")
            .Default(17);

        Esp32s3LcdData0Pin = this.Config<int>("ESP32S3_LCD_DATA0_PIN")
            .Prompt("LCD Parallel Output Data Bit-0 Pin")
            .Default(10);

        Esp32s3LcdData1Pin = this.Config<int>("ESP32S3_LCD_DATA1_PIN")
            .Prompt("LCD Parallel Output Data Bit-1 Pin")
            .Default(11);

        Esp32s3LcdData2Pin = this.Config<int>("ESP32S3_LCD_DATA2_PIN")
            .Prompt("LCD Parallel Output Data Bit-2 Pin")
            .Default(12);

        Esp32s3LcdData3Pin = this.Config<int>("ESP32S3_LCD_DATA3_PIN")
            .Prompt("LCD Parallel Output Data Bit-3 Pin")
            .Default(13);

        Esp32s3LcdData4Pin = this.Config<int>("ESP32S3_LCD_DATA4_PIN")
            .Prompt("LCD Parallel Output Data Bit-4 Pin")
            .Default(14);

        Esp32s3LcdData5Pin = this.Config<int>("ESP32S3_LCD_DATA5_PIN")
            .Prompt("LCD Parallel Output Data Bit-5 Pin")
            .Default(21);

        Esp32s3LcdData6Pin = this.Config<int>("ESP32S3_LCD_DATA6_PIN")
            .Prompt("LCD Parallel Output Data Bit-6 Pin")
            .Default(47, when: static () => !Symbols.Esp32s3LcdEvBoardV15.Value)
            .Default(8, when: static () => Symbols.Esp32s3LcdEvBoardV15.Value);

        Esp32s3LcdData7Pin = this.Config<int>("ESP32S3_LCD_DATA7_PIN")
            .Prompt("LCD Parallel Output Data Bit-7 Pin")
            .Default(48, when: static () => !Symbols.Esp32s3LcdEvBoardV15.Value)
            .Default(18, when: static () => Symbols.Esp32s3LcdEvBoardV15.Value);

        Esp32s3LcdData8Pin = this.Config<int>("ESP32S3_LCD_DATA8_PIN")
            .Prompt("LCD Parallel Output Data Bit-8 Pin")
            .Default(45);

        Esp32s3LcdData9Pin = this.Config<int>("ESP32S3_LCD_DATA9_PIN")
            .Prompt("LCD Parallel Output Data Bit-9 Pin")
            .Default(38);

        Esp32s3LcdData10Pin = this.Config<int>("ESP32S3_LCD_DATA10_PIN")
            .Prompt("LCD Parallel Output Data Bit-10 Pin")
            .Default(39);

        Esp32s3LcdData11Pin = this.Config<int>("ESP32S3_LCD_DATA11_PIN")
            .Prompt("LCD Parallel Output Data Bit-11 Pin")
            .Default(40);

        Esp32s3LcdData12Pin = this.Config<int>("ESP32S3_LCD_DATA12_PIN")
            .Prompt("LCD Parallel Output Data Bit-12 Pin")
            .Default(41);

        Esp32s3LcdData13Pin = this.Config<int>("ESP32S3_LCD_DATA13_PIN")
            .Prompt("LCD Parallel Output Data Bit-13 Pin")
            .Default(42);

        Esp32s3LcdData14Pin = this.Config<int>("ESP32S3_LCD_DATA14_PIN")
            .Prompt("LCD Parallel Output Data Bit-14 Pin")
            .Default(2);

        Esp32s3LcdData15Pin = this.Config<int>("ESP32S3_LCD_DATA15_PIN")
            .Prompt("LCD Parallel Output Data Bit-15 Pin")
            .Default(1);
    }
}

internal sealed class Esp32s3LcdDisplayConfigurationMenu : Menu
{
    public enum LcdDataWidth { Value16bit }
    public Config<int> Esp32s3LcdVres { get; private set; } = null!;
    public Config<int> Esp32s3LcdHres { get; private set; } = null!;
    public Config<int> Esp32s3LcdClockMhz { get; private set; } = null!;
    public Config<int> Esp32s3LcdVfrontporch { get; private set; } = null!;
    public Config<int> Esp32s3LcdVbackporch { get; private set; } = null!;
    public Config<int> Esp32s3LcdVpulsewidth { get; private set; } = null!;
    public Config<int> Esp32s3LcdHfrontporch { get; private set; } = null!;
    public Config<int> Esp32s3LcdHbackporch { get; private set; } = null!;
    public Config<int> Esp32s3LcdHpulsewidth { get; private set; } = null!;
    public Config<int> Esp32s3LcdBufferLayers { get; private set; } = null!;
    public Config<bool> Esp32s3LcdDoubleBuffered { get; private set; } = null!;
    public Choice<LcdDataWidth> SelectedLcdDataWidth { get; private set; } = null!;

    internal Esp32s3LcdDisplayConfigurationMenu() : base("LCD Display Configuration")
    {
        Esp32s3LcdVres = this.Config<int>("ESP32S3_LCD_VRES")
            .Prompt("LCD Vertical Resolution")
            .Default(480);

        Esp32s3LcdHres = this.Config<int>("ESP32S3_LCD_HRES")
            .Prompt("LCD Horizontal Resolution")
            .Default(480);

        Esp32s3LcdClockMhz = this.Config<int>("ESP32S3_LCD_CLOCK_MHZ")
            .Prompt("LCD Pixel Clock Frequency in MHz")
            .Default(2);

        Esp32s3LcdVfrontporch = this.Config<int>("ESP32S3_LCD_VFRONTPORCH")
            .Prompt("LCD Vertical Front Porch")
            .Default(40);

        Esp32s3LcdVbackporch = this.Config<int>("ESP32S3_LCD_VBACKPORCH")
            .Prompt("LCD Vertical Back Porch")
            .Default(20);

        Esp32s3LcdVpulsewidth = this.Config<int>("ESP32S3_LCD_VPULSEWIDTH")
            .Prompt("LCD Vertical Pulse Width")
            .Default(13);

        Esp32s3LcdHfrontporch = this.Config<int>("ESP32S3_LCD_HFRONTPORCH")
            .Prompt("LCD Horizontal Front Porch")
            .Default(40);

        Esp32s3LcdHbackporch = this.Config<int>("ESP32S3_LCD_HBACKPORCH")
            .Prompt("LCD Horizontal Back Porch")
            .Default(20);

        Esp32s3LcdHpulsewidth = this.Config<int>("ESP32S3_LCD_HPULSEWIDTH")
            .Prompt("LCD Horizontal Pulse Width")
            .Default(15);

        Esp32s3LcdBufferLayers = this.Config<int>("ESP32S3_LCD_BUFFER_LAYERS")
            .Prompt("LCD Buffer Layer Number")
            .Default(1);

        Esp32s3LcdDoubleBuffered = this.Config<bool>("ESP32S3_LCD_DOUBLE_BUFFERED")
            .Prompt("LCD Double Buffered")
            .Default(true)
            .Help("Double the framebuffer size per layer.\nTwice as much memory will be allocated.");

        SelectedLcdDataWidth = this.Choice<LcdDataWidth>(choice =>
        {
            choice.Prompt("LCD Data Width");
            choice.Default(LcdDataWidth.Value16bit);

            choice.Option(LcdDataWidth.Value16bit, "ESP32S3_LCD_DATA_16BIT", "16-bit");
        });
    }
}
