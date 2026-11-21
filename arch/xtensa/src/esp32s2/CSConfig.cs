using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Arch.Xtensa.Src.Esp32s2;

internal sealed class Esp32s2Menu : Menu
{
    public enum Esp32S2ChipSelection { Esp32s2wrover }
    public enum Esp32s2DefaultCpuFreq { Value80, Value160, Value240 }
    public Choice<Esp32S2ChipSelection> SelectedEsp32S2ChipSelection { get; private set; } = null!;
    public Config<string> EspressifChipSeries { get; private set; } = null!;
    public Choice<Esp32s2DefaultCpuFreq> SelectedEsp32s2DefaultCpuFreq { get; private set; } = null!;
    public Config<int> Esp32s2DefaultCpuFreqMhz { get; private set; } = null!;
    public Config<int> EspressifNumCpus { get; private set; } = null!;
    public Esp32s2CacheConfigurationMenu CacheConfiguration { get; private set; } = null!;
    public Config<bool> Esp32s2Flash2m { get; private set; } = null!;
    public Config<bool> Esp32s2Flash4m { get; private set; } = null!;
    public Config<bool> Esp32s2Flash8m { get; private set; } = null!;
    public Config<bool> Esp32s2Flash16m { get; private set; } = null!;
    public Config<bool> Esp32s2Psram2m { get; private set; } = null!;
    public Config<bool> Esp32s2EsptoolpyNoStub { get; private set; } = null!;
    public Config<bool> Esp32s2FlashDetect { get; private set; } = null!;
    public Config<bool> Esp32s2RunIram { get; private set; } = null!;
    public Esp32s2Esp32S2PeripheralSelectionMenu Esp32S2PeripheralSelection { get; private set; } = null!;
    public Esp32s2MemoryConfigurationMenu MemoryConfiguration { get; private set; } = null!;
    public Config<bool> Esp32s2GpioIrq { get; private set; } = null!;
    public Config<bool> Esp32s2RtcioIrq { get; private set; } = null!;
    public Esp32s2SpiConfigurationMenu SpiConfiguration { get; private set; } = null!;
    public Esp32s2UartConfigurationMenu UartConfiguration { get; private set; } = null!;
    public Esp32s2I2cConfigurationMenu I2cConfiguration { get; private set; } = null!;
    public Esp32s2TwaiDriverOptionsMenu TwaiDriverOptions { get; private set; } = null!;
    public Esp32s2SpiRamConfigurationMenu SpiRamConfiguration { get; private set; } = null!;
    public Esp32s2RtcConfigurationMenu RtcConfiguration { get; private set; } = null!;
    public Esp32s2RealTimeTimerConfigurationMenu RealTimeTimerConfiguration { get; private set; } = null!;
    public Esp32s2TimerCounterConfigurationMenu TimerCounterConfiguration { get; private set; } = null!;
    public Esp32s2LedcConfigurationMenu LedcConfiguration { get; private set; } = null!;
    public Esp32s2AdcConfigurationMenu AdcConfiguration { get; private set; } = null!;
    public Esp32s2BootloaderAndImageConfigurationMenu BootloaderAndImageConfiguration { get; private set; } = null!;

    internal Esp32s2Menu()
    {
        if (Symbols.ArchChipEsp32s2.Value)
        {
            this.Comment("ESP32-S2 Configuration Options");

            SelectedEsp32S2ChipSelection = this.Choice<Esp32S2ChipSelection>(choice =>
            {
                choice.Prompt("ESP32-S2 Chip Selection");
                choice.Default(Esp32S2ChipSelection.Esp32s2wrover);

                choice.Option(Esp32S2ChipSelection.Esp32s2wrover, "ARCH_CHIP_ESP32S2WROVER", "ESP32-S2-WROVER")
                    .Help("Generic module with an embedded ESP32-S2");
                if (choice.Is(Esp32S2ChipSelection.Esp32s2wrover))
                {
                    Symbols.Esp32s2Flash4M.Value = true;
                    Symbols.Esp32s2Psram2M.Value = true;
                    Symbols.ArchHaveI2creset.Value = true;
                }
            });

            EspressifChipSeries = this.Config<string>("ESPRESSIF_CHIP_SERIES")
                .Default("esp32s2");

            SelectedEsp32s2DefaultCpuFreq = this.Choice<Esp32s2DefaultCpuFreq>("ESP32S2_DEFAULT_CPU_FREQ", choice =>
            {
                choice.Prompt("CPU Frequency");
                choice.Default(Esp32s2DefaultCpuFreq.Value240);
                choice.Help("CPU frequency to be set on application startup.");

                choice.Option(Esp32s2DefaultCpuFreq.Value80, "ESP32S2_DEFAULT_CPU_FREQ_80", "80 MHz");

                choice.Option(Esp32s2DefaultCpuFreq.Value160, "ESP32S2_DEFAULT_CPU_FREQ_160", "160 MHz");

                choice.Option(Esp32s2DefaultCpuFreq.Value240, "ESP32S2_DEFAULT_CPU_FREQ_240", "240 MHz");
            });

            Esp32s2DefaultCpuFreqMhz = this.Config<int>("ESP32S2_DEFAULT_CPU_FREQ_MHZ")
                .Default(80, when: () => SelectedEsp32s2DefaultCpuFreq.Is(Esp32s2DefaultCpuFreq.Value80))
                .Default(160, when: () => SelectedEsp32s2DefaultCpuFreq.Is(Esp32s2DefaultCpuFreq.Value160))
                .Default(240, when: () => SelectedEsp32s2DefaultCpuFreq.Is(Esp32s2DefaultCpuFreq.Value240));

            EspressifNumCpus = this.Config<int>("ESPRESSIF_NUM_CPUS")
                .Default(1);

            CacheConfiguration = this.Add(new Esp32s2CacheConfigurationMenu());

            Esp32s2Flash2m = this.Config<bool>("ESP32S2_FLASH_2M")
                .Default(false);

            Esp32s2Flash4m = this.Config<bool>("ESP32S2_FLASH_4M")
                .Default(false);

            Esp32s2Flash8m = this.Config<bool>("ESP32S2_FLASH_8M")
                .Default(false);

            Esp32s2Flash16m = this.Config<bool>("ESP32S2_FLASH_16M")
                .Default(false);

            Esp32s2Psram2m = this.Config<bool>("ESP32S2_PSRAM_2M")
                .Default(false);

            Esp32s2EsptoolpyNoStub = this.Config<bool>("ESP32S2_ESPTOOLPY_NO_STUB")
                .Prompt("Disable download stub")
                .Default(false)
                .Help("The flasher tool sends a precompiled download stub first by default.\nThat stub allows things like compressed downloads and more.\nUsually you should not need to disable that feature.\nIt is only required to be disabled in certain scenarios when either\nSecure Boot V2 or Flash Encryption is enabled.");

            Esp32s2FlashDetect = this.Config<bool>("ESP32S2_FLASH_DETECT")
                .Prompt("Auto-detect FLASH size")
                .Default(true)
                .Help("Auto detect flash size when flashing.");

            Esp32s2RunIram = this.Config<bool>("ESP32S2_RUN_IRAM")
                .Prompt("Run from IRAM")
                .Default(false)
                .Help("This loads all of NuttX inside IRAM. Used to test somewhat small\nimages that can fit entirely in IRAM.");

            Esp32S2PeripheralSelection = this.Add(new Esp32s2Esp32S2PeripheralSelectionMenu());

            MemoryConfiguration = this.Add(new Esp32s2MemoryConfigurationMenu());

            Esp32s2GpioIrq = this.Config<bool>("ESP32S2_GPIO_IRQ")
                .Prompt("GPIO pin interrupts")
                .Help("This is a deprecated configuration symbol. Its kept for retrocompatibility only.\nUse \"CONFIG_ESPRESSIF_GPIO_IRQ\" instead.");
            if (Symbols.Esp32s2GpioIrq.Value)
            {
                Symbols.EspressifGpioIrq.Value = true;
            }

            Esp32s2RtcioIrq = this.Config<bool>("ESP32S2_RTCIO_IRQ")
                .Prompt("RTC IO interrupts")
                .Default(false)
                .Help("Enable support for RTC peripherals interruptions.");

            if (Symbols.Esp32s2Spi.Value)
            {
                SpiConfiguration = this.Add(new Esp32s2SpiConfigurationMenu());
            }

            if (Symbols.Esp32s2Uart.Value)
            {
                UartConfiguration = this.Add(new Esp32s2UartConfigurationMenu());
            }

            if (Symbols.Esp32s2I2c.Value)
            {
                I2cConfiguration = this.Add(new Esp32s2I2cConfigurationMenu());
            }

            if (Symbols.Esp32s2Twai.Value)
            {
                TwaiDriverOptions = this.Add(new Esp32s2TwaiDriverOptionsMenu());
            }

            if (Symbols.Esp32s2Spiram.Value)
            {
                SpiRamConfiguration = this.Add(new Esp32s2SpiRamConfigurationMenu());
            }

            if (Symbols.Esp32s2Rtc.Value)
            {
                RtcConfiguration = this.Add(new Esp32s2RtcConfigurationMenu());
            }

            if (Symbols.Esp32s2RtTimer.Value)
            {
                RealTimeTimerConfiguration = this.Add(new Esp32s2RealTimeTimerConfigurationMenu());
            }

            if (Symbols.Esp32s2Timer.Value)
            {
                TimerCounterConfiguration = this.Add(new Esp32s2TimerCounterConfigurationMenu());
            }

            if (Symbols.Esp32s2Ledc.Value)
            {
                LedcConfiguration = this.Add(new Esp32s2LedcConfigurationMenu());
            }

            if (Symbols.EspressifAdc.Value)
            {
                AdcConfiguration = this.Add(new Esp32s2AdcConfigurationMenu());
            }

            BootloaderAndImageConfiguration = this.Add(new Esp32s2BootloaderAndImageConfigurationMenu());
        }
    }
}

internal sealed class Esp32s2CacheConfigurationMenu : Menu
{
    public enum Esp32s2InstructionCacheSize { Value8kb, Value16kb }
    public enum Esp32s2InstructionCacheLineSize { Value16b, Value32b }
    public enum Esp32s2DataCacheSize { Value0kb, Value8kb, Value16kb }
    public enum Esp32s2DataCacheLineSize { Value16b, Value32b }
    public Choice<Esp32s2InstructionCacheSize> SelectedEsp32s2InstructionCacheSize { get; private set; } = null!;
    public Config<Hex> Esp32s2InstructionCacheSize2 { get; private set; } = null!;
    public Choice<Esp32s2InstructionCacheLineSize> SelectedEsp32s2InstructionCacheLineSize { get; private set; } = null!;
    public Config<int> Esp32s2InstructionCacheLineSize2 { get; private set; } = null!;
    public Choice<Esp32s2DataCacheSize> SelectedEsp32s2DataCacheSize { get; private set; } = null!;
    public Config<Hex> Esp32s2DataCacheSize2 { get; private set; } = null!;
    public Choice<Esp32s2DataCacheLineSize> SelectedEsp32s2DataCacheLineSize { get; private set; } = null!;
    public Config<int> Esp32s2DataCacheLineSize2 { get; private set; } = null!;

    internal Esp32s2CacheConfigurationMenu() : base("Cache Configuration")
    {
        SelectedEsp32s2InstructionCacheSize = this.Choice<Esp32s2InstructionCacheSize>("ESP32S2_INSTRUCTION_CACHE_SIZE", choice =>
        {
            choice.Prompt("Instruction cache size");
            choice.Default(Esp32s2InstructionCacheSize.Value8kb);
            choice.Help("Instruction cache size to be set on application startup.\nIf you use 8KB instruction cache rather than 16KB instruction cache,\nthen the other 8KB will be managed by heap allocator.");

            choice.Option(Esp32s2InstructionCacheSize.Value8kb, "ESP32S2_INSTRUCTION_CACHE_8KB", "8KB")
                .Help("Use 8KB of SRAM as Instruction Cache");

            choice.Option(Esp32s2InstructionCacheSize.Value16kb, "ESP32S2_INSTRUCTION_CACHE_16KB", "16KB")
                .Help("Use 16KB of SRAM as Instruction Cache");
        });

        Esp32s2InstructionCacheSize2 = this.Config<Hex>("ESP32S2_INSTRUCTION_CACHE_SIZE")
            .Default(static () => RuleValue.From("0x2000"), when: () => SelectedEsp32s2InstructionCacheSize.Is(Esp32s2InstructionCacheSize.Value8kb))
            .Default(static () => RuleValue.From("0x4000"), when: () => SelectedEsp32s2InstructionCacheSize.Is(Esp32s2InstructionCacheSize.Value16kb));

        SelectedEsp32s2InstructionCacheLineSize = this.Choice<Esp32s2InstructionCacheLineSize>("ESP32S2_INSTRUCTION_CACHE_LINE_SIZE", choice =>
        {
            choice.Prompt("Instruction cache line size");
            choice.Default(Esp32s2InstructionCacheLineSize.Value32b);
            choice.Help("Instruction cache line size to be set on application startup.");

            if (SelectedEsp32s2InstructionCacheSize.Is(Esp32s2InstructionCacheSize.Value16kb))
            {
                choice.Option(Esp32s2InstructionCacheLineSize.Value16b, "ESP32S2_INSTRUCTION_CACHE_LINE_16B", "16 Bytes");
            }

            choice.Option(Esp32s2InstructionCacheLineSize.Value32b, "ESP32S2_INSTRUCTION_CACHE_LINE_32B", "32 Bytes");
        });

        Esp32s2InstructionCacheLineSize2 = this.Config<int>("ESP32S2_INSTRUCTION_CACHE_LINE_SIZE")
            .Default(16, when: () => SelectedEsp32s2InstructionCacheLineSize.Is(Esp32s2InstructionCacheLineSize.Value16b))
            .Default(32, when: () => SelectedEsp32s2InstructionCacheLineSize.Is(Esp32s2InstructionCacheLineSize.Value32b));

        SelectedEsp32s2DataCacheSize = this.Choice<Esp32s2DataCacheSize>("ESP32S2_DATA_CACHE_SIZE", choice =>
        {
            choice.Prompt("Data cache size");
            choice.Default(Esp32s2DataCacheSize.Value0kb, when: static () => !Symbols.Esp32s2Spiram.Value);
            choice.Default(Esp32s2DataCacheSize.Value8kb, when: static () => Symbols.Esp32s2Spiram.Value);
            choice.Help("Data cache size to be set on application startup.\nIf you use 0KB data cache, the other 16KB will be added to the heap.\nIf you use 8KB data cache rather than 16KB data cache, the other 8KB\nwill be added to the heap.");

            if (!Symbols.Esp32s2Spiram.Value)
            {
                choice.Option(Esp32s2DataCacheSize.Value0kb, "ESP32S2_DATA_CACHE_0KB", "No DATA CACHE")
                    .Help("Disable Data Cache");
            }

            choice.Option(Esp32s2DataCacheSize.Value8kb, "ESP32S2_DATA_CACHE_8KB", "8KB")
                .Help("Use 8KB of SRAM as Data Cache");

            choice.Option(Esp32s2DataCacheSize.Value16kb, "ESP32S2_DATA_CACHE_16KB", "16KB")
                .Help("Use 16KB of SRAM as Data Cache");
        });

        Esp32s2DataCacheSize2 = this.Config<Hex>("ESP32S2_DATA_CACHE_SIZE")
            .Default(static () => RuleValue.From("0x0"), when: () => SelectedEsp32s2DataCacheSize.Is(Esp32s2DataCacheSize.Value0kb))
            .Default(static () => RuleValue.From("0x2000"), when: () => SelectedEsp32s2DataCacheSize.Is(Esp32s2DataCacheSize.Value8kb))
            .Default(static () => RuleValue.From("0x4000"), when: () => SelectedEsp32s2DataCacheSize.Is(Esp32s2DataCacheSize.Value16kb));

        SelectedEsp32s2DataCacheLineSize = this.Choice<Esp32s2DataCacheLineSize>("ESP32S2_DATA_CACHE_LINE_SIZE", choice =>
        {
            choice.Prompt("Data cache line size");
            choice.Default(Esp32s2DataCacheLineSize.Value32b);
            choice.Help("Data cache line size to be set on application startup.");

            choice.Option(Esp32s2DataCacheLineSize.Value16b, "ESP32S2_DATA_CACHE_LINE_16B", "16 Bytes");

            choice.Option(Esp32s2DataCacheLineSize.Value32b, "ESP32S2_DATA_CACHE_LINE_32B", "32 Bytes");
        });

        Esp32s2DataCacheLineSize2 = this.Config<int>("ESP32S2_DATA_CACHE_LINE_SIZE")
            .Default(16, when: () => SelectedEsp32s2DataCacheLineSize.Is(Esp32s2DataCacheLineSize.Value16b))
            .Default(32, when: () => SelectedEsp32s2DataCacheLineSize.Is(Esp32s2DataCacheLineSize.Value32b));
    }
}

internal sealed class Esp32s2Esp32S2PeripheralSelectionMenu : Menu
{
    public enum I2sRole { Master, Slave }
    public enum BitWidth { Value8bit, Value16bit, Value24bit, Value32bit }
    public enum Esp32s2I2c0Mode { MasterMode, SlaveMode }
    public enum Esp32s2I2c1Mode { MasterMode, SlaveMode }
    public Config<bool> Esp32s2Uart { get; private set; } = null!;
    public Config<bool> Esp32s2I2c { get; private set; } = null!;
    public Config<bool> Esp32s2Spi { get; private set; } = null!;
    public Config<bool> Esp32s2Timer { get; private set; } = null!;
    public Config<bool> Esp32s2Wdt { get; private set; } = null!;
    public Config<bool> Esp32s2Rng { get; private set; } = null!;
    public Config<bool> Esp32s2I2s { get; private set; } = null!;
    public Config<bool> Esp32s2I2sRx { get; private set; } = null!;
    public Config<bool> Esp32s2I2sTx { get; private set; } = null!;
    public Choice<I2sRole> SelectedI2sRole { get; private set; } = null!;
    public Choice<BitWidth> SelectedBitWidth { get; private set; } = null!;
    public Config<int> Esp32s2I2sDataBitWidth { get; private set; } = null!;
    public Config<int> Esp32s2I2sSampleRate { get; private set; } = null!;
    public Config<int> Esp32s2I2sBclkpin { get; private set; } = null!;
    public Config<int> Esp32s2I2sWspin { get; private set; } = null!;
    public Config<int> Esp32s2I2sDinpin { get; private set; } = null!;
    public Config<int> Esp32s2I2sDoutpin { get; private set; } = null!;
    public Config<bool> Esp32s2I2sMclk { get; private set; } = null!;
    public Config<int> Esp32s2I2sMclkpin { get; private set; } = null!;
    public Config<int> I2sDmadescNum { get; private set; } = null!;
    public Config<bool> Esp32s2Spi2 { get; private set; } = null!;
    public Config<bool> Esp32s2Spi3 { get; private set; } = null!;
    public Config<bool> Esp32s2Spiram { get; private set; } = null!;
    public Config<bool> Esp32s2Efuse { get; private set; } = null!;
    public Config<bool> Esp32s2Timer0 { get; private set; } = null!;
    public Config<bool> Esp32s2Timer1 { get; private set; } = null!;
    public Config<bool> Esp32s2Timer2 { get; private set; } = null!;
    public Config<bool> Esp32s2Timer3 { get; private set; } = null!;
    public Config<bool> Esp32s2Mwdt0 { get; private set; } = null!;
    public Config<bool> Esp32s2Mwdt1 { get; private set; } = null!;
    public Config<bool> Esp32s2Rwdt { get; private set; } = null!;
    public Config<bool> Esp32s2Xtwdt { get; private set; } = null!;
    public Config<bool> Esp32s2XtwdtBackupClkEnable { get; private set; } = null!;
    public Config<bool> Esp32s2Rtc { get; private set; } = null!;
    public Config<bool> Esp32s2Uart0 { get; private set; } = null!;
    public Config<bool> Esp32s2Uart1 { get; private set; } = null!;
    public Config<bool> Esp32s2I2c0 { get; private set; } = null!;
    public Config<bool> Esp32s2I2c1 { get; private set; } = null!;
    public Config<bool> Esp32s2RtcI2c { get; private set; } = null!;
    public Config<bool> Esp32s2I2cPeriphMasterMode { get; private set; } = null!;
    public Config<bool> Esp32s2I2cPeriphSlaveMode { get; private set; } = null!;
    public Choice<Esp32s2I2c0Mode> SelectedEsp32s2I2c0Mode { get; private set; } = null!;
    public Choice<Esp32s2I2c1Mode> SelectedEsp32s2I2c1Mode { get; private set; } = null!;
    public Config<bool> Esp32s2Twai { get; private set; } = null!;
    public Config<bool> Esp32s2Ledc { get; private set; } = null!;
    public Config<bool> Esp32s2RtTimer { get; private set; } = null!;

    internal Esp32s2Esp32S2PeripheralSelectionMenu() : base("ESP32-S2 Peripheral Selection")
    {
        this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Arch.Xtensa.Src.Common.Espressif.EspressifMenu>();

        Esp32s2Uart = this.Config<bool>("ESP32S2_UART")
            .Default(false);

        Esp32s2I2c = this.Config<bool>("ESP32S2_I2C")
            .Default(false);

        Esp32s2Spi = this.Config<bool>("ESP32S2_SPI")
            .Default(false);

        Esp32s2Timer = this.Config<bool>("ESP32S2_TIMER")
            .Default(false);

        Esp32s2Wdt = this.Config<bool>("ESP32S2_WDT")
            .Default(false);

        Esp32s2Rng = this.Config<bool>("ESP32S2_RNG")
            .Prompt("Random Number Generator (RNG)")
            .Default(false)
            .Help("ESP32-S2 supports a RNG that passed on Dieharder test suite.");
        if (Symbols.Esp32s2Rng.Value)
        {
            Symbols.ArchHaveRng.Value = true;
        }

        Esp32s2I2s = this.Config<bool>("ESP32S2_I2S")
            .Prompt("I2S (legacy implementation: read help)")
            .Default(false)
            .Help("This is a deprecated configuration symbol. Its kept for retrocompatibility only.\nUse \"CONFIG_ESPRESSIF_I2S\" instead.");
        if (Symbols.Esp32s2I2s.Value)
        {
            Symbols.I2s.Value = true;
            Symbols.ArchDma.Value = true;
            Symbols.EspressifGpioIrq.Value = true;
            Symbols.EspressifI2s0.Value = true;
        }

        if (Esp32s2I2s.Value)
        {
            Esp32s2I2sRx = this.Config<bool>("ESP32S2_I2S_RX")
                .Prompt("Enable I2S receiver")
                .Default(true)
                .Help("Enable I2S receive logic");

            Esp32s2I2sTx = this.Config<bool>("ESP32S2_I2S_TX")
                .Prompt("Enable I2S transmitter")
                .Default(true)
                .Help("Enable I2S transmit logic");

            SelectedI2sRole = this.Choice<I2sRole>(choice =>
            {
                choice.Prompt("I2S role");
                choice.Default(I2sRole.Master);
                choice.Help("Selects the operation role of the I2S.");

                choice.Option(I2sRole.Master, "ESP32S2_I2S_ROLE_MASTER", "Master");

                choice.Option(I2sRole.Slave, "ESP32S2_I2S_ROLE_SLAVE", "Slave");
            });

            SelectedBitWidth = this.Choice<BitWidth>(choice =>
            {
                choice.Prompt("Bit width");
                choice.Help("Selects the valid data bits per sample.\nNote that this option may be overwritten by the audio\naccording to the bit width of the file being played");

                choice.Option(BitWidth.Value8bit, "ESP32S2_I2S_DATA_BIT_WIDTH_8BIT", "8 bits");

                choice.Option(BitWidth.Value16bit, "ESP32S2_I2S_DATA_BIT_WIDTH_16BIT", "16 bits");

                choice.Option(BitWidth.Value24bit, "ESP32S2_I2S_DATA_BIT_WIDTH_24BIT", "24 bits");

                choice.Option(BitWidth.Value32bit, "ESP32S2_I2S_DATA_BIT_WIDTH_32BIT", "32 bits");
            });

            Esp32s2I2sDataBitWidth = this.Config<int>("ESP32S2_I2S_DATA_BIT_WIDTH")
                .Default(8, when: () => SelectedBitWidth.Is(BitWidth.Value8bit))
                .Default(16, when: () => SelectedBitWidth.Is(BitWidth.Value16bit))
                .Default(24, when: () => SelectedBitWidth.Is(BitWidth.Value24bit))
                .Default(32, when: () => SelectedBitWidth.Is(BitWidth.Value32bit));

            Esp32s2I2sSampleRate = this.Config<int>("ESP32S2_I2S_SAMPLE_RATE")
                .Prompt("I2S sample rate")
                .Default(44100)
                .Range(static () => RuleValue.From("8000"), static () => RuleValue.From("48000"))
                .Help("Selects the sample rate.\nNote that this option may be overwritten by the audio\naccording to the bit width of the file being played");

            Esp32s2I2sBclkpin = this.Config<int>("ESP32S2_I2S_BCLKPIN")
                .Prompt("I2S BCLK pin")
                .Default(35)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("45"), when: () => SelectedI2sRole.Is(I2sRole.Master))
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("46"), when: () => SelectedI2sRole.Is(I2sRole.Slave));

            Esp32s2I2sWspin = this.Config<int>("ESP32S2_I2S_WSPIN")
                .Prompt("I2S WS pin")
                .Default(34)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("45"), when: () => SelectedI2sRole.Is(I2sRole.Master))
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("46"), when: () => SelectedI2sRole.Is(I2sRole.Slave));

            if (Esp32s2I2sRx.Value)
            {
                Esp32s2I2sDinpin = this.Config<int>("ESP32S2_I2S_DINPIN")
                    .Prompt("I2S DIN pin")
                    .Default(37)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("46"));
            }

            if (Esp32s2I2sTx.Value)
            {
                Esp32s2I2sDoutpin = this.Config<int>("ESP32S2_I2S_DOUTPIN")
                    .Prompt("I2S DOUT pin")
                    .Default(36)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("45"));
            }

            if (SelectedI2sRole.Is(I2sRole.Master))
            {
                Esp32s2I2sMclk = this.Config<bool>("ESP32S2_I2S_MCLK")
                    .Prompt("Enable I2S Master Clock")
                    .Default(false)
                    .Help("Enable I2S master clock");
            }

            if (Esp32s2I2sMclk.Value)
            {
                Esp32s2I2sMclkpin = this.Config<int>("ESP32S2_I2S_MCLKPIN")
                    .Prompt("I2S MCLK pin")
                    .Default(33)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("45"));
            }

            I2sDmadescNum = this.Config<int>("I2S_DMADESC_NUM")
                .Prompt("I2S DMA maximum number of descriptors")
                .Default(2)
                .Help("Configure the maximum number of out-link/in-link descriptors to\nbe chained for a I2S DMA transfer.");
        }

        Esp32s2Spi2 = this.Config<bool>("ESP32S2_SPI2")
            .Prompt("SPI 2")
            .Default(false);
        if (Symbols.Esp32s2Spi2.Value)
        {
            Symbols.Esp32s2Spi.Value = true;
            Symbols.Spi.Value = true;
            Symbols.EspressifSpiPeriph.Value = true;
        }

        Esp32s2Spi3 = this.Config<bool>("ESP32S2_SPI3")
            .Prompt("SPI 3")
            .Default(false);
        if (Symbols.Esp32s2Spi3.Value)
        {
            Symbols.Esp32s2Spi.Value = true;
            Symbols.Spi.Value = true;
            Symbols.EspressifSpiPeriph.Value = true;
        }

        Esp32s2Spiram = this.Config<bool>("ESP32S2_SPIRAM")
            .Prompt("SPI RAM Support")
            .Default(false);

        Esp32s2Efuse = this.Config<bool>("ESP32S2_EFUSE");
        if (Symbols.Esp32s2Efuse.Value)
        {
            Symbols.EspressifEfuse.Value = true;
        }

        Esp32s2Timer0 = this.Config<bool>("ESP32S2_TIMER0")
            .Prompt("64-bit Timer 0 (Group 0 Timer 0)")
            .Default(false)
            .Help("Enables Timer");
        if (Symbols.Esp32s2Timer0.Value)
        {
            Symbols.Esp32s2Timer.Value = true;
        }

        Esp32s2Timer1 = this.Config<bool>("ESP32S2_TIMER1")
            .Prompt("64-bit Timer 1 (Group 0 Timer 1)")
            .Default(false)
            .Help("Enables Timer");
        if (Symbols.Esp32s2Timer1.Value)
        {
            Symbols.Esp32s2Timer.Value = true;
        }

        Esp32s2Timer2 = this.Config<bool>("ESP32S2_TIMER2")
            .Prompt("64-bit Timer 2 (Group 1 Timer 0)")
            .Default(false)
            .Help("Enables Timer");
        if (Symbols.Esp32s2Timer2.Value)
        {
            Symbols.Esp32s2Timer.Value = true;
        }

        Esp32s2Timer3 = this.Config<bool>("ESP32S2_TIMER3")
            .Prompt("64-bit Timer 3 (Group 1 Timer 1)")
            .Default(false)
            .Help("Enables Timer");
        if (Symbols.Esp32s2Timer3.Value)
        {
            Symbols.Esp32s2Timer.Value = true;
        }

        Esp32s2Mwdt0 = this.Config<bool>("ESP32S2_MWDT0")
            .Prompt("Main System Watchdog Timer (Group 0)")
            .Default(false)
            .Help("Includes MWDT0. This watchdog timer is part of the Group 0\ntimer submodule.");
        if (Symbols.Esp32s2Mwdt0.Value)
        {
            Symbols.Esp32s2Wdt.Value = true;
        }

        Esp32s2Mwdt1 = this.Config<bool>("ESP32S2_MWDT1")
            .Prompt("Main System Watchdog Timer (Group 1)")
            .Default(false)
            .Help("Includes MWDT1. This watchdog timer is part of the Group 0\ntimer submodule.");
        if (Symbols.Esp32s2Mwdt1.Value)
        {
            Symbols.Esp32s2Wdt.Value = true;
        }

        Esp32s2Rwdt = this.Config<bool>("ESP32S2_RWDT")
            .Prompt("RTC Watchdog Timer")
            .Default(false)
            .Help("Includes RWDT. This watchdog timer is from the RTC module.\nWhen it is selected, if the developer sets it to reset on expiration\nit will reset Main System and the RTC module. If you don't want\nto have the RTC module reset, please, use the Timers' Module WDTs.\nThey will only reset Main System.");
        if (Symbols.Esp32s2Rwdt.Value)
        {
            Symbols.Esp32s2Wdt.Value = true;
            Symbols.Esp32s2RtcioIrq.Value = true;
        }

        if (Symbols.Esp32s2RtcClkExtOsc.Value || Symbols.Esp32s2RtcClkExtXtal.Value)
        {
            Esp32s2Xtwdt = this.Config<bool>("ESP32S2_XTWDT")
                .Prompt("XTAL32K Watchdog Timer")
                .Default(false)
                .Help("Includes XTWDT. This watchdog timer monitors the status of the\nexternal 32 kHz crystal oscillator (XTAL32K). When XTAL32K_CLK works\nas the clock source of RTC_SLOW_CLK and it stops oscillating, the\nXTAL32K watchdog timer first switches to BACKUP32K_CLK derived from\nRC_SLOW_CLK (if ESP32S2_XTWDT_BACKUP_CLK_ENABLE) and, then, generates\nan interrupt that could be captured by WDIOC_CAPTURE.");
            if (Symbols.Esp32s2Xtwdt.Value)
            {
                Symbols.Esp32s2Wdt.Value = true;
                Symbols.Esp32s2RtcioIrq.Value = true;
            }
        }

        if (Esp32s2Xtwdt.Value)
        {
            Esp32s2XtwdtBackupClkEnable = this.Config<bool>("ESP32S2_XTWDT_BACKUP_CLK_ENABLE")
                .Prompt("Automatically switch to BACKUP32K_CLK when timer expires")
                .Default(true)
                .Help("Enable this to automatically switch to BACKUP32K_CLK as the source of\nRTC_SLOW_CLK when the watchdog timer expires.");
        }

        Esp32s2Rtc = this.Config<bool>("ESP32S2_RTC")
            .Prompt("Real Time Clock (RTC)")
            .Default(true);

        Esp32s2Uart0 = this.Config<bool>("ESP32S2_UART0")
            .Prompt("UART 0")
            .Default(false);
        if (Symbols.Esp32s2Uart0.Value)
        {
            Symbols.Esp32s2Uart.Value = true;
            Symbols.Uart0Serialdriver.Value = true;
            Symbols.ArchHaveSerialTermios.Value = true;
        }

        Esp32s2Uart1 = this.Config<bool>("ESP32S2_UART1")
            .Prompt("UART 1")
            .Default(false);
        if (Symbols.Esp32s2Uart1.Value)
        {
            Symbols.Esp32s2Uart.Value = true;
            Symbols.Uart1Serialdriver.Value = true;
            Symbols.ArchHaveSerialTermios.Value = true;
        }

        Esp32s2I2c0 = this.Config<bool>("ESP32S2_I2C0")
            .Prompt("I2C 0")
            .Default(false);
        if (Symbols.Esp32s2I2c0.Value)
        {
            Symbols.Esp32s2I2c.Value = true;
            Symbols.I2c.Value = true;
        }

        Esp32s2I2c1 = this.Config<bool>("ESP32S2_I2C1")
            .Prompt("I2C 1")
            .Default(false);
        if (Symbols.Esp32s2I2c1.Value)
        {
            Symbols.Esp32s2I2c.Value = true;
            Symbols.I2c.Value = true;
        }

        Esp32s2RtcI2c = this.Config<bool>("ESP32S2_RTC_I2C")
            .Prompt("RTC I2C")
            .Default(false);
        if (Symbols.Esp32s2RtcI2c.Value)
        {
            Symbols.Esp32s2I2c.Value = true;
            Symbols.I2c.Value = true;
        }

        if (Symbols.Esp32s2I2c0MasterMode.Value || Symbols.Esp32s2I2c1MasterMode.Value || Esp32s2RtcI2c.Value)
        {
            Esp32s2I2cPeriphMasterMode = this.Config<bool>("ESP32S2_I2C_PERIPH_MASTER_MODE")
                .Default(true, when: () => Esp32s2RtcI2c.Value)
                .Default(false);
            if (Symbols.Esp32s2I2cPeriphMasterMode.Value)
            {
                Symbols.EspressifI2cPeriphMasterMode.Value = true;
            }
        }

        if (Symbols.Esp32s2I2c0SlaveMode.Value || Symbols.Esp32s2I2c1SlaveMode.Value)
        {
            Esp32s2I2cPeriphSlaveMode = this.Config<bool>("ESP32S2_I2C_PERIPH_SLAVE_MODE")
                .Default(false);
            if (Symbols.Esp32s2I2cPeriphSlaveMode.Value)
            {
                Symbols.EspressifI2cPeriphSlaveMode.Value = true;
                if (Symbols.Esp32s2I2c0SlaveMode.Value)
                {
                    Symbols.EspressifI2c0Slave.Value = true;
                }
                if (Symbols.Esp32s2I2c1SlaveMode.Value)
                {
                    Symbols.EspressifI2c1Slave.Value = true;
                }
            }
        }

        if (Esp32s2I2c0.Value)
        {
            SelectedEsp32s2I2c0Mode = this.Choice<Esp32s2I2c0Mode>("ESP32S2_I2C0_MODE", choice =>
            {
                choice.Prompt("I2C0 Mode");
                choice.Default(Esp32s2I2c0Mode.MasterMode);

                choice.Option(Esp32s2I2c0Mode.MasterMode, "ESP32S2_I2C0_MASTER_MODE", "I2C0 Master Mode");
                if (choice.Is(Esp32s2I2c0Mode.MasterMode))
                {
                    Symbols.Esp32s2I2cPeriphMasterMode.Value = true;
                }

                choice.Option(Esp32s2I2c0Mode.SlaveMode, "ESP32S2_I2C0_SLAVE_MODE", "I2C0 Slave Mode");
                if (choice.Is(Esp32s2I2c0Mode.SlaveMode))
                {
                    Symbols.I2cSlave.Value = true;
                    Symbols.I2cSlaveDriver.Value = true;
                    Symbols.Esp32s2I2cPeriphSlaveMode.Value = true;
                }
            });
        }

        if (Esp32s2I2c1.Value)
        {
            SelectedEsp32s2I2c1Mode = this.Choice<Esp32s2I2c1Mode>("ESP32S2_I2C1_MODE", choice =>
            {
                choice.Prompt("I2C1 Mode");
                choice.Default(Esp32s2I2c1Mode.MasterMode);

                choice.Option(Esp32s2I2c1Mode.MasterMode, "ESP32S2_I2C1_MASTER_MODE", "I2C1 Master Mode");
                if (choice.Is(Esp32s2I2c1Mode.MasterMode))
                {
                    Symbols.Esp32s2I2cPeriphMasterMode.Value = true;
                }

                choice.Option(Esp32s2I2c1Mode.SlaveMode, "ESP32S2_I2C1_SLAVE_MODE", "I2C1 Slave Mode");
                if (choice.Is(Esp32s2I2c1Mode.SlaveMode))
                {
                    Symbols.I2cSlave.Value = true;
                    Symbols.I2cSlaveDriver.Value = true;
                    Symbols.Esp32s2I2cPeriphSlaveMode.Value = true;
                }
            });
        }

        Esp32s2Twai = this.Config<bool>("ESP32S2_TWAI")
            .Prompt("TWAI (CAN)")
            .Default(false);
        if (Symbols.Esp32s2Twai.Value)
        {
            Symbols.Can.Value = true;
        }

        Esp32s2Ledc = this.Config<bool>("ESP32S2_LEDC")
            .Prompt("LEDC (PWM)")
            .Default(false)
            .Help("Enable support to PWM on ESP32S2 using LEDC peripheral.");
        if (Symbols.Esp32s2Ledc.Value)
        {
            Symbols.Pwm.Value = true;
            Symbols.EspressifLedc.Value = true;
        }

        Esp32s2RtTimer = this.Config<bool>("ESP32S2_RT_TIMER")
            .Prompt("Real-Time Timer")
            .Default(false)
            .Help("Deprecated: Use ESPRESSIF_HR_TIMER instead.");
        if (Symbols.Esp32s2RtTimer.Value)
        {
            Symbols.EspressifHrTimer.Value = true;
        }
    }
}

internal sealed class Esp32s2MemoryConfigurationMenu : Menu
{
    public Config<int> Esp32s2TracememReserveDram { get; private set; } = null!;
    public Config<int> Esp32s2UlpCoprocReserveMem { get; private set; } = null!;
    public Config<bool> Esp32s2RtcHeap { get; private set; } = null!;

    internal Esp32s2MemoryConfigurationMenu() : base("Memory Configuration")
    {
        Esp32s2TracememReserveDram = this.Config<int>("ESP32S2_TRACEMEM_RESERVE_DRAM")
            .Prompt("Reserved trace memory DRAM")
            .Default(0);

        Esp32s2UlpCoprocReserveMem = this.Config<int>("ESP32S2_ULP_COPROC_RESERVE_MEM")
            .Prompt("Reserved ULP co-processor DRAM")
            .Default(0);

        this.Comment("Additional Heaps");

        Esp32s2RtcHeap = this.Config<bool>("ESP32S2_RTC_HEAP")
            .Prompt("Use the RTC memory as a separate heap")
            .Default(false);
        if (Symbols.Esp32s2RtcHeap.Value)
        {
            Symbols.ArchHaveExtraHeaps.Value = true;
        }
    }
}

internal sealed class Esp32s2SpiConfigurationMenu : Menu
{
    public Config<bool> Esp32s2SpiSwcs { get; private set; } = null!;
    public Config<bool> Esp32s2SpiUdcs { get; private set; } = null!;
    public Config<bool> Esp32s2Spi2Slave { get; private set; } = null!;
    public Config<bool> Esp32s2Spi2Dma { get; private set; } = null!;
    public Config<bool> Esp32s2Spi3Slave { get; private set; } = null!;
    public Config<bool> Esp32s2Spi3Dma { get; private set; } = null!;
    public Config<int> Esp32s2SpiDmaBufsize { get; private set; } = null!;
    public Config<int> Esp32s2SpiSlaveBufsize { get; private set; } = null!;
    public Config<int> Esp32s2SpiDmathreshold { get; private set; } = null!;
    public Config<int> Esp32s2Spi2Cspin { get; private set; } = null!;
    public Config<int> Esp32s2Spi2Clkpin { get; private set; } = null!;
    public Config<int> Esp32s2Spi2Mosipin { get; private set; } = null!;
    public Config<int> Esp32s2Spi2Misopin { get; private set; } = null!;
    public Config<int> Esp32s2Spi2Io2pin { get; private set; } = null!;
    public Config<int> Esp32s2Spi2Io3pin { get; private set; } = null!;
    public Config<int> Esp32s2Spi3Cspin { get; private set; } = null!;
    public Config<int> Esp32s2Spi3Clkpin { get; private set; } = null!;
    public Config<int> Esp32s2Spi3Mosipin { get; private set; } = null!;
    public Config<int> Esp32s2Spi3Misopin { get; private set; } = null!;

    internal Esp32s2SpiConfigurationMenu() : base("SPI configuration")
    {
        Esp32s2SpiSwcs = this.Config<bool>("ESP32S2_SPI_SWCS")
            .Prompt("SPI software CS")
            .Default(false)
            .Help("Use SPI software CS.");

        if (Esp32s2SpiSwcs.Value)
        {
            Esp32s2SpiUdcs = this.Config<bool>("ESP32S2_SPI_UDCS")
                .Prompt("User defined CS")
                .Default(false)
                .Help("Use user-defined CS.");
        }

        if (Symbols.SpiSlave.Value && Symbols.Esp32s2Spi2.Value)
        {
            Esp32s2Spi2Slave = this.Config<bool>("ESP32S2_SPI2_SLAVE")
                .Prompt("SPI2 Slave mode")
                .Default(false)
                .Help("Configure SPI2 to operate in Slave mode.");
            if (Symbols.Esp32s2Spi2Slave.Value)
            {
                Symbols.EspressifGpioIrq.Value = true;
            }
        }

        if (Symbols.Esp32s2Spi2.Value)
        {
            Esp32s2Spi2Dma = this.Config<bool>("ESP32S2_SPI2_DMA")
                .Prompt("SPI2 use DMA")
                .Default(true);
        }

        if (Symbols.SpiSlave.Value && Symbols.Esp32s2Spi3.Value)
        {
            Esp32s2Spi3Slave = this.Config<bool>("ESP32S2_SPI3_SLAVE")
                .Prompt("SPI3 Slave mode")
                .Default(false)
                .Help("Configure SPI3 to operate in Slave mode.");
            if (Symbols.Esp32s2Spi3Slave.Value)
            {
                Symbols.EspressifGpioIrq.Value = true;
            }
        }

        if (Symbols.Esp32s2Spi3.Value)
        {
            Esp32s2Spi3Dma = this.Config<bool>("ESP32S2_SPI3_DMA")
                .Prompt("SPI3 use DMA")
                .Default(true);
        }

        if (Esp32s2Spi2Dma.Value || Esp32s2Spi3Dma.Value)
        {
            Esp32s2SpiDmaBufsize = this.Config<int>("ESP32S2_SPI_DMA_BUFSIZE")
                .Prompt("SPI Master GDMA buffer size")
                .Default(2048)
                .Help("This is used to calculate and allocate DMA description buffer,\nnot really allocate TX/RX buffer.");
        }

        if (Symbols.SpiSlave.Value)
        {
            Esp32s2SpiSlaveBufsize = this.Config<int>("ESP32S2_SPI_SLAVE_BUFSIZE")
                .Prompt("SPI Slave buffer size")
                .Default(2048);
        }

        if (Esp32s2Spi2Dma.Value || Esp32s2Spi3Dma.Value)
        {
            Esp32s2SpiDmathreshold = this.Config<int>("ESP32S2_SPI_DMATHRESHOLD")
                .Prompt("SPI DMA threshold")
                .Default(64)
                .Help("When SPI DMA is enabled, DMA transfers whose size are below the\ndefined threshold will be performed by polling logic.");
        }

        if (Symbols.Esp32s2Spi2.Value)
        {
            Esp32s2Spi2Cspin = this.Config<int>("ESP32S2_SPI2_CSPIN")
                .Prompt("SPI2 CS Pin")
                .Default(10)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("48"));

            Esp32s2Spi2Clkpin = this.Config<int>("ESP32S2_SPI2_CLKPIN")
                .Prompt("SPI2 CLK Pin")
                .Default(12)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("48"));

            Esp32s2Spi2Mosipin = this.Config<int>("ESP32S2_SPI2_MOSIPIN")
                .Prompt("SPI2 MOSI Pin")
                .Default(11)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("48"));

            Esp32s2Spi2Misopin = this.Config<int>("ESP32S2_SPI2_MISOPIN")
                .Prompt("SPI2 MISO Pin")
                .Default(13)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("48"));

            if (Symbols.Esp32s2SpiIoQio.Raw)
            {
                Esp32s2Spi2Io2pin = this.Config<int>("ESP32S2_SPI2_IO2PIN")
                    .Prompt("SPI2 IO2 Pin")
                    .Default(14)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("48"));
            }

            if (Symbols.Esp32s2SpiIoQio.Raw)
            {
                Esp32s2Spi2Io3pin = this.Config<int>("ESP32S2_SPI2_IO3PIN")
                    .Prompt("SPI2 IO3 Pin")
                    .Default(9)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("48"));
            }
        }

        if (Symbols.Esp32s2Spi3.Value)
        {
            Esp32s2Spi3Cspin = this.Config<int>("ESP32S2_SPI3_CSPIN")
                .Prompt("SPI3 CS Pin")
                .Default(10)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("48"));

            Esp32s2Spi3Clkpin = this.Config<int>("ESP32S2_SPI3_CLKPIN")
                .Prompt("SPI3 CLK Pin")
                .Default(12)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("48"));

            Esp32s2Spi3Mosipin = this.Config<int>("ESP32S2_SPI3_MOSIPIN")
                .Prompt("SPI3 MOSI Pin")
                .Default(11)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("48"));

            Esp32s2Spi3Misopin = this.Config<int>("ESP32S2_SPI3_MISOPIN")
                .Prompt("SPI3 MISO Pin")
                .Default(13)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("48"));
        }
    }
}

internal sealed class Esp32s2UartConfigurationMenu : Menu
{
    public Config<bool> Esp32s2Uart0Rs485 { get; private set; } = null!;
    public Config<int> Esp32s2Uart0Rs485DirPin { get; private set; } = null!;
    public Config<int> Esp32s2Uart0Rs485DirPolarity { get; private set; } = null!;
    public Config<int> Esp32s2Uart0Txpin { get; private set; } = null!;
    public Config<int> Esp32s2Uart0Rxpin { get; private set; } = null!;
    public Config<int> Esp32s2Uart0Rtspin { get; private set; } = null!;
    public Config<int> Esp32s2Uart0Ctspin { get; private set; } = null!;
    public Config<bool> Esp32s2Uart1Rs485 { get; private set; } = null!;
    public Config<int> Esp32s2Uart1Rs485DirPin { get; private set; } = null!;
    public Config<int> Esp32s2Uart1Rs485DirPolarity { get; private set; } = null!;
    public Config<int> Esp32s2Uart1Txpin { get; private set; } = null!;
    public Config<int> Esp32s2Uart1Rxpin { get; private set; } = null!;
    public Config<int> Esp32s2Uart1Rtspin { get; private set; } = null!;
    public Config<int> Esp32s2Uart1Ctspin { get; private set; } = null!;

    internal Esp32s2UartConfigurationMenu() : base("UART Configuration")
    {
        if (Symbols.Esp32s2Uart0.Value)
        {
            Esp32s2Uart0Rs485 = this.Config<bool>("ESP32S2_UART0_RS485")
                .Prompt("RS-485 on UART0")
                .Default(false)
                .Help("Enable RS-485 interface on UART0. Your board config will have to\nprovide GPIO_UART0_RS485_DIR pin definition.");

            if (Esp32s2Uart0Rs485.Value)
            {
                Esp32s2Uart0Rs485DirPin = this.Config<int>("ESP32S2_UART0_RS485_DIR_PIN")
                    .Prompt("UART0 RS-485 DIR pin")
                    .Default(25)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("46"))
                    .Help("DIR pin for RS-485 on UART0. This pin will control the RS485 enable\nTX of the RS485 transceiver.");
            }

            if (Esp32s2Uart0Rs485.Value)
            {
                Esp32s2Uart0Rs485DirPolarity = this.Config<int>("ESP32S2_UART0_RS485_DIR_POLARITY")
                    .Prompt("UART0 RS-485 DIR pin polarity")
                    .Default(1)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                    .Help("Polarity of DIR pin for RS-485 on UART0. Set to state on DIR pin which\nenables TX (0 - low / nTXEN, 1 - high / TXEN).");
            }

            Esp32s2Uart0Txpin = this.Config<int>("ESP32S2_UART0_TXPIN")
                .Prompt("UART0 Tx Pin")
                .Default(43)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("46"));

            Esp32s2Uart0Rxpin = this.Config<int>("ESP32S2_UART0_RXPIN")
                .Prompt("UART0 Rx Pin")
                .Default(44)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("46"));

            if (Symbols.SerialIflowcontrol.Value)
            {
                Esp32s2Uart0Rtspin = this.Config<int>("ESP32S2_UART0_RTSPIN")
                    .Prompt("UART0 RTS Pin")
                    .Default(16)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("46"));
            }

            if (Symbols.SerialOflowcontrol.Value)
            {
                Esp32s2Uart0Ctspin = this.Config<int>("ESP32S2_UART0_CTSPIN")
                    .Prompt("UART0 CTS Pin")
                    .Default(15)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("46"));
            }
        }

        if (Symbols.Esp32s2Uart1.Value)
        {
            Esp32s2Uart1Rs485 = this.Config<bool>("ESP32S2_UART1_RS485")
                .Prompt("RS-485 on UART1")
                .Default(false)
                .Help("Enable RS-485 interface on UART1. Your board config will have to\nprovide GPIO_UART1_RS485_DIR pin definition.");

            if (Esp32s2Uart1Rs485.Value)
            {
                Esp32s2Uart1Rs485DirPin = this.Config<int>("ESP32S2_UART1_RS485_DIR_PIN")
                    .Prompt("UART1 RS-485 DIR pin")
                    .Default(14)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("46"))
                    .Help("DIR pin for RS-485 on UART1. This pin will control the RS485 enable\nTX of the RS485 transceiver.");
            }

            if (Esp32s2Uart1Rs485.Value)
            {
                Esp32s2Uart1Rs485DirPolarity = this.Config<int>("ESP32S2_UART1_RS485_DIR_POLARITY")
                    .Prompt("UART1 RS-485 DIR pin polarity")
                    .Default(1)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                    .Help("Polarity of DIR pin for RS-485 on UART1. Set to state on DIR pin which\nenables TX (0 - low / nTXEN, 1 - high / TXEN).");
            }

            Esp32s2Uart1Txpin = this.Config<int>("ESP32S2_UART1_TXPIN")
                .Prompt("UART1 Tx Pin")
                .Default(17)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("46"));

            Esp32s2Uart1Rxpin = this.Config<int>("ESP32S2_UART1_RXPIN")
                .Prompt("UART1 Rx Pin")
                .Default(18)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("46"));

            if (Symbols.SerialIflowcontrol.Value)
            {
                Esp32s2Uart1Rtspin = this.Config<int>("ESP32S2_UART1_RTSPIN")
                    .Prompt("UART1 RTS Pin")
                    .Default(35)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("46"));
            }

            if (Symbols.SerialOflowcontrol.Value)
            {
                Esp32s2Uart1Ctspin = this.Config<int>("ESP32S2_UART1_CTSPIN")
                    .Prompt("UART1 CTS Pin")
                    .Default(36)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("46"));
            }
        }
    }
}

internal sealed class Esp32s2I2cConfigurationMenu : Menu
{
    public enum RtcI2cSclPin { Value0, Value2 }
    public enum RtcI2cSdaPin { Value1, Value3 }
    public Config<int> Esp32s2I2c0Sclpin { get; private set; } = null!;
    public Config<int> Esp32s2I2c0Sdapin { get; private set; } = null!;
    public Config<int> Esp32s2I2c1Sclpin { get; private set; } = null!;
    public Config<int> Esp32s2I2c1Sdapin { get; private set; } = null!;
    public Choice<RtcI2cSclPin> SelectedRtcI2cSclPin { get; private set; } = null!;
    public Config<int> Esp32s2RtcI2cSclpin { get; private set; } = null!;
    public Choice<RtcI2cSdaPin> SelectedRtcI2cSdaPin { get; private set; } = null!;
    public Config<int> Esp32s2RtcI2cSdapin { get; private set; } = null!;
    public Config<int> Esp32s2I2ctimeosec { get; private set; } = null!;
    public Config<int> Esp32s2I2ctimeoms { get; private set; } = null!;

    internal Esp32s2I2cConfigurationMenu() : base("I2C Configuration")
    {
        if (Symbols.Esp32s2I2c0.Value)
        {
            Esp32s2I2c0Sclpin = this.Config<int>("ESP32S2_I2C0_SCLPIN")
                .Prompt("I2C0 SCL Pin")
                .Default(19)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("46"));

            Esp32s2I2c0Sdapin = this.Config<int>("ESP32S2_I2C0_SDAPIN")
                .Prompt("I2C0 SDA Pin")
                .Default(18)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("46"));
        }

        if (Symbols.Esp32s2I2c1.Value)
        {
            Esp32s2I2c1Sclpin = this.Config<int>("ESP32S2_I2C1_SCLPIN")
                .Prompt("I2C1 SCL Pin")
                .Default(6)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("46"));

            Esp32s2I2c1Sdapin = this.Config<int>("ESP32S2_I2C1_SDAPIN")
                .Prompt("I2C1 SDA Pin")
                .Default(7)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("46"));
        }

        if (Symbols.Esp32s2RtcI2c.Value)
        {
            SelectedRtcI2cSclPin = this.Choice<RtcI2cSclPin>(choice =>
            {
                choice.Prompt("RTC I2C SCL Pin");
                choice.Default(RtcI2cSclPin.Value2);

                choice.Option(RtcI2cSclPin.Value0, "ESP32S2_RTC_I2C_SCLPIN_0", "Use GPIO0 as RTC I2C SCL Pin");

                choice.Option(RtcI2cSclPin.Value2, "ESP32S2_RTC_I2C_SCLPIN_2", "Use GPIO2 as RTC I2C SCL Pin");
            });

            Esp32s2RtcI2cSclpin = this.Config<int>("ESP32S2_RTC_I2C_SCLPIN")
                .Default(0, when: () => SelectedRtcI2cSclPin.Is(RtcI2cSclPin.Value0))
                .Default(2, when: () => SelectedRtcI2cSclPin.Is(RtcI2cSclPin.Value2));

            SelectedRtcI2cSdaPin = this.Choice<RtcI2cSdaPin>(choice =>
            {
                choice.Prompt("RTC I2C SDA Pin");
                choice.Default(RtcI2cSdaPin.Value3);

                choice.Option(RtcI2cSdaPin.Value1, "ESP32S2_RTC_I2C_SDAPIN_1", "Use GPIO1 as RTC I2C SDA Pin");

                choice.Option(RtcI2cSdaPin.Value3, "ESP32S2_RTC_I2C_SDAPIN_3", "Use GPIO3 as RTC I2C SDA Pin");
            });

            Esp32s2RtcI2cSdapin = this.Config<int>("ESP32S2_RTC_I2C_SDAPIN")
                .Default(1, when: () => SelectedRtcI2cSdaPin.Is(RtcI2cSdaPin.Value1))
                .Default(3, when: () => SelectedRtcI2cSdaPin.Is(RtcI2cSdaPin.Value3));
        }

        if (Symbols.Esp32s2I2cPeriphMasterMode.Value)
        {
            Esp32s2I2ctimeosec = this.Config<int>("ESP32S2_I2CTIMEOSEC")
                .Prompt("Timeout seconds")
                .Default(0);
        }

        if (Symbols.Esp32s2I2cPeriphMasterMode.Value)
        {
            Esp32s2I2ctimeoms = this.Config<int>("ESP32S2_I2CTIMEOMS")
                .Prompt("Timeout milliseconds")
                .Default(500);
        }
    }
}

internal sealed class Esp32s2TwaiDriverOptionsMenu : Menu
{
    public Config<int> Esp32s2TwaiTxpin { get; private set; } = null!;
    public Config<int> Esp32s2TwaiRxpin { get; private set; } = null!;
    public Config<int> Esp32s2TwaiBitrate { get; private set; } = null!;
    public Config<int> Esp32s2TwaiSamplep { get; private set; } = null!;
    public Config<int> Esp32s2TwaiSjw { get; private set; } = null!;
    public Config<bool> Esp32s2TwaiSam { get; private set; } = null!;
    public Config<bool> Esp32s2TwaiRegdebug { get; private set; } = null!;

    internal Esp32s2TwaiDriverOptionsMenu() : base("TWAI driver options")
    {
        if (Symbols.Esp32s2Twai.Value)
        {
            Esp32s2TwaiTxpin = this.Config<int>("ESP32S2_TWAI_TXPIN")
                .Prompt("TWAI TX Pin")
                .Default(0);

            Esp32s2TwaiRxpin = this.Config<int>("ESP32S2_TWAI_RXPIN")
                .Prompt("TWAI RX Pin")
                .Default(2);

            Esp32s2TwaiBitrate = this.Config<int>("ESP32S2_TWAI_BITRATE")
                .Prompt("TWAI bitrate")
                .Default(1000000)
                .Help("TWAI bit rate.");

            Esp32s2TwaiSamplep = this.Config<int>("ESP32S2_TWAI_SAMPLEP")
                .Prompt("TWAI sample point")
                .Default(80)
                .Help("TWAI sample point location as a percent value.");

            Esp32s2TwaiSjw = this.Config<int>("ESP32S2_TWAI_SJW")
                .Prompt("TWAI synchronization jump width")
                .Default(3)
                .Help("SJW limits the number of Time Quanta corrections during bit\nResynchronization.");

            Esp32s2TwaiSam = this.Config<bool>("ESP32S2_TWAI_SAM")
                .Prompt("TWAI sampling")
                .Default(false)
                .Help("The bus is sampled 3 times (recommended for low to medium speed buses\nto spikes on the bus-line).");
        }

        if (Symbols.DebugCanInfo.Value)
        {
            Esp32s2TwaiRegdebug = this.Config<bool>("ESP32S2_TWAI_REGDEBUG")
                .Prompt("TWAI register level debug")
                .Default(false)
                .Help("Output detailed register-level TWAI debug information. Requires also\nCONFIG_DEBUG_CAN_INFO.");
        }
    }
}

internal sealed class Esp32s2SpiRamConfigurationMenu : Menu
{
    public enum Esp32s2SpiramType { Auto, Esppsram32, Esppsram64 }
    public enum Esp32s2SpiramSpeed { Value40m, Value80m }
    public Config<int> Esp32s2DefaultPsramClkIo { get; private set; } = null!;
    public Config<int> Esp32s2DefaultPsramCsIo { get; private set; } = null!;
    public Choice<Esp32s2SpiramType> SelectedEsp32s2SpiramType { get; private set; } = null!;
    public Config<int> Esp32s2SpiramSize { get; private set; } = null!;
    public Config<bool> Esp32s2SpiramFetchInstructions { get; private set; } = null!;
    public Config<bool> Esp32s2SpiramRodata { get; private set; } = null!;
    public Choice<Esp32s2SpiramSpeed> SelectedEsp32s2SpiramSpeed { get; private set; } = null!;
    public Config<int> Esp32s2SpiramSpeed2 { get; private set; } = null!;
    public Config<bool> Esp32s2SpiramBootInit { get; private set; } = null!;
    public Config<bool> Esp32s2SpiramIgnoreNotfound { get; private set; } = null!;
    public Config<bool> Esp32s2SpiramMemtest { get; private set; } = null!;

    internal Esp32s2SpiRamConfigurationMenu() : base("SPI RAM Configuration")
    {
        Esp32s2DefaultPsramClkIo = this.Config<int>("ESP32S2_DEFAULT_PSRAM_CLK_IO")
            .Prompt("PSRAM CLK pin")
            .Default(30);

        Esp32s2DefaultPsramCsIo = this.Config<int>("ESP32S2_DEFAULT_PSRAM_CS_IO")
            .Prompt("PSRAM CS pin")
            .Default(26);

        SelectedEsp32s2SpiramType = this.Choice<Esp32s2SpiramType>("ESP32S2_SPIRAM_TYPE", choice =>
        {
            choice.Prompt("Type of SPI RAM chip in use");
            choice.Default(Esp32s2SpiramType.Auto);

            choice.Option(Esp32s2SpiramType.Auto, "ESP32S2_SPIRAM_TYPE_AUTO", "Auto-detect");

            choice.Option(Esp32s2SpiramType.Esppsram32, "ESP32S2_SPIRAM_TYPE_ESPPSRAM32", "ESP-PSRAM32 or IS25WP032");

            choice.Option(Esp32s2SpiramType.Esppsram64, "ESP32S2_SPIRAM_TYPE_ESPPSRAM64", "ESP-PSRAM64 or LY68L6400");
        });

        Esp32s2SpiramSize = this.Config<int>("ESP32S2_SPIRAM_SIZE")
            .Default(-1, when: () => SelectedEsp32s2SpiramType.Is(Esp32s2SpiramType.Auto))
            .Default(4194304, when: () => SelectedEsp32s2SpiramType.Is(Esp32s2SpiramType.Esppsram32))
            .Default(8388608, when: () => SelectedEsp32s2SpiramType.Is(Esp32s2SpiramType.Esppsram64))
            .Default(0);

        Esp32s2SpiramFetchInstructions = this.Config<bool>("ESP32S2_SPIRAM_FETCH_INSTRUCTIONS")
            .Prompt("Cache fetch instructions from SPI RAM")
            .Default(false)
            .Help("If enabled, instruction in flash will be copied into SPI RAM.\nIf ESP32S2_SPIRAM_RODATA is also enabled, you can run the instruction\nwhen erasing or programming the flash.");

        Esp32s2SpiramRodata = this.Config<bool>("ESP32S2_SPIRAM_RODATA")
            .Prompt("Cache load read only data from SPI RAM")
            .Default(false)
            .Help("If enabled, rodata in flash will be copied into SPI RAM.\nIf ESP32S2_SPIRAM_FETCH_INSTRUCTIONS is also enabled,\nyou can run the instruction when erasing or programming the\nflash.");

        SelectedEsp32s2SpiramSpeed = this.Choice<Esp32s2SpiramSpeed>("ESP32S2_SPIRAM_SPEED", choice =>
        {
            choice.Prompt("Set RAM clock speed");
            choice.Default(Esp32s2SpiramSpeed.Value40m);
            choice.Help("Select the speed for the SPI RAM chip.");

            choice.Option(Esp32s2SpiramSpeed.Value40m, "ESP32S2_SPIRAM_SPEED_40M", "40MHz clock speed");

            choice.Option(Esp32s2SpiramSpeed.Value80m, "ESP32S2_SPIRAM_SPEED_80M", "80MHz clock speed");
        });

        Esp32s2SpiramSpeed2 = this.Config<int>("ESP32S2_SPIRAM_SPEED")
            .Default(80, when: () => SelectedEsp32s2SpiramSpeed.Is(Esp32s2SpiramSpeed.Value80m))
            .Default(40, when: () => SelectedEsp32s2SpiramSpeed.Is(Esp32s2SpiramSpeed.Value40m));

        Esp32s2SpiramBootInit = this.Config<bool>("ESP32S2_SPIRAM_BOOT_INIT")
            .Prompt("Initialize SPI RAM during startup")
            .Default(static () => RuleValue.From("y"))
            .Help("If this is enabled, the SPI RAM will be enabled during initial\nboot. Unless you have specific requirements, you'll want to leave\nthis enabled so memory allocated during boot-up can also be\nplaced in SPI RAM.");

        if (Esp32s2SpiramBootInit.Value && !Symbols.BootSdramData.Value)
        {
            Esp32s2SpiramIgnoreNotfound = this.Config<bool>("ESP32S2_SPIRAM_IGNORE_NOTFOUND")
                .Prompt("Ignore PSRAM when not found")
                .Default(static () => RuleValue.From("n"))
                .Help("Normally, if PSRAM initialization is enabled during compile time\nbut not found at runtime, it is seen as an error making the CPU\npanic. If this is enabled, booting will complete but no PSRAM\nwill be available.");
        }

        if (Esp32s2SpiramBootInit.Value)
        {
            Esp32s2SpiramMemtest = this.Config<bool>("ESP32S2_SPIRAM_MEMTEST")
                .Prompt("Run write-read test on SPIRAM during startup")
                .Default(true)
                .Help("If enabled, SPI RAM will be tested during initial boot.\nDisabling this test will reduce startup time at the expense\nof testing the external memory.");
        }
    }
}

internal sealed class Esp32s2RtcConfigurationMenu : Menu
{
    public enum Esp32s2RtcClkSrc { IntRc, ExtXtal, ExtOsc, Int8md256 }
    public Choice<Esp32s2RtcClkSrc> SelectedEsp32s2RtcClkSrc { get; private set; } = null!;

    internal Esp32s2RtcConfigurationMenu() : base("RTC Configuration")
    {
        SelectedEsp32s2RtcClkSrc = this.Choice<Esp32s2RtcClkSrc>("ESP32S2_RTC_CLK_SRC", choice =>
        {
            choice.Prompt("RTC clock source");
            choice.Default(Esp32s2RtcClkSrc.IntRc);
            choice.Help("Choose which clock is used as RTC clock source.\n\n- \"Internal 90KHz oscillator\" option provides lowest deep sleep current\n        consumption, and does not require extra external components. However\n        frequency stability with respect to temperature is poor, so time may\n        drift in deep/light sleep modes.\n- \"External 32KHz crystal\" provides better frequency stability, at the\n        expense of slightly higher (1uA) deep sleep current consumption.\n- \"External 32KHz oscillator\" allows using 32KHz clock generated by an\n        external circuit. In this case, external clock signal must be connected\n        to 32K_XN pin. Amplitude should be <1.2V in case of sine wave signal,\n        and <1V in case of square wave signal. Common mode voltage should be\n        0.1 < Vcm < 0.5Vamp, where Vamp is the signal amplitude.\n        Additionally, 1nF capacitor must be connected between 32K_XP pin and\n        ground. 32K_XP pin can not be used as a GPIO in this case.\n- \"Internal 8.5MHz oscillator divided by 256\" option results in higher\n        deep sleep current (by 5uA) but has better frequency stability than\n        the internal 90KHz oscillator. It does not require external components.");

            choice.Option(Esp32s2RtcClkSrc.IntRc, "ESP32S2_RTC_CLK_INT_RC", "Internal 90KHz RC oscillator");

            choice.Option(Esp32s2RtcClkSrc.ExtXtal, "ESP32S2_RTC_CLK_EXT_XTAL", "External 32KHz crystal");
            if (choice.Is(Esp32s2RtcClkSrc.ExtXtal))
            {
                Symbols.EspSystemRtcExtXtal.Raw = "y";
            }

            choice.Option(Esp32s2RtcClkSrc.ExtOsc, "ESP32S2_RTC_CLK_EXT_OSC", "External 32KHz oscillator at 32K_XN pin");
            if (choice.Is(Esp32s2RtcClkSrc.ExtOsc))
            {
                Symbols.EspSystemRtcExtXtal.Raw = "y";
            }

            choice.Option(Esp32s2RtcClkSrc.Int8md256, "ESP32S2_RTC_CLK_INT_8MD256", "Internal 8.5MHz oscillator, divided by 256 (~33kHz)");
        });
    }
}

internal sealed class Esp32s2RealTimeTimerConfigurationMenu : Menu
{
    public Config<string> Esp32s2RtTimerTaskName { get; private set; } = null!;
    public Config<int> Esp32s2RtTimerTaskPriority { get; private set; } = null!;
    public Config<int> Esp32s2RtTimerTaskStackSize { get; private set; } = null!;

    internal Esp32s2RealTimeTimerConfigurationMenu() : base("Real-Time Timer Configuration")
    {
        Esp32s2RtTimerTaskName = this.Config<string>("ESP32S2_RT_TIMER_TASK_NAME")
            .Prompt("Timer task name")
            .Default("rt_timer");

        Esp32s2RtTimerTaskPriority = this.Config<int>("ESP32S2_RT_TIMER_TASK_PRIORITY")
            .Prompt("Timer task priority")
            .Default(223);

        Esp32s2RtTimerTaskStackSize = this.Config<int>("ESP32S2_RT_TIMER_TASK_STACK_SIZE")
            .Prompt("Timer task stack size")
            .Default(2048);
    }
}

internal sealed class Esp32s2TimerCounterConfigurationMenu : Menu
{
    public Config<bool> Esp32s2Oneshot { get; private set; } = null!;
    public Config<bool> Esp32s2Freerun { get; private set; } = null!;

    internal Esp32s2TimerCounterConfigurationMenu() : base("Timer/Counter Configuration")
    {
        Esp32s2Oneshot = this.Config<bool>("ESP32S2_ONESHOT")
            .Prompt("One-shot wrapper")
            .Default(false)
            .Help("Enable a wrapper around the low level timer/counter functions to\nsupport one-shot timer.");

        Esp32s2Freerun = this.Config<bool>("ESP32S2_FREERUN")
            .Prompt("Freerun timer wrapper")
            .Default(false)
            .Help("Enable a wrapper around the low level timer/counter functions to\nsupport freerun timer.");
    }
}

internal sealed class Esp32s2LedcConfigurationMenu : Menu
{
    public Config<bool> Esp32s2LedcTim0 { get; private set; } = null!;
    public Config<int> Esp32s2LedcTim0Channels { get; private set; } = null!;
    public Config<bool> Esp32s2LedcTim1 { get; private set; } = null!;
    public Config<int> Esp32s2LedcTim1Channels { get; private set; } = null!;
    public Config<bool> Esp32s2LedcTim2 { get; private set; } = null!;
    public Config<int> Esp32s2LedcTim2Channels { get; private set; } = null!;
    public Config<bool> Esp32s2LedcTim3 { get; private set; } = null!;
    public Config<int> Esp32s2LedcTim3Channels { get; private set; } = null!;
    public Config<int> Esp32s2LedcChannel0Pin { get; private set; } = null!;
    public Config<int> Esp32s2LedcChannel1Pin { get; private set; } = null!;
    public Config<int> Esp32s2LedcChannel2Pin { get; private set; } = null!;
    public Config<int> Esp32s2LedcChannel3Pin { get; private set; } = null!;
    public Config<int> Esp32s2LedcChannel4Pin { get; private set; } = null!;
    public Config<int> Esp32s2LedcChannel5Pin { get; private set; } = null!;
    public Config<int> Esp32s2LedcChannel6Pin { get; private set; } = null!;
    public Config<int> Esp32s2LedcChannel7Pin { get; private set; } = null!;

    internal Esp32s2LedcConfigurationMenu() : base("LEDC Configuration")
    {
        Esp32s2LedcTim0 = this.Config<bool>("ESP32S2_LEDC_TIM0", isMenu: true)
            .Prompt("Timer 0")
            .Default(false);

        if (Esp32s2LedcTim0.Value)
        {
            Esp32s2LedcTim0Channels = this.Config<int>("ESP32S2_LEDC_TIM0_CHANNELS")
                .Prompt("Number of Timer 0 channels")
                .Default(2);
        }

        Esp32s2LedcTim1 = this.Config<bool>("ESP32S2_LEDC_TIM1", isMenu: true)
            .Prompt("Timer 1")
            .Default(false);

        if (Esp32s2LedcTim1.Value)
        {
            Esp32s2LedcTim1Channels = this.Config<int>("ESP32S2_LEDC_TIM1_CHANNELS")
                .Prompt("Number of Timer 1 channels")
                .Default(2);
        }

        Esp32s2LedcTim2 = this.Config<bool>("ESP32S2_LEDC_TIM2", isMenu: true)
            .Prompt("Timer 2")
            .Default(false);

        if (Esp32s2LedcTim2.Value)
        {
            Esp32s2LedcTim2Channels = this.Config<int>("ESP32S2_LEDC_TIM2_CHANNELS")
                .Prompt("Number of Timer 2 channels")
                .Default(2);
        }

        Esp32s2LedcTim3 = this.Config<bool>("ESP32S2_LEDC_TIM3", isMenu: true)
            .Prompt("Timer 3")
            .Default(false);

        if (Esp32s2LedcTim3.Value)
        {
            Esp32s2LedcTim3Channels = this.Config<int>("ESP32S2_LEDC_TIM3_CHANNELS")
                .Prompt("Number of Timer 3 channels")
                .Default(2);
        }

        Esp32s2LedcChannel0Pin = this.Config<int>("ESP32S2_LEDC_CHANNEL0_PIN")
            .Prompt("Channel 0 pin")
            .Default(2);

        Esp32s2LedcChannel1Pin = this.Config<int>("ESP32S2_LEDC_CHANNEL1_PIN")
            .Prompt("Channel 1 pin")
            .Default(3);

        Esp32s2LedcChannel2Pin = this.Config<int>("ESP32S2_LEDC_CHANNEL2_PIN")
            .Prompt("Channel 2 pin")
            .Default(4);

        Esp32s2LedcChannel3Pin = this.Config<int>("ESP32S2_LEDC_CHANNEL3_PIN")
            .Prompt("Channel 3 pin")
            .Default(5);

        Esp32s2LedcChannel4Pin = this.Config<int>("ESP32S2_LEDC_CHANNEL4_PIN")
            .Prompt("Channel 4 pin")
            .Default(6);

        Esp32s2LedcChannel5Pin = this.Config<int>("ESP32S2_LEDC_CHANNEL5_PIN")
            .Prompt("Channel 5 pin")
            .Default(7);

        Esp32s2LedcChannel6Pin = this.Config<int>("ESP32S2_LEDC_CHANNEL6_PIN")
            .Prompt("Channel 6 pin")
            .Default(8);

        Esp32s2LedcChannel7Pin = this.Config<int>("ESP32S2_LEDC_CHANNEL7_PIN")
            .Prompt("Channel 7 pin")
            .Default(9);
    }
}

internal sealed class Esp32s2AdcConfigurationMenu : Menu
{
    public enum EspressifAdc1Attenuation { Value0, Value25, Value6, Value12 }
    public enum EspressifAdc1Mode { OneShot, Continuous }
    public enum EspressifAdc2Attenuation { Value0, Value25, Value6, Value12 }
    public enum EspressifAdc2Mode { OneShot, Continuous }
    public Config<string> EspressifAdc1Devname { get; private set; } = null!;
    public Choice<EspressifAdc1Attenuation> SelectedEspressifAdc1Attenuation { get; private set; } = null!;
    public Config<int> EspressifAdc1Attenuation2 { get; private set; } = null!;
    public Choice<EspressifAdc1Mode> SelectedEspressifAdc1Mode { get; private set; } = null!;
    public Esp32s2Adc1ChannelSelectionMenu Adc1ChannelSelection { get; private set; } = null!;
    public Config<string> EspressifAdc2Devname { get; private set; } = null!;
    public Choice<EspressifAdc2Attenuation> SelectedEspressifAdc2Attenuation { get; private set; } = null!;
    public Config<int> EspressifAdc2Attenuation2 { get; private set; } = null!;
    public Choice<EspressifAdc2Mode> SelectedEspressifAdc2Mode { get; private set; } = null!;
    public Esp32s2Adc2ChannelSelectionMenu Adc2ChannelSelection { get; private set; } = null!;

    internal Esp32s2AdcConfigurationMenu() : base("ADC Configuration")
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

            Adc1ChannelSelection = this.Add(new Esp32s2Adc1ChannelSelectionMenu());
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

            Adc2ChannelSelection = this.Add(new Esp32s2Adc2ChannelSelectionMenu());
        }
    }
}

internal sealed class Esp32s2BootloaderAndImageConfigurationMenu : Menu
{
    public enum TargetSlotForImageFlashing { Primary, Secondary }
    public Config<bool> EspressifSimpleBoot { get; private set; } = null!;
    public Config<bool> Esp32s2AppFormatMcuboot { get; private set; } = null!;
    public Choice<TargetSlotForImageFlashing> SelectedTargetSlotForImageFlashing { get; private set; } = null!;
    public Config<string> Esp32s2McubootVersion { get; private set; } = null!;
    public Config<int> Esp32s2AppMcubootHeaderSize { get; private set; } = null!;

    internal Esp32s2BootloaderAndImageConfigurationMenu() : base("Bootloader and Image Configuration")
    {
        if (!Symbols.Esp32s2AppFormatMcuboot.Value)
        {
            EspressifSimpleBoot = this.Config<bool>("ESPRESSIF_SIMPLE_BOOT")
                .Default(true);
        }

        if (!Symbols.McubootBootloader.Value)
        {
            Esp32s2AppFormatMcuboot = this.Config<bool>("ESP32S2_APP_FORMAT_MCUBOOT")
                .Prompt("Enable MCUboot-bootable format")
                .Default(false)
                .Help("Enables the Espressif port of MCUboot to be used as 2nd stage bootloader.");
            if (Symbols.Esp32s2AppFormatMcuboot.Value)
            {
                Symbols.EspressifBootloaderMcuboot.Value = true;
                Symbols.EspressifHaveOtaPartition.Value = true;
            }
        }

        if (Symbols.EspressifHaveOtaPartition.Value)
        {
            SelectedTargetSlotForImageFlashing = this.Choice<TargetSlotForImageFlashing>(choice =>
            {
                choice.Prompt("Target slot for image flashing");
                choice.Default(TargetSlotForImageFlashing.Primary);
                choice.Help("Slot to which ESPTOOL will flash the generated binary image.");

                choice.Option(TargetSlotForImageFlashing.Primary, "ESP32S2_ESPTOOL_TARGET_PRIMARY", "Application image primary slot")
                    .Help("This assumes that the generated image is already pre-validated.\nThis is the recommended option for the initial stages of the\napplication firmware image development.");

                choice.Option(TargetSlotForImageFlashing.Secondary, "ESP32S2_ESPTOOL_TARGET_SECONDARY", "Application image secondary slot")
                    .Help("The application needs to confirm the generated image as valid,\notherwise the bootloader may consider it invalid and perform the\nrollback of the update after a reset.\nThis is the choice most suitable for the development and verification\nof a secure firmware update workflow.");
            });
        }

        if (Esp32s2AppFormatMcuboot.Value)
        {
            Esp32s2McubootVersion = this.Config<string>("ESP32S2_MCUBOOT_VERSION")
                .Prompt("MCUboot version")
                .Default("8a07053d42e592c85cb35b79c4de1b7749943387");
        }

        if (Esp32s2AppFormatMcuboot.Value)
        {
            Esp32s2AppMcubootHeaderSize = this.Config<int>("ESP32S2_APP_MCUBOOT_HEADER_SIZE")
                .Prompt("Application image header size (in bytes)")
                .Default(32);
        }

        this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Arch.Xtensa.Src.Esp32s2.Esp32s2SecurityMenu>();
    }
}

internal sealed class Esp32s2Adc1ChannelSelectionMenu : Menu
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

    internal Esp32s2Adc1ChannelSelectionMenu() : base("ADC 1 Channel Selection")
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

internal sealed class Esp32s2Adc2ChannelSelectionMenu : Menu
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

    internal Esp32s2Adc2ChannelSelectionMenu() : base("ADC 2 Channel Selection")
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
