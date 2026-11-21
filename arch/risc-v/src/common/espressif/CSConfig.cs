using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Arch.RiscV.Src.Common.Espressif;

internal sealed class EspressifMenu : Menu
{
    public enum EspressifFlash { Value2m, Value4m, Value8m, Value16m, Value32m }
    public enum EspressifSpiramSpeed { Value20m, Value80m, Value200m, Value250m }
    public enum EspressifCpuFreq { Value40, Value48, Value64, Value80, Value96, Value160, Value360, Value400 }
    public Config<string> EspressifChipSeries { get; private set; } = null!;
    public Choice<EspressifFlash> SelectedEspressifFlash { get; private set; } = null!;
    public Config<bool> EspressifDontUseRomLibc { get; private set; } = null!;
    public Config<bool> EspressifSpiram { get; private set; } = null!;
    public Config<bool> EspressifSpiramBootInit { get; private set; } = null!;
    public Config<bool> EspressifSpiramIgnoreNotfound { get; private set; } = null!;
    public Config<bool> EspressifSpiramMemtest { get; private set; } = null!;
    public Config<bool> EspressifSpiramUse8lineMode { get; private set; } = null!;
    public Config<bool> EspressifSpiramEcc { get; private set; } = null!;
    public Choice<EspressifSpiramSpeed> SelectedEspressifSpiramSpeed { get; private set; } = null!;
    public Config<int> EspressifSpiramSpeed2 { get; private set; } = null!;
    public Config<bool> EspressifSpiramUserHeap { get; private set; } = null!;
    public Config<bool> EspressifSpiramAllowBssSegExternalMemory { get; private set; } = null!;
    public Config<bool> EspressifIdfEnvFpga { get; private set; } = null!;
    public Config<bool> EspressifFlashDetect { get; private set; } = null!;
    public Config<int> EspressifNumCpus { get; private set; } = null!;
    public Choice<EspressifCpuFreq> SelectedEspressifCpuFreq { get; private set; } = null!;
    public Config<int> EspressifCpuFreqMhz { get; private set; } = null!;
    public Config<bool> EspressifDfs { get; private set; } = null!;
    public Config<bool> EspressifRegionProtection { get; private set; } = null!;
    public Config<bool> EspressifRunIram { get; private set; } = null!;
    public Config<bool> EspressifEsptoolpyNoStub { get; private set; } = null!;
    public Config<bool> EspressifHalAssertions { get; private set; } = null!;
    public Config<bool> EspressifSocRtcMemSupported { get; private set; } = null!;
    public EspressifDfsOptionsMenu DfsOptions { get; private set; } = null!;
    public EspressifLogLevelMenu LogLevel { get; private set; } = null!;
    public EspressifBootloaderAndImageConfigurationMenu BootloaderAndImageConfiguration { get; private set; } = null!;
    public EspressifLpCoreLowPowerCoreCoprocessorConfigurationMenu LpCoreLowPowerCoreCoprocessorConfiguration { get; private set; } = null!;
    public EspressifPmConfigurationMenu PmConfiguration { get; private set; } = null!;
    public EspressifPeripheralSupportMenu PeripheralSupport { get; private set; } = null!;
    public EspressifAnalogComparatorConfigurationMenu AnalogComparatorConfiguration { get; private set; } = null!;
    public EspressifAdcConfigurationMenu AdcConfiguration { get; private set; } = null!;
    public EspressifEthernetConfigurationMenu EthernetConfiguration { get; private set; } = null!;
    public EspressifWiFiConfigurationMenu WiFiConfiguration { get; private set; } = null!;
    public EspressifBleConfigurationMenu BleConfiguration { get; private set; } = null!;
    public EspressifUartConfigurationMenu UartConfiguration { get; private set; } = null!;
    public EspressifTwaiDriverOptionsMenu TwaiDriverOptions { get; private set; } = null!;
    public EspressifSpiConfigurationMenu SpiConfiguration { get; private set; } = null!;
    public EspressifInterruptConfigurationMenu InterruptConfiguration { get; private set; } = null!;
    public EspressifSpiFlashConfigurationMenu SpiFlashConfiguration { get; private set; } = null!;
    public EspressifUserStorageMtdConfigurationMenu UserStorageMtdConfiguration { get; private set; } = null!;
    public EspressifRtcConfigurationMenu RtcConfiguration { get; private set; } = null!;
    public EspressifLedcConfigurationMenu LedcConfiguration { get; private set; } = null!;
    public EspressifTouchSensorConfigurationMenu TouchSensorConfiguration { get; private set; } = null!;
    public EspressifI2sConfigurationMenu I2sConfiguration { get; private set; } = null!;
    public EspressifI2cConfigurationMenu I2cConfiguration { get; private set; } = null!;
    public EspressifMcpwmConfigurationMenu McpwmConfiguration { get; private set; } = null!;
    public EspressifBrownoutDetectorConfigurationMenu BrownoutDetectorConfiguration { get; private set; } = null!;
    public EspressifInternalTemperatureSensorConfigurationMenu InternalTemperatureSensorConfiguration { get; private set; } = null!;

    internal EspressifMenu()
    {
        if (Symbols.ArchChipEsp32c3.Value || Symbols.ArchChipEsp32c6.Value || Symbols.ArchChipEsp32h2.Value || Symbols.ArchChipEsp32p4.Value)
        {
            EspressifChipSeries = this.Config<string>("ESPRESSIF_CHIP_SERIES")
                .Default("esp32c3", when: static () => Symbols.ArchChipEsp32c3.Value)
                .Default("esp32c6", when: static () => Symbols.ArchChipEsp32c6.Value)
                .Default("esp32h2", when: static () => Symbols.ArchChipEsp32h2.Value)
                .Default("esp32p4", when: static () => Symbols.ArchChipEsp32p4.Value)
                .Default("unknown");

            SelectedEspressifFlash = this.Choice<EspressifFlash>("ESPRESSIF_FLASH", choice =>
            {
                choice.Prompt("Flash Size");
                choice.Default(EspressifFlash.Value4m, when: static () => Symbols.ArchChipEsp32c3.Value || Symbols.ArchChipEsp32c6.Value || Symbols.ArchChipEsp32h2.Value || Symbols.ArchChipEsp32p4.Value);

                choice.Option(EspressifFlash.Value2m, "ESPRESSIF_FLASH_2M", "2 MB");

                choice.Option(EspressifFlash.Value4m, "ESPRESSIF_FLASH_4M", "4 MB");

                choice.Option(EspressifFlash.Value8m, "ESPRESSIF_FLASH_8M", "8 MB");

                choice.Option(EspressifFlash.Value16m, "ESPRESSIF_FLASH_16M", "16 MB");

                choice.Option(EspressifFlash.Value32m, "ESPRESSIF_FLASH_32M", "32 MB");
            });

            EspressifDontUseRomLibc = this.Config<bool>("ESPRESSIF_DONT_USE_ROM_LIBC")
                .Prompt("Don't use ROM libc functions")
                .Default(false)
                .Help("If enabled, NuttX libc will be used instead of ROM newlib\nfunctions (strdup, strndup, atoi, etc.).\n\nThis prevents cross-heap allocation issues when ROM newlib\nallocators are not mapped to the same heap as NuttX libc.");

            if (Symbols.ArchChipEsp32p4.Value)
            {
                EspressifSpiram = this.Config<bool>("ESPRESSIF_SPIRAM", isMenu: true)
                    .Prompt("External SPI RAM (SPIRAM)")
                    .Default(false)
                    .Help("Enable external PSRAM support through the ESP HAL component.");
            }

            if (EspressifSpiram.Value)
            {
                EspressifSpiramBootInit = this.Config<bool>("ESPRESSIF_SPIRAM_BOOT_INIT")
                    .Prompt("Initialize SPIRAM during early boot")
                    .Default(true)
                    .Help("Initialize and map external PSRAM before heap region registration.");

                if (!Symbols.EspressifSpiramAllowBssSegExternalMemory.Value)
                {
                    EspressifSpiramIgnoreNotfound = this.Config<bool>("ESPRESSIF_SPIRAM_IGNORE_NOTFOUND")
                        .Prompt("Ignore SPIRAM not found")
                        .Default(false)
                        .Help("Keep booting even if PSRAM detection fails.");
                }

                EspressifSpiramMemtest = this.Config<bool>("ESPRESSIF_SPIRAM_MEMTEST")
                    .Prompt("Run SPIRAM memory test at boot")
                    .Default(true)
                    .Help("Run a basic memory test before adding PSRAM to the allocator.");

                EspressifSpiramUse8lineMode = this.Config<bool>("ESPRESSIF_SPIRAM_USE_8LINE_MODE")
                    .Prompt("Use x8 line mode")
                    .Default(false)
                    .Help("Enable x8 line mode instead of x16 line mode.");

                EspressifSpiramEcc = this.Config<bool>("ESPRESSIF_SPIRAM_ECC")
                    .Prompt("Enable SPIRAM ECC")
                    .Default(false)
                    .Help("Enable ECC for external PSRAM accesses.");

                SelectedEspressifSpiramSpeed = this.Choice<EspressifSpiramSpeed>("ESPRESSIF_SPIRAM_SPEED", choice =>
                {
                    choice.Prompt("SPIRAM speed");
                    choice.Default(EspressifSpiramSpeed.Value200m, when: static () => !Symbols.Esp32p4RevMin0.Value);
                    choice.Default(EspressifSpiramSpeed.Value80m);

                    choice.Option(EspressifSpiramSpeed.Value20m, "ESPRESSIF_SPIRAM_SPEED_20M", "20 MHz");

                    choice.Option(EspressifSpiramSpeed.Value80m, "ESPRESSIF_SPIRAM_SPEED_80M", "80 MHz");

                    if (!Symbols.Esp32p4RevMin0.Value)
                    {
                        choice.Option(EspressifSpiramSpeed.Value200m, "ESPRESSIF_SPIRAM_SPEED_200M", "200 MHz");
                    }

                    if (!Symbols.Esp32p4RevMin0.Value)
                    {
                        choice.Option(EspressifSpiramSpeed.Value250m, "ESPRESSIF_SPIRAM_SPEED_250M", "250 MHz");
                    }
                });

                EspressifSpiramSpeed2 = this.Config<int>("ESPRESSIF_SPIRAM_SPEED")
                    .Default(20, when: () => SelectedEspressifSpiramSpeed.Is(EspressifSpiramSpeed.Value20m))
                    .Default(80, when: () => SelectedEspressifSpiramSpeed.Is(EspressifSpiramSpeed.Value80m))
                    .Default(200, when: () => SelectedEspressifSpiramSpeed.Is(EspressifSpiramSpeed.Value200m))
                    .Default(250, when: () => SelectedEspressifSpiramSpeed.Is(EspressifSpiramSpeed.Value250m));

                EspressifSpiramUserHeap = this.Config<bool>("ESPRESSIF_SPIRAM_USER_HEAP")
                    .Prompt("Add SPIRAM to user heap")
                    .Default(true)
                    .Help("Add SPIRAM as an additional NuttX heap region.");
                if (Symbols.EspressifSpiramUserHeap.Value)
                {
                    Symbols.EspressifDontUseRomLibc.Value = true;
                }

                EspressifSpiramAllowBssSegExternalMemory = this.Config<bool>("ESPRESSIF_SPIRAM_ALLOW_BSS_SEG_EXTERNAL_MEMORY")
                    .Prompt("Allow .bss segment placed in external memory")
                    .Default(false)
                    .Help("If enabled, variables with EXT_RAM_BSS_ATTR attribute will be\nplaced in SPIRAM instead of internal DRAM.\n\nBSS sections from esp-hal-3rdparty components can also be placed\nin SPIRAM through linker fragment mappings when enabled.\n\nNote that variables placed in SPIRAM this way are still\nzero-initialized at startup.");
            }

            EspressifIdfEnvFpga = this.Config<bool>("ESPRESSIF_IDF_ENV_FPGA")
                .Prompt("IDF FPGA Environment")
                .Default(false)
                .Help("- This option is for internal use only.\n- Enabling this option will help enable all FPGA support so as to\n        run NuttX on an FPGA. This can help reproduce some issues that\n        only happens on FPGA condition, or when you have to burn some\n        efuses multiple times.");

            EspressifFlashDetect = this.Config<bool>("ESPRESSIF_FLASH_DETECT")
                .Prompt("Auto-detect FLASH size")
                .Default(false)
                .Help("Auto detect flash size when flashing.");

            EspressifNumCpus = this.Config<int>("ESPRESSIF_NUM_CPUS")
                .Default(1, when: static () => Symbols.ArchChipEsp32c3.Value || Symbols.ArchChipEsp32c6.Value || Symbols.ArchChipEsp32h2.Value)
                .Default(2, when: static () => Symbols.ArchChipEsp32p4.Value);

            SelectedEspressifCpuFreq = this.Choice<EspressifCpuFreq>("ESPRESSIF_CPU_FREQ", choice =>
            {
                choice.Prompt("CPU frequency");
                choice.Default(EspressifCpuFreq.Value40, when: () => Symbols.ArchChipEsp32p4.Value && EspressifIdfEnvFpga.Value);
                choice.Default(EspressifCpuFreq.Value96, when: static () => Symbols.ArchChipEsp32h2.Value);
                choice.Default(EspressifCpuFreq.Value160, when: static () => Symbols.ArchChipEsp32c3.Value || Symbols.ArchChipEsp32c6.Value);
                choice.Default(EspressifCpuFreq.Value360, when: static () => Symbols.ArchChipEsp32p4.Value && Symbols.Esp32p4SelectsRevLessV3.Value);
                choice.Default(EspressifCpuFreq.Value400, when: static () => Symbols.ArchChipEsp32p4.Value && !Symbols.Esp32p4SelectsRevLessV3.Value);
                choice.Help("CPU frequency to be set on application startup.");

                if (Symbols.ArchChipEsp32c3.Value || Symbols.ArchChipEsp32c6.Value || Symbols.ArchChipEsp32p4.Value)
                {
                    choice.Option(EspressifCpuFreq.Value40, "ESPRESSIF_CPU_FREQ_40", "40 MHz")
                        .Help("Set the CPU frequency to 40 MHz.");
                }

                if (Symbols.ArchChipEsp32h2.Value)
                {
                    choice.Option(EspressifCpuFreq.Value48, "ESPRESSIF_CPU_FREQ_48", "48 MHz")
                        .Help("Set the CPU frequency to 48 MHz.");
                }

                if (Symbols.ArchChipEsp32h2.Value)
                {
                    choice.Option(EspressifCpuFreq.Value64, "ESPRESSIF_CPU_FREQ_64", "64 MHz")
                        .Help("Set the CPU frequency to 64 MHz.");
                }

                if (Symbols.ArchChipEsp32c3.Value || Symbols.ArchChipEsp32c6.Value)
                {
                    choice.Option(EspressifCpuFreq.Value80, "ESPRESSIF_CPU_FREQ_80", "80 MHz")
                        .Help("Set the CPU frequency to 80 MHz.");
                }

                if (Symbols.ArchChipEsp32h2.Value)
                {
                    choice.Option(EspressifCpuFreq.Value96, "ESPRESSIF_CPU_FREQ_96", "96 MHz")
                        .Help("Set the CPU frequency to 96 MHz.");
                }

                if (Symbols.ArchChipEsp32c3.Value || Symbols.ArchChipEsp32c6.Value)
                {
                    choice.Option(EspressifCpuFreq.Value160, "ESPRESSIF_CPU_FREQ_160", "160 MHz")
                        .Help("Set the CPU frequency to 160 MHz.");
                }

                if (Symbols.ArchChipEsp32p4.Value && Symbols.Esp32p4SelectsRevLessV3.Value)
                {
                    choice.Option(EspressifCpuFreq.Value360, "ESPRESSIF_CPU_FREQ_360", "360 MHz")
                        .Help("Set the CPU frequency to 360 MHz.");
                }

                if (Symbols.ArchChipEsp32p4.Value && !Symbols.Esp32p4SelectsRevLessV3.Value)
                {
                    choice.Option(EspressifCpuFreq.Value400, "ESPRESSIF_CPU_FREQ_400", "400 MHz")
                        .Help("Set the CPU frequency to 400 MHz.");
                }
            });

            EspressifCpuFreqMhz = this.Config<int>("ESPRESSIF_CPU_FREQ_MHZ")
                .Default(40, when: () => SelectedEspressifCpuFreq.Is(EspressifCpuFreq.Value40))
                .Default(48, when: () => SelectedEspressifCpuFreq.Is(EspressifCpuFreq.Value48))
                .Default(64, when: () => SelectedEspressifCpuFreq.Is(EspressifCpuFreq.Value64))
                .Default(80, when: () => SelectedEspressifCpuFreq.Is(EspressifCpuFreq.Value80))
                .Default(96, when: () => SelectedEspressifCpuFreq.Is(EspressifCpuFreq.Value96))
                .Default(160, when: () => SelectedEspressifCpuFreq.Is(EspressifCpuFreq.Value160))
                .Default(360, when: () => SelectedEspressifCpuFreq.Is(EspressifCpuFreq.Value360))
                .Default(400, when: () => SelectedEspressifCpuFreq.Is(EspressifCpuFreq.Value400));

            EspressifDfs = this.Config<bool>("ESPRESSIF_DFS")
                .Prompt("Enable DFS (Dynamic Frequency Scaling)")
                .Default(false);
            if (Symbols.EspressifDfs.Value)
            {
                Symbols.Pm.Value = true;
            }

            EspressifRegionProtection = this.Config<bool>("ESPRESSIF_REGION_PROTECTION")
                .Prompt("Enable region protection")
                .Default(true)
                .Help("Configure the MPU to disable access to invalid memory regions.");
            if (Symbols.EspressifRegionProtection.Value)
            {
                Symbols.ArchUseMpu.Value = true;
            }

            EspressifRunIram = this.Config<bool>("ESPRESSIF_RUN_IRAM")
                .Prompt("Run from IRAM")
                .Default(false)
                .Help("This loads all of NuttX inside IRAM. Used to test somewhat small\nimages that can fit entirely in IRAM.");

            EspressifEsptoolpyNoStub = this.Config<bool>("ESPRESSIF_ESPTOOLPY_NO_STUB")
                .Prompt("Disable download stub")
                .Default(false)
                .Help("The flasher tool sends a precompiled download stub first by default.\nThat stub allows things like compressed downloads and more.\nUsually you should not need to disable that feature.\nIt is only required to be disabled in certain scenarios when either\nSecure Boot V2 or Flash Encryption is enabled.");

            if (Symbols.DebugAssertions.Value)
            {
                EspressifHalAssertions = this.Config<bool>("ESPRESSIF_HAL_ASSERTIONS")
                    .Prompt("Enable HAL assertions")
                    .Default(true)
                    .Help("Enable the assertions implemented in the HAL. Otherwise, the assertions\nare replaced by empty macros.");
            }

            EspressifSocRtcMemSupported = this.Config<bool>("ESPRESSIF_SOC_RTC_MEM_SUPPORTED")
                .Default(false);

            if (EspressifDfs.Value)
            {
                DfsOptions = this.Add(new EspressifDfsOptionsMenu());
            }

            LogLevel = this.Add(new EspressifLogLevelMenu());

            BootloaderAndImageConfiguration = this.Add(new EspressifBootloaderAndImageConfigurationMenu());

            LpCoreLowPowerCoreCoprocessorConfiguration = this.Add(new EspressifLpCoreLowPowerCoreCoprocessorConfigurationMenu());

            PmConfiguration = this.Add(new EspressifPmConfigurationMenu());

            PeripheralSupport = this.Add(new EspressifPeripheralSupportMenu());

            if (Symbols.EspressifAnaCompr.Value)
            {
                AnalogComparatorConfiguration = this.Add(new EspressifAnalogComparatorConfigurationMenu());
            }

            if (Symbols.EspressifAdc.Value)
            {
                AdcConfiguration = this.Add(new EspressifAdcConfigurationMenu());
            }

            if (Symbols.EspressifEmac.Value)
            {
                EthernetConfiguration = this.Add(new EspressifEthernetConfigurationMenu());
            }

            if (Symbols.EspressifWifi.Value)
            {
                WiFiConfiguration = this.Add(new EspressifWiFiConfigurationMenu());
            }

            if (Symbols.EspressifBle.Value)
            {
                BleConfiguration = this.Add(new EspressifBleConfigurationMenu());
            }

            if (Symbols.EspressifUart.Value)
            {
                UartConfiguration = this.Add(new EspressifUartConfigurationMenu());
            }

            if (Symbols.EspressifTwai.Value)
            {
                TwaiDriverOptions = this.Add(new EspressifTwaiDriverOptionsMenu());
            }

            if (Symbols.EspressifSpi.Value)
            {
                SpiConfiguration = this.Add(new EspressifSpiConfigurationMenu());
            }

            InterruptConfiguration = this.Add(new EspressifInterruptConfigurationMenu());

            SpiFlashConfiguration = this.Add(new EspressifSpiFlashConfigurationMenu());

            if (Symbols.EspressifSpiflash.Value)
            {
                UserStorageMtdConfiguration = this.Add(new EspressifUserStorageMtdConfigurationMenu());
            }

            if (Symbols.EspressifRtc.Value)
            {
                RtcConfiguration = this.Add(new EspressifRtcConfigurationMenu());
            }

            if (Symbols.EspressifLedc.Value)
            {
                LedcConfiguration = this.Add(new EspressifLedcConfigurationMenu());
            }

            if (Symbols.EspressifTouch.Value)
            {
                TouchSensorConfiguration = this.Add(new EspressifTouchSensorConfigurationMenu());
            }

            if (Symbols.EspressifI2s.Value)
            {
                I2sConfiguration = this.Add(new EspressifI2sConfigurationMenu());
            }

            if (Symbols.EspressifI2c.Value)
            {
                I2cConfiguration = this.Add(new EspressifI2cConfigurationMenu());
            }

            if (Symbols.EspMcpwm.Value)
            {
                McpwmConfiguration = this.Add(new EspressifMcpwmConfigurationMenu());
            }

            if (Symbols.EspressifBrownoutDet.Value)
            {
                BrownoutDetectorConfiguration = this.Add(new EspressifBrownoutDetectorConfigurationMenu());
            }

            if (Symbols.EspressifTemp.Value)
            {
                InternalTemperatureSensorConfiguration = this.Add(new EspressifInternalTemperatureSensorConfigurationMenu());
            }
        }
    }
}

internal sealed class EspressifDfsOptionsMenu : Menu
{
    public enum EspressifMinCpuFreq { Value40, Value48, Value64, Value80, Value96, Value160, Value360, Value400 }
    public Choice<EspressifMinCpuFreq> SelectedEspressifMinCpuFreq { get; private set; } = null!;
    public Config<int> EspressifMaxCpuFreqMhz { get; private set; } = null!;
    public Config<int> EspressifMinCpuFreqMhz { get; private set; } = null!;

    internal EspressifDfsOptionsMenu() : base("Espressif DFS Options")
    {
        SelectedEspressifMinCpuFreq = this.Choice<EspressifMinCpuFreq>("ESPRESSIF_MIN_CPU_FREQ", choice =>
        {
            choice.Prompt("Minimum CPU frequency");
            choice.Default(EspressifMinCpuFreq.Value40, when: static () => Symbols.ArchChipEsp32p4.Value && Symbols.EspressifIdfEnvFpga.Value);
            choice.Default(EspressifMinCpuFreq.Value96, when: static () => Symbols.ArchChipEsp32h2.Value);
            choice.Default(EspressifMinCpuFreq.Value160, when: static () => Symbols.ArchChipEsp32c3.Value || Symbols.ArchChipEsp32c6.Value);
            choice.Default(EspressifMinCpuFreq.Value360, when: static () => Symbols.ArchChipEsp32p4.Value && Symbols.Esp32p4SelectsRevLessV3.Value);
            choice.Default(EspressifMinCpuFreq.Value400, when: static () => Symbols.ArchChipEsp32p4.Value && !Symbols.Esp32p4SelectsRevLessV3.Value);
            choice.Help("Minimum CPU frequency to be scale.");

            if (Symbols.ArchChipEsp32c3.Value || Symbols.ArchChipEsp32c6.Value || Symbols.ArchChipEsp32p4.Value)
            {
                choice.Option(EspressifMinCpuFreq.Value40, "ESPRESSIF_MIN_CPU_FREQ_40", "40 MHz")
                    .Help("Set the minimum CPU frequency to 40 MHz.");
            }

            if (Symbols.ArchChipEsp32h2.Value)
            {
                choice.Option(EspressifMinCpuFreq.Value48, "ESPRESSIF_MIN_CPU_FREQ_48", "48 MHz")
                    .Help("Set the minimum CPU frequency to 48 MHz.");
            }

            if (Symbols.ArchChipEsp32h2.Value)
            {
                choice.Option(EspressifMinCpuFreq.Value64, "ESPRESSIF_MIN_CPU_FREQ_64", "64 MHz")
                    .Help("Set the minimum CPU frequency to 64 MHz.");
            }

            if (Symbols.ArchChipEsp32c3.Value || Symbols.ArchChipEsp32c6.Value)
            {
                choice.Option(EspressifMinCpuFreq.Value80, "ESPRESSIF_MIN_CPU_FREQ_80", "80 MHz")
                    .Help("Set the minimum CPU frequency to 80 MHz.");
            }

            if (Symbols.ArchChipEsp32h2.Value)
            {
                choice.Option(EspressifMinCpuFreq.Value96, "ESPRESSIF_MIN_CPU_FREQ_96", "96 MHz")
                    .Help("Set the minimum CPU frequency to 96 MHz.");
            }

            if (Symbols.ArchChipEsp32c3.Value || Symbols.ArchChipEsp32c6.Value)
            {
                choice.Option(EspressifMinCpuFreq.Value160, "ESPRESSIF_MIN_CPU_FREQ_160", "160 MHz")
                    .Help("Set the minimum CPU frequency to 160 MHz.");
            }

            if (Symbols.ArchChipEsp32p4.Value && Symbols.Esp32p4SelectsRevLessV3.Value)
            {
                choice.Option(EspressifMinCpuFreq.Value360, "ESPRESSIF_MIN_CPU_FREQ_360", "360 MHz")
                    .Help("Set the minimum CPU frequency to 360 MHz.");
            }

            if (Symbols.ArchChipEsp32p4.Value && !Symbols.Esp32p4SelectsRevLessV3.Value)
            {
                choice.Option(EspressifMinCpuFreq.Value400, "ESPRESSIF_MIN_CPU_FREQ_400", "400 MHz")
                    .Help("Set the minimum CPU frequency to 400 MHz.");
            }
        });

        EspressifMaxCpuFreqMhz = this.Config<int>("ESPRESSIF_MAX_CPU_FREQ_MHZ")
            .Default(40, when: static () => Symbols.EspressifMaxCpuFreq40.Raw)
            .Default(48, when: static () => Symbols.EspressifMaxCpuFreq48.Raw)
            .Default(64, when: static () => Symbols.EspressifMaxCpuFreq64.Raw)
            .Default(80, when: static () => Symbols.EspressifMaxCpuFreq80.Raw)
            .Default(96, when: static () => Symbols.EspressifMaxCpuFreq96.Raw)
            .Default(160, when: static () => Symbols.EspressifMaxCpuFreq160.Raw)
            .Default(360, when: static () => Symbols.EspressifMaxCpuFreq360.Raw)
            .Default(400, when: static () => Symbols.EspressifMaxCpuFreq400.Raw);

        EspressifMinCpuFreqMhz = this.Config<int>("ESPRESSIF_MIN_CPU_FREQ_MHZ")
            .Default(40, when: () => SelectedEspressifMinCpuFreq.Is(EspressifMinCpuFreq.Value40))
            .Default(48, when: () => SelectedEspressifMinCpuFreq.Is(EspressifMinCpuFreq.Value48))
            .Default(64, when: () => SelectedEspressifMinCpuFreq.Is(EspressifMinCpuFreq.Value64))
            .Default(80, when: () => SelectedEspressifMinCpuFreq.Is(EspressifMinCpuFreq.Value80))
            .Default(96, when: () => SelectedEspressifMinCpuFreq.Is(EspressifMinCpuFreq.Value96))
            .Default(160, when: () => SelectedEspressifMinCpuFreq.Is(EspressifMinCpuFreq.Value160))
            .Default(360, when: () => SelectedEspressifMinCpuFreq.Is(EspressifMinCpuFreq.Value360))
            .Default(400, when: () => SelectedEspressifMinCpuFreq.Is(EspressifMinCpuFreq.Value400));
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

internal sealed class EspressifBootloaderAndImageConfigurationMenu : Menu
{
    public enum EspressifEsptoolTargetSlot { Primary, Secondary }
    public enum EspressifSecureFlashEncryptionMode { Development, Release }
    public Config<bool> EspressifSimpleBoot { get; private set; } = null!;
    public Config<bool> EspressifBootloaderMcuboot { get; private set; } = null!;
    public Config<string> EspressifMcubootVersion { get; private set; } = null!;
    public Choice<EspressifEsptoolTargetSlot> SelectedEspressifEsptoolTargetSlot { get; private set; } = null!;
    public Config<string> EspressifMcubootSignImageVersion { get; private set; } = null!;
    public Config<int> EspressifAppMcubootHeaderSize { get; private set; } = null!;
    public Config<bool> EspressifHaveOtaPartition { get; private set; } = null!;
    public Config<Hex> EspressifOtaPrimarySlotOffset { get; private set; } = null!;
    public Config<string> EspressifOtaPrimarySlotDevpath { get; private set; } = null!;
    public Config<Hex> EspressifOtaSecondarySlotOffset { get; private set; } = null!;
    public Config<string> EspressifOtaSecondarySlotDevpath { get; private set; } = null!;
    public Config<Hex> EspressifOtaSlotSize { get; private set; } = null!;
    public Config<Hex> EspressifOtaScratchOffset { get; private set; } = null!;
    public Config<Hex> EspressifOtaScratchSize { get; private set; } = null!;
    public Config<string> EspressifOtaScratchDevpath { get; private set; } = null!;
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
        if (!Symbols.EspressifBootloaderMcuboot.Value)
        {
            EspressifSimpleBoot = this.Config<bool>("ESPRESSIF_SIMPLE_BOOT")
                .Default(true);
        }

        EspressifBootloaderMcuboot = this.Config<bool>("ESPRESSIF_BOOTLOADER_MCUBOOT")
            .Prompt("Enable MCUboot-bootable format")
            .Help("Enables the Espressif port of MCUboot to be used as 2nd stage bootloader.");
        if (Symbols.EspressifBootloaderMcuboot.Value)
        {
            Symbols.EspressifHaveOtaPartition.Value = true;
        }

        if (EspressifBootloaderMcuboot.Value)
        {
            EspressifMcubootVersion = this.Config<string>("ESPRESSIF_MCUBOOT_VERSION")
                .Prompt("MCUboot version")
                .Default("8a07053d42e592c85cb35b79c4de1b7749943387");
        }

        if (Symbols.EspressifHaveOtaPartition.Value)
        {
            SelectedEspressifEsptoolTargetSlot = this.Choice<EspressifEsptoolTargetSlot>("ESPRESSIF_ESPTOOL_TARGET_SLOT", choice =>
            {
                choice.Prompt("Target slot for image flashing");
                choice.Default(EspressifEsptoolTargetSlot.Primary);
                choice.Help("Slot to which ESPTOOL will flash the generated binary image.");

                choice.Option(EspressifEsptoolTargetSlot.Primary, "ESPRESSIF_ESPTOOL_TARGET_PRIMARY", "Application image primary slot")
                    .Help("This assumes that the generated image is already pre-validated.\nThis is the recommended option for the initial stages of the\napplication firmware image development.");

                choice.Option(EspressifEsptoolTargetSlot.Secondary, "ESPRESSIF_ESPTOOL_TARGET_SECONDARY", "Application image secondary slot")
                    .Help("The application needs to confirm the generated image as valid,\notherwise the bootloader may consider it invalid and perform the\nrollback of the update after a reset.\nThis is the choice most suitable for the development and verification\nof a secure firmware update workflow.");
            });
        }

        if (EspressifBootloaderMcuboot.Value)
        {
            EspressifMcubootSignImageVersion = this.Config<string>("ESPRESSIF_MCUBOOT_SIGN_IMAGE_VERSION")
                .Prompt("Sign image version")
                .Default("1.0.0");
        }

        if (EspressifBootloaderMcuboot.Value)
        {
            EspressifAppMcubootHeaderSize = this.Config<int>("ESPRESSIF_APP_MCUBOOT_HEADER_SIZE")
                .Prompt("Application image header size (in bytes)")
                .Default(32);
        }

        EspressifHaveOtaPartition = this.Config<bool>("ESPRESSIF_HAVE_OTA_PARTITION")
            .Default(false);

        if (EspressifHaveOtaPartition.Value)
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
                .Default(static () => RuleValue.From("0x170000"));

            EspressifOtaSecondarySlotDevpath = this.Config<string>("ESPRESSIF_OTA_SECONDARY_SLOT_DEVPATH")
                .Prompt("Application image secondary slot device path")
                .Default("/dev/ota1");

            EspressifOtaSlotSize = this.Config<Hex>("ESPRESSIF_OTA_SLOT_SIZE")
                .Prompt("Application image slot size (in bytes)")
                .Default(static () => RuleValue.From("0x150000"));

            EspressifOtaScratchOffset = this.Config<Hex>("ESPRESSIF_OTA_SCRATCH_OFFSET")
                .Prompt("Scratch partition offset")
                .Default(static () => RuleValue.From("0x2C0000"));

            EspressifOtaScratchSize = this.Config<Hex>("ESPRESSIF_OTA_SCRATCH_SIZE")
                .Prompt("Scratch partition size")
                .Default(static () => RuleValue.From("0x40000"));

            EspressifOtaScratchDevpath = this.Config<string>("ESPRESSIF_OTA_SCRATCH_DEVPATH")
                .Prompt("Scratch partition device path")
                .Default("/dev/otascratch");
        }

        if (EspressifBootloaderMcuboot.Value)
        {
            EspressifSecureFlashEncEnabled = this.Config<bool>("ESPRESSIF_SECURE_FLASH_ENC_ENABLED")
                .Prompt("Enable Flash Encryption on boot (READ DOCS FIRST)")
                .Default(false)
                .Help("If this option is set, flash contents will be encrypted by the bootloader on first boot.\n\nNote: After first boot, the system will be permanently encrypted. Re-flashing an encrypted\nsystem is complicated and not always possible.\n\nRead https://docs.espressif.com/projects/esp-idf/en/latest/security/flash-encryption.html\nbefore enabling.\n\nNote: enabling this option will automatically select ESPRESSIF_EFUSE and ESPRESSIF_EFUSE_VIRTUAL,\nas a mean to avoid accidental burning of the E-Fuses.");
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
                        .Help("Append --encrypt to esptool.py write_flash command.\n\nThis option is useful when the device already has a flash encryption key,\nand the user wants to simply flash a new firmware to it, using the key already present.\nIt requires that the DEVELOPMENT mode is set. It is not possible to reflash in RELEASE mode.");
                }
            }
        }
    }
}

internal sealed class EspressifLpCoreLowPowerCoreCoprocessorConfigurationMenu : Menu
{
    public enum EspressifUlpWakeupSource { HpCpu, LpUart, LpIo, LpTimer }
    public enum EspressifUlpWakeupLpuartMode { ActiveEdgeThresholdMode, FifoThresholdMode, StartBitMode, CharSeqMode }
    public Config<bool> EspressifUseLpCore { get; private set; } = null!;
    public Config<int> EspressifUlpCoprocReserveMemSize { get; private set; } = null!;
    public Config<int> EspressifUlpSharedMemSize { get; private set; } = null!;
    public Config<bool> EspressifUlpEnableUbsan { get; private set; } = null!;
    public Choice<EspressifUlpWakeupSource> SelectedEspressifUlpWakeupSource { get; private set; } = null!;
    public EspressifUlpWakeupLpIoSourcesMenu UlpWakeupLpIoSources { get; private set; } = null!;
    public Config<int> EspressifUlpWakeupSleepDurationUs { get; private set; } = null!;
    public Choice<EspressifUlpWakeupLpuartMode> SelectedEspressifUlpWakeupLpuartMode { get; private set; } = null!;
    public Config<int> EspressifUlpWakeupLpuartActiveEdgeThreshold { get; private set; } = null!;
    public Config<int> EspressifUlpWakeupLpuartFifoThreshold { get; private set; } = null!;
    public Config<string> EspressifUlpWakeupLpuartCharSeq { get; private set; } = null!;

    internal EspressifLpCoreLowPowerCoreCoprocessorConfigurationMenu() : base("LP Core (Low-power core) Coprocessor Configuration")
    {
        if (Symbols.ArchChipEsp32c6.Value || Symbols.ArchChipEsp32p4.Value)
        {
            EspressifUseLpCore = this.Config<bool>("ESPRESSIF_USE_LP_CORE")
                .Prompt("Enable LP Coprocessor")
                .Help("Enable LP core (Low-power core) coprocessor");
        }

        if (EspressifUseLpCore.Value)
        {
            EspressifUlpCoprocReserveMemSize = this.Config<int>("ESPRESSIF_ULP_COPROC_RESERVE_MEM_SIZE")
                .Prompt("RTC slow memory reserved for coprocessor")
                .Default(4096)
                .Range(static () => RuleValue.From("32"), static () => RuleValue.From("16352"))
                .Help("Bytes of memory to reserve for ULP Co-processor firmware & data.\nData is reserved at the beginning of RTC slow memory.");

            EspressifUlpSharedMemSize = this.Config<int>("ESPRESSIF_ULP_SHARED_MEM_SIZE")
                .Prompt("Size of the shared memory for ULP core")
                .Default(16)
                .Help("Size of the shared memory defined in bytes.");

            if (Symbols.DebugSymbols.Value)
            {
                EspressifUlpEnableUbsan = this.Config<bool>("ESPRESSIF_ULP_ENABLE_UBSAN")
                    .Prompt("Enable UBSan (undefined behavior sanitizer) for LP core application")
                    .Default(false)
                    .Help("LP core supports limited set of HW exceptions. This can be overcome\nby enabling undefined behavior sanitizer for LP core application to catch some errors.\nBut note that it will increase code size significantly and it can happen that\napplication will not fit into RTC RAM");
            }

            SelectedEspressifUlpWakeupSource = this.Choice<EspressifUlpWakeupSource>("ESPRESSIF_ULP_WAKEUP_SOURCE", choice =>
            {
                choice.Prompt("LP Coprocessor wakeup source");
                choice.Default(EspressifUlpWakeupSource.HpCpu);

                choice.Option(EspressifUlpWakeupSource.HpCpu, "ESPRESSIF_ULP_WAKEUP_HP_CPU", "Wakeup by HP core");

                if (Symbols.EspressifLpUart.Value)
                {
                    choice.Option(EspressifUlpWakeupSource.LpUart, "ESPRESSIF_ULP_WAKEUP_LP_UART", "Wakeup by LP UART RX");
                }

                choice.Option(EspressifUlpWakeupSource.LpIo, "ESPRESSIF_ULP_WAKEUP_LP_IO", "Wakeup by LP IO interrupt");

                choice.Option(EspressifUlpWakeupSource.LpTimer, "ESPRESSIF_ULP_WAKEUP_LP_TIMER", "Wakeup by LP timer");
            });

            if (SelectedEspressifUlpWakeupSource.Is(EspressifUlpWakeupSource.LpIo))
            {
                UlpWakeupLpIoSources = this.Add(new EspressifUlpWakeupLpIoSourcesMenu());
            }

            if (SelectedEspressifUlpWakeupSource.Is(EspressifUlpWakeupSource.LpTimer))
            {
                EspressifUlpWakeupSleepDurationUs = this.Config<int>("ESPRESSIF_ULP_WAKEUP_SLEEP_DURATION_US")
                    .Prompt("Sleep duration of LP Coprocessor in us")
                    .Default(1000000);
            }

            if (SelectedEspressifUlpWakeupSource.Is(EspressifUlpWakeupSource.LpUart))
            {
                SelectedEspressifUlpWakeupLpuartMode = this.Choice<EspressifUlpWakeupLpuartMode>("ESPRESSIF_ULP_WAKEUP_LPUART_MODE", choice =>
                {
                    choice.Prompt("LP Coprocessor UART Wakeup Mode");
                    choice.Default(EspressifUlpWakeupLpuartMode.StartBitMode);

                    choice.Option(EspressifUlpWakeupLpuartMode.ActiveEdgeThresholdMode, "ESPRESSIF_ULP_WAKEUP_LPUART_ACTIVE_EDGE_THRESHOLD_MODE", "Wake-up triggered by active edge threshold");

                    choice.Option(EspressifUlpWakeupLpuartMode.FifoThresholdMode, "ESPRESSIF_ULP_WAKEUP_LPUART_FIFO_THRESHOLD_MODE", "Wake-up triggered by the number of bytes received in the RX FIFO");

                    choice.Option(EspressifUlpWakeupLpuartMode.StartBitMode, "ESPRESSIF_ULP_WAKEUP_LPUART_START_BIT_MODE", "Wake-up triggered by the detection of a start bit");

                    choice.Option(EspressifUlpWakeupLpuartMode.CharSeqMode, "ESPRESSIF_ULP_WAKEUP_LPUART_CHAR_SEQ_MODE", "Wake-up triggered by detecting a specific character sequence");
                });
            }

            if (SelectedEspressifUlpWakeupLpuartMode.Is(EspressifUlpWakeupLpuartMode.ActiveEdgeThresholdMode))
            {
                EspressifUlpWakeupLpuartActiveEdgeThreshold = this.Config<int>("ESPRESSIF_ULP_WAKEUP_LPUART_ACTIVE_EDGE_THRESHOLD")
                    .Prompt("Number of RXD edge changes to to trigger wake-up")
                    .Default(3);
            }

            if (SelectedEspressifUlpWakeupLpuartMode.Is(EspressifUlpWakeupLpuartMode.FifoThresholdMode))
            {
                EspressifUlpWakeupLpuartFifoThreshold = this.Config<int>("ESPRESSIF_ULP_WAKEUP_LPUART_FIFO_THRESHOLD")
                    .Prompt("Number of bytes needed to receive in the RX FIFO to trigger wake-up")
                    .Default(8);
            }

            if (SelectedEspressifUlpWakeupLpuartMode.Is(EspressifUlpWakeupLpuartMode.CharSeqMode))
            {
                EspressifUlpWakeupLpuartCharSeq = this.Config<string>("ESPRESSIF_ULP_WAKEUP_LPUART_CHAR_SEQ")
                    .Prompt("Character sequence to trigger wake-up")
                    .Default("esp");
            }
        }
    }
}

internal sealed class EspressifPmConfigurationMenu : Menu
{
    public Config<bool> EspressifAutoSleep { get; private set; } = null!;
    public Config<bool> EspressifRetentionHeap { get; private set; } = null!;
    public Config<bool> PmExt1Wakeup { get; private set; } = null!;
    public EspressifPmExt1WakeupSourcesMenu PmExt1WakeupSources { get; private set; } = null!;
    public Config<bool> PmUlpWakeup { get; private set; } = null!;
    public Config<bool> PmGpioWakeup { get; private set; } = null!;
    public EspressifPmGpioWakeupSourcesMenu PmGpioWakeupSources { get; private set; } = null!;
    public Config<bool> PmUartWakeup { get; private set; } = null!;
    public EspressifPmUartWakeupSourcesMenu PmUartWakeupSources { get; private set; } = null!;
    public Config<bool> PmTouchWakeup { get; private set; } = null!;
    public Config<int> PmAlarmSec { get; private set; } = null!;
    public Config<int> PmAlarmNsec { get; private set; } = null!;
    public Config<int> PmSleepWakeupSec { get; private set; } = null!;
    public Config<int> PmSleepWakeupNsec { get; private set; } = null!;

    internal EspressifPmConfigurationMenu() : base("PM Configuration")
    {
        EspressifAutoSleep = this.Config<bool>("ESPRESSIF_AUTO_SLEEP")
            .Prompt("Auto-sleep")
            .Default(false)
            .Help("Enable Auto-sleep");
        if (Symbols.EspressifAutoSleep.Value)
        {
            Symbols.Pm.Value = true;
            Symbols.EspressifHrTimer.Value = true;
            if (Symbols.ArchChipEsp32c3.Value)
            {
                Symbols.ArchHaveExtraHeaps.Value = true;
            }
            if (Symbols.ArchChipEsp32c3.Value)
            {
                Symbols.EspressifRetentionHeap.Value = true;
            }
            Symbols.SchedTickless.Value = true;
        }

        if (Symbols.ArchChipEsp32c3.Value)
        {
            EspressifRetentionHeap = this.Config<bool>("ESPRESSIF_RETENTION_HEAP")
                .Prompt("Use retention memory as a separate heap")
                .Default(false);
        }

        if (Symbols.Pm.Value)
        {
            if (!Symbols.ArchChipEsp32c3.Value)
            {
                PmExt1Wakeup = this.Config<bool>("PM_EXT1_WAKEUP")
                    .Prompt("PM EXT1 Wakeup")
                    .Default(false)
                    .Help("Enable EXT1 wakeup functionality.\nThis allows the system to wake up from PM_STANDBY or PM_SLEEP\nwhen a GPIO pin configured as an EXT1 wakeup source is triggered.");
            }

            if (PmExt1Wakeup.Value)
            {
                PmExt1WakeupSources = this.Add(new EspressifPmExt1WakeupSourcesMenu());
            }

            if (Symbols.EspressifUseLpCore.Value)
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

            if (Symbols.EspressifUart0.Value || Symbols.EspressifUart1.Value)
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

            if (Symbols.EspressifTouch.Value)
            {
                PmTouchWakeup = this.Config<bool>("PM_TOUCH_WAKEUP")
                    .Prompt("PM Touch Wakeup")
                    .Default(false)
                    .Help("Enable touch sensor wakeup functionality.\nThis allows the system to wake up from PM_STANDBY or PM_SLEEP");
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

internal sealed class EspressifPeripheralSupportMenu : Menu
{
    public Config<bool> EspressifRtc { get; private set; } = null!;
    public Config<bool> EspressifUart { get; private set; } = null!;
    public Config<bool> EspressifLpUart { get; private set; } = null!;
    public Config<bool> EspressifUart0 { get; private set; } = null!;
    public Config<bool> EspressifUart1 { get; private set; } = null!;
    public Config<bool> EspressifLpUart0 { get; private set; } = null!;
    public Config<bool> EspressifTwai { get; private set; } = null!;
    public Config<bool> EspressifTwai0 { get; private set; } = null!;
    public Config<bool> EspressifTwai1 { get; private set; } = null!;
    public Config<bool> EspressifUsbserial { get; private set; } = null!;
    public Config<bool> EspressifDedicatedGpio { get; private set; } = null!;
    public Config<bool> EspressifGpioIrq { get; private set; } = null!;
    public Config<bool> EspressifRtcioIrq { get; private set; } = null!;
    public Config<bool> EspressifLedc { get; private set; } = null!;
    public Config<bool> EspressifShaAccelerator { get; private set; } = null!;
    public Config<bool> EspressifAesAccelerator { get; private set; } = null!;
    public Config<bool> EspressifTouch { get; private set; } = null!;
    public Config<bool> EspressifAnaCompr { get; private set; } = null!;
    public Config<bool> EspressifAnaCompr0 { get; private set; } = null!;
    public Config<bool> EspressifAnaCompr1 { get; private set; } = null!;
    public Config<bool> EspressifLpMailbox { get; private set; } = null!;
    public Config<bool> EspressifAdc { get; private set; } = null!;
    public Config<bool> EspressifAdc1 { get; private set; } = null!;
    public Config<bool> EspressifAdc1UseLp { get; private set; } = null!;
    public Config<bool> EspressifAdc2 { get; private set; } = null!;
    public Config<bool> EspressifI2s { get; private set; } = null!;
    public Config<bool> EspressifI2s0 { get; private set; } = null!;
    public Config<bool> EspressifI2c { get; private set; } = null!;
    public Config<bool> EspressifLpi2c { get; private set; } = null!;
    public Config<bool> EspressifI2cPeriphMasterMode { get; private set; } = null!;
    public Config<bool> EspressifI2cPeriphSlaveMode { get; private set; } = null!;
    public Config<bool> EspressifI2c0 { get; private set; } = null!;
    public Config<bool> EspressifI2c1 { get; private set; } = null!;
    public Config<bool> EspressifLpI2c0 { get; private set; } = null!;
    public Config<bool> EspressifI2cBitbang { get; private set; } = null!;
    public Config<bool> EspressifSpi { get; private set; } = null!;
    public Config<bool> EspressifSpiSlave { get; private set; } = null!;
    public Config<bool> EspressifSpiPeriph { get; private set; } = null!;
    public Config<bool> EspressifSpi2 { get; private set; } = null!;
    public Config<bool> EspressifSpi3 { get; private set; } = null!;
    public Config<bool> EspressifLpspi0 { get; private set; } = null!;
    public Config<bool> EspressifSpiBitbang { get; private set; } = null!;
    public Config<bool> EspressifSpiflash { get; private set; } = null!;
    public Config<bool> EspressifDma { get; private set; } = null!;
    public Config<bool> EspressifEfuse { get; private set; } = null!;
    public Config<bool> EspressifEfuseVirtual { get; private set; } = null!;
    public Config<bool> EspressifEfuseVirtualKeepInFlash { get; private set; } = null!;
    public Config<Hex> EspressifEfuseVirtualKeepInFlashOffset { get; private set; } = null!;
    public Config<Hex> EspressifEfuseVirtualKeepInFlashSize { get; private set; } = null!;
    public Config<bool> EspressifHrTimer { get; private set; } = null!;
    public Config<bool> EspressifWdt { get; private set; } = null!;
    public Config<bool> EspressifMwdt0 { get; private set; } = null!;
    public Config<bool> EspressifMwdt1 { get; private set; } = null!;
    public Config<bool> EspressifRwdt { get; private set; } = null!;
    public Config<bool> EspressifXtwdt { get; private set; } = null!;
    public Config<int> EspressifXtwdtTimeout { get; private set; } = null!;
    public Config<bool> EspressifXtwdtBackupClkEnable { get; private set; } = null!;
    public Config<bool> EspressifBrownoutDet { get; private set; } = null!;
    public Config<bool> EspRmt { get; private set; } = null!;
    public Config<bool> RmtLoopTestMode { get; private set; } = null!;
    public Config<int> RmtDefaultRxBufferSize { get; private set; } = null!;
    public Config<bool> EspSdm { get; private set; } = null!;
    public Config<bool> EspressifTemp { get; private set; } = null!;
    public Config<bool> EspressifWireless { get; private set; } = null!;
    public Config<bool> EspressifWifi { get; private set; } = null!;
    public Config<bool> EspressifBle { get; private set; } = null!;
    public Config<bool> EspressifEmac { get; private set; } = null!;
    public Config<bool> EspCoexSwCoexistEnable { get; private set; } = null!;
    public Config<bool> EspressifWifiBtCoexist { get; private set; } = null!;
    public Config<bool> EspMcpwm { get; private set; } = null!;
    public Config<bool> EspPcnt { get; private set; } = null!;
    public EspressifPulseCounterPcntConfigurationMenu PulseCounterPcntConfiguration { get; private set; } = null!;

    internal EspressifPeripheralSupportMenu() : base("Peripheral Support")
    {
        EspressifRtc = this.Config<bool>("ESPRESSIF_RTC")
            .Prompt("Real Time Clock (RTC)")
            .Default(true);

        EspressifUart = this.Config<bool>("ESPRESSIF_UART")
            .Default(false);

        EspressifLpUart = this.Config<bool>("ESPRESSIF_LP_UART")
            .Default(false);

        EspressifUart0 = this.Config<bool>("ESPRESSIF_UART0")
            .Prompt("UART0")
            .Default(true);
        if (Symbols.EspressifUart0.Value)
        {
            Symbols.EspressifUart.Value = true;
            Symbols.Uart0Serialdriver.Value = true;
            Symbols.ArchHaveSerialTermios.Value = true;
        }

        EspressifUart1 = this.Config<bool>("ESPRESSIF_UART1")
            .Prompt("UART1")
            .Default(false);
        if (Symbols.EspressifUart1.Value)
        {
            Symbols.EspressifUart.Value = true;
            Symbols.Uart1Serialdriver.Value = true;
            Symbols.ArchHaveSerialTermios.Value = true;
        }

        if (Symbols.ArchChipEsp32c6.Value || Symbols.ArchChipEsp32p4.Value)
        {
            EspressifLpUart0 = this.Config<bool>("ESPRESSIF_LP_UART0")
                .Prompt("LP UART0")
                .Default(false);
            if (Symbols.EspressifLpUart0.Value)
            {
                Symbols.EspressifUart.Value = true;
                Symbols.EspressifLpUart.Value = true;
                Symbols.Lpuart0Serialdriver.Value = true;
                Symbols.ArchHaveSerialTermios.Value = true;
            }
        }

        EspressifTwai = this.Config<bool>("ESPRESSIF_TWAI")
            .Default(false);

        EspressifTwai0 = this.Config<bool>("ESPRESSIF_TWAI0")
            .Prompt("TWAI0 (CAN)")
            .Default(false);
        if (Symbols.EspressifTwai0.Value)
        {
            Symbols.EspressifTwai.Value = true;
            Symbols.ArchHaveCanErrors.Value = true;
            Symbols.Can.Value = true;
        }

        if (Symbols.ArchChipEsp32c6.Value || Symbols.ArchChipEsp32p4.Value)
        {
            EspressifTwai1 = this.Config<bool>("ESPRESSIF_TWAI1")
                .Prompt("TWAI1 (CAN)")
                .Default(false);
            if (Symbols.EspressifTwai1.Value)
            {
                Symbols.EspressifTwai.Value = true;
                Symbols.ArchHaveCanErrors.Value = true;
                Symbols.Can.Value = true;
            }
        }

        EspressifUsbserial = this.Config<bool>("ESPRESSIF_USBSERIAL")
            .Prompt("USB-Serial-JTAG Driver")
            .Default(false);
        if (Symbols.EspressifUsbserial.Value)
        {
            if (Symbols.ArchChipEsp32c3.Value)
            {
                Symbols.EspressifEsptoolpyNoStub.Value = true;
            }
            Symbols.OtherUartSerialdriver.Value = true;
            Symbols.ArchHaveSerialTermios.Value = true;
        }

        EspressifDedicatedGpio = this.Config<bool>("ESPRESSIF_DEDICATED_GPIO")
            .Prompt("Dedicated GPIO")
            .Default(false)
            .Help("Enable dedicated GPIO support for faster response time.\nDedicated GPIO is suitable for faster response times required\napplications like simulate serial/parallel interfaces in a bit-banging way.\nIt can work as pin grouping and you can use any pin up to 8 pins for\ninput and 8 pins for output for dedicated gpio in total.");

        EspressifGpioIrq = this.Config<bool>("ESPRESSIF_GPIO_IRQ")
            .Prompt("GPIO pin interrupts")
            .Default(false)
            .Help("Enable support for interrupting GPIO pins");

        if (Symbols.ArchChipEsp32c3.Value)
        {
            EspressifRtcioIrq = this.Config<bool>("ESPRESSIF_RTCIO_IRQ")
                .Prompt("RTC IO interrupts")
                .Default(false)
                .Help("Enable support for RTC peripherals interrupts.");
        }

        EspressifLedc = this.Config<bool>("ESPRESSIF_LEDC")
            .Prompt("LEDC (PWM)")
            .Default(false);
        if (Symbols.EspressifLedc.Value)
        {
            Symbols.Pwm.Value = true;
        }

        EspressifShaAccelerator = this.Config<bool>("ESPRESSIF_SHA_ACCELERATOR")
            .Prompt("SHA Accelerator")
            .Default(false)
            .Help("Enable SHA accelerator support.");

        EspressifAesAccelerator = this.Config<bool>("ESPRESSIF_AES_ACCELERATOR")
            .Prompt("AES Accelerator")
            .Default(false)
            .Help("Enable AES accelerator support.");

        if (Symbols.ArchChipEsp32p4.Value)
        {
            EspressifTouch = this.Config<bool>("ESPRESSIF_TOUCH")
                .Prompt("Touch sensor")
                .Default(false)
                .Help("Enable touch sensor support.");
        }

        EspressifAnaCompr = this.Config<bool>("ESPRESSIF_ANA_COMPR")
            .Default(false);
        if (Symbols.EspressifAnaCompr.Value)
        {
            Symbols.Comp.Value = true;
            Symbols.Analog.Value = true;
        }

        if (Symbols.ArchChipEsp32h2.Value || Symbols.ArchChipEsp32p4.Value)
        {
            EspressifAnaCompr0 = this.Config<bool>("ESPRESSIF_ANA_COMPR0")
                .Prompt("Analog comparator 0")
                .Default(false)
                .Help("Enable analog comparator unit 0.");
            if (Symbols.EspressifAnaCompr0.Value)
            {
                Symbols.EspressifAnaCompr.Value = true;
            }
        }

        if (Symbols.ArchChipEsp32p4.Value)
        {
            EspressifAnaCompr1 = this.Config<bool>("ESPRESSIF_ANA_COMPR1")
                .Prompt("Analog comparator 1")
                .Default(false)
                .Help("Enable analog comparator unit 1.");
            if (Symbols.EspressifAnaCompr1.Value)
            {
                Symbols.EspressifAnaCompr.Value = true;
            }
        }

        if (Symbols.ArchChipEsp32p4.Value && Symbols.EspressifUseLpCore.Value)
        {
            EspressifLpMailbox = this.Config<bool>("ESPRESSIF_LP_MAILBOX")
                .Prompt("LP Mailbox")
                .Default(false)
                .Help("Enable lp mailbox support for data passing between cores.");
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

            if (EspressifAdc1.Value && Symbols.ArchChipEsp32p4.Value)
            {
                EspressifAdc1UseLp = this.Config<bool>("ESPRESSIF_ADC_1_USE_LP")
                    .Default(false)
                    .Prompt("Use ADC 1 as LP ADC");
            }

            if (Symbols.ArchChipEsp32p4.Value)
            {
                EspressifAdc2 = this.Config<bool>("ESPRESSIF_ADC_2")
                    .Default(false)
                    .Prompt("Enable SAR ADC 2");
            }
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
            Symbols.EspressifDma.Value = true;
            Symbols.EspressifGpioIrq.Value = true;
            Symbols.SchedHpwork.Value = true;
        }

        EspressifI2c = this.Config<bool>("ESPRESSIF_I2C")
            .Default(false);

        EspressifLpi2c = this.Config<bool>("ESPRESSIF_LPI2C")
            .Default(false);

        if (Symbols.EspressifI2c0MasterMode.Value || Symbols.EspressifI2c1MasterMode.Value || Symbols.EspressifLpI2c0.Value)
        {
            EspressifI2cPeriphMasterMode = this.Config<bool>("ESPRESSIF_I2C_PERIPH_MASTER_MODE")
                .Default(false);
        }

        if (Symbols.EspressifI2c0SlaveMode.Value || Symbols.EspressifI2c1SlaveMode.Value)
        {
            EspressifI2cPeriphSlaveMode = this.Config<bool>("ESPRESSIF_I2C_PERIPH_SLAVE_MODE")
                .Default(false);
        }

        EspressifI2c0 = this.Config<bool>("ESPRESSIF_I2C0")
            .Prompt("I2C 0")
            .Default(false);
        if (Symbols.EspressifI2c0.Value)
        {
            Symbols.EspressifI2c.Value = true;
            Symbols.I2c.Value = true;
        }

        if (Symbols.ArchChipEsp32h2.Value || Symbols.ArchChipEsp32p4.Value)
        {
            EspressifI2c1 = this.Config<bool>("ESPRESSIF_I2C1")
                .Prompt("I2C 1")
                .Default(false);
            if (Symbols.EspressifI2c1.Value)
            {
                Symbols.EspressifI2c.Value = true;
                Symbols.I2c.Value = true;
            }
        }

        if (Symbols.ArchChipEsp32c6.Value || Symbols.ArchChipEsp32p4.Value)
        {
            EspressifLpI2c0 = this.Config<bool>("ESPRESSIF_LP_I2C0")
                .Prompt("LP I2C 0")
                .Default(false);
            if (Symbols.EspressifLpI2c0.Value)
            {
                Symbols.EspressifI2c.Value = true;
                Symbols.EspressifLpi2c.Value = true;
                Symbols.EspressifI2cPeriphMasterMode.Value = true;
                Symbols.I2c.Value = true;
            }
        }

        EspressifI2cBitbang = this.Config<bool>("ESPRESSIF_I2C_BITBANG")
            .Prompt("I2C Bitbang")
            .Default(false)
            .Help("Software implemented I2C peripheral with GPIOs. Suggested to use if I2C peripherals are already in use.");
        if (Symbols.EspressifI2cBitbang.Value)
        {
            Symbols.I2cBitbang.Value = true;
            Symbols.EspressifI2c.Value = true;
            Symbols.I2c.Value = true;
            Symbols.I2cBitbang.Value = true;
        }

        EspressifSpi = this.Config<bool>("ESPRESSIF_SPI")
            .Default(false);

        EspressifSpiSlave = this.Config<bool>("ESPRESSIF_SPI_SLAVE")
            .Default(false);

        if (Symbols.EspressifSpi2.Value || Symbols.EspressifSpi3.Value || Symbols.EspressifLpspi0.Value)
        {
            EspressifSpiPeriph = this.Config<bool>("ESPRESSIF_SPI_PERIPH")
                .Default(false);
        }

        EspressifSpi2 = this.Config<bool>("ESPRESSIF_SPI2")
            .Prompt("SPI 2")
            .Default(false);
        if (Symbols.EspressifSpi2.Value)
        {
            Symbols.EspressifSpi.Value = true;
            Symbols.Spi.Value = true;
            Symbols.EspressifSpiPeriph.Value = true;
        }

        if (Symbols.ArchChipEsp32p4.Value)
        {
            EspressifSpi3 = this.Config<bool>("ESPRESSIF_SPI3")
                .Prompt("SPI 3")
                .Default(false);
            if (Symbols.EspressifSpi3.Value)
            {
                Symbols.EspressifSpi.Value = true;
                Symbols.Spi.Value = true;
                Symbols.EspressifSpiPeriph.Value = true;
            }
        }

        if (Symbols.ArchChipEsp32p4.Value)
        {
            EspressifLpspi0 = this.Config<bool>("ESPRESSIF_LPSPI0")
                .Prompt("LP SPI0")
                .Default(false);
            if (Symbols.EspressifLpspi0.Value)
            {
                Symbols.EspressifSpi.Value = true;
                Symbols.Spi.Value = true;
                Symbols.EspressifSpiPeriph.Value = true;
            }
        }

        EspressifSpiBitbang = this.Config<bool>("ESPRESSIF_SPI_BITBANG")
            .Prompt("SPI Bitbang")
            .Default(false)
            .Help("Software implemented SPI peripheral with GPIOs. Suggested to use if SPI peripheral is already in use.");
        if (Symbols.EspressifSpiBitbang.Value)
        {
            Symbols.EspressifSpi.Value = true;
            Symbols.Spi.Value = true;
            Symbols.SpiBitbang.Value = true;
        }

        EspressifSpiflash = this.Config<bool>("ESPRESSIF_SPIFLASH")
            .Prompt("SPI Flash (User Storage)")
            .Default(false)
            .Help("Enable SPI Flash driver for general storage support. This allows\nmounting an MTD partition at a configurable region in flash.");

        EspressifDma = this.Config<bool>("ESPRESSIF_DMA")
            .Prompt("General DMA (GDMA)")
            .Default(false);
        if (Symbols.EspressifDma.Value)
        {
            Symbols.ArchDma.Value = true;
        }

        EspressifEfuse = this.Config<bool>("ESPRESSIF_EFUSE")
            .Prompt("E-Fuse support")
            .Default(false)
            .Help("Enable efuse support.");
        if (Symbols.EspressifEfuse.Value)
        {
            Symbols.Efuse.Value = true;
        }

        if (EspressifEfuse.Value)
        {
            EspressifEfuseVirtual = this.Config<bool>("ESPRESSIF_EFUSE_VIRTUAL")
                .Prompt("Virtual E-Fuses support")
                .Default(true)
                .Help("Enable virtual E-Fuse support to simulate E-Fuse operations in RAM.\nChanges will be reverted each reboot unless enabling ESPRESSIF_EFUSE_VIRTUAL_KEEP_IN_FLASH.");
        }

        if (EspressifEfuseVirtual.Value)
        {
            EspressifEfuseVirtualKeepInFlash = this.Config<bool>("ESPRESSIF_EFUSE_VIRTUAL_KEEP_IN_FLASH")
                .Prompt("Keep E-Fuses in flash")
                .Default(true)
                .Help("In addition to the \"Virtual E-Fuses support\" option, this option just adds\na feature to keep E-Fuses after reboots in flash memory.\n\nDuring startup, the E-Fuses are copied from flash or,\nin case if flash is empty, from real E-Fuse to RAM and then update flash.\nThis mode is useful when need to keep changes after reboots (testing secure_boot,\nflash_encryption or using MCUBoot + encryption).");
        }

        if (EspressifEfuseVirtualKeepInFlash.Value)
        {
            if (EspressifEfuseVirtualKeepInFlash.Value)
            {
                EspressifEfuseVirtualKeepInFlashOffset = this.Config<Hex>("ESPRESSIF_EFUSE_VIRTUAL_KEEP_IN_FLASH_OFFSET")
                    .Prompt("E-Fuses offset in flash")
                    .Default(static () => RuleValue.From("0x10000"), when: static () => Symbols.EspressifBootloaderMcuboot.Value)
                    .Default(static () => RuleValue.From("0x250000"), when: static () => !Symbols.EspressifBootloaderMcuboot.Value)
                    .Help("Offset in flash where the E-Fuses will be stored when using the \"E-Fuses size to keep in flash\" option.");
            }

            if (EspressifEfuseVirtualKeepInFlash.Value)
            {
                EspressifEfuseVirtualKeepInFlashSize = this.Config<Hex>("ESPRESSIF_EFUSE_VIRTUAL_KEEP_IN_FLASH_SIZE")
                    .Prompt("E-Fuses size to keep in flash")
                    .Default(static () => RuleValue.From("0x2000"))
                    .Help("Size of E-Fuse region to keep in flash.");
            }
        }

        EspressifHrTimer = this.Config<bool>("ESPRESSIF_HR_TIMER")
            .Default(static () => Symbols.RtcDriver.Value)
            .Help("A high-resolution hardware timer for supporting the management of\nkernel events.\nThe HR Timer is built on top of the System Timer (SYSTIMER) peripheral.\nTimer callbacks are dispatched from a high-priority kernel task.");

        EspressifWdt = this.Config<bool>("ESPRESSIF_WDT")
            .Default(false);
        if (Symbols.EspressifWdt.Value)
        {
            Symbols.Watchdog.Value = true;
        }

        EspressifMwdt0 = this.Config<bool>("ESPRESSIF_MWDT0")
            .Prompt("Main System Watchdog Timer (Group 0)")
            .Default(false)
            .Help("Includes MWDT0. This watchdog timer is part of the Group 0\ntimer submodule.");
        if (Symbols.EspressifMwdt0.Value)
        {
            Symbols.EspressifWdt.Value = true;
        }

        EspressifMwdt1 = this.Config<bool>("ESPRESSIF_MWDT1")
            .Prompt("Main System Watchdog Timer (Group 1)")
            .Default(false)
            .Help("Includes MWDT1. This watchdog timer is part of the Group 1\ntimer submodule.");
        if (Symbols.EspressifMwdt1.Value)
        {
            Symbols.EspressifWdt.Value = true;
        }

        EspressifRwdt = this.Config<bool>("ESPRESSIF_RWDT")
            .Prompt("RTC Watchdog Timer")
            .Default(false)
            .Help("Includes RWDT. This watchdog timer is from the RTC module.\nWhen it is selected, if the developer sets it to reset on expiration\nit will reset Main System and the RTC module. If you don't want\nto have the RTC module reset, please, use the Timers' Module WDTs.\nThey will only reset Main System.");
        if (Symbols.EspressifRwdt.Value)
        {
            Symbols.EspressifWdt.Value = true;
        }

        if (Symbols.ArchChipEsp32c3.Value)
        {
            if (EspressifRtcioIrq.Value)
            {
                if (Symbols.EspressifRtcClkExtOsc.Value || Symbols.EspressifRtcClkExtXtal.Value)
                {
                    EspressifXtwdt = this.Config<bool>("ESPRESSIF_XTWDT")
                        .Prompt("XTAL32K Watchdog Timer")
                        .Default(false)
                        .Help("Includes XTWDT. This watchdog timer monitors the status of the\nexternal 32 kHz crystal oscillator (XTAL32K). When XTAL32K_CLK works\nas the clock source of RTC_SLOW_CLK and it stops oscillating, the\nXTAL32K watchdog timer first switches to BACKUP32K_CLK derived from\nRC_SLOW_CLK (if ESP32S2_XTWDT_BACKUP_CLK_ENABLE) and, then, generates\nan interrupt that could be captured by WDIOC_CAPTURE.");
                    if (Symbols.EspressifXtwdt.Value)
                    {
                        Symbols.EspressifWdt.Value = true;
                    }
                }
            }
        }

        if (EspressifXtwdt.Value)
        {
            EspressifXtwdtTimeout = this.Config<int>("ESPRESSIF_XTWDT_TIMEOUT")
                .Prompt("XTAL32K watchdog timeout period")
                .Range(static () => RuleValue.From("1"), static () => RuleValue.From("255"))
                .Default(200)
                .Help("Timeout period configuration for the XTAL32K watchdog timer based on RTC_CLK.");
        }

        if (EspressifXtwdt.Value)
        {
            EspressifXtwdtBackupClkEnable = this.Config<bool>("ESPRESSIF_XTWDT_BACKUP_CLK_ENABLE")
                .Prompt("Automatically switch to BACKUP32K_CLK when timer expires")
                .Default(true)
                .Help("Enable this to automatically switch to BACKUP32K_CLK as the source of\nRTC_SLOW_CLK when the watchdog timer expires.");
        }

        if (!Symbols.EspressifIdfEnvFpga.Value)
        {
            EspressifBrownoutDet = this.Config<bool>("ESPRESSIF_BROWNOUT_DET")
                .Prompt("Brownout Detector")
                .Default(true)
                .Help("A built-in brownout detector which can detect if the voltage is lower\nthan a specific value. If this happens, it will reset the chip in\norder to prevent unintended behaviour.");
        }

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

        EspSdm = this.Config<bool>("ESP_SDM")
            .Prompt("Sigma-Delta Modulation (SDM) Module")
            .Default(false);
        if (Symbols.EspSdm.Value)
        {
            Symbols.Analog.Value = true;
            Symbols.Dac.Value = true;
        }

        EspressifTemp = this.Config<bool>("ESPRESSIF_TEMP")
            .Prompt("Internal Temperature Sensor")
            .Default(false)
            .Help("A built-in sensor used to measure the chip's internal temperature.");

        EspressifWireless = this.Config<bool>("ESPRESSIF_WIRELESS")
            .Default(false);
        if (Symbols.EspressifWireless.Value)
        {
            Symbols.Net.Value = true;
            Symbols.ArchPhyInterrupt.Value = true;
            Symbols.Rtc.Value = true;
            Symbols.RtcDriver.Value = true;
            Symbols.EspressifHrTimer.Value = true;
        }

        if (Symbols.ArchChipEsp32c3.Value || Symbols.ArchChipEsp32c6.Value)
        {
            EspressifWifi = this.Config<bool>("ESPRESSIF_WIFI")
                .Prompt("Wi-Fi")
                .Default(false)
                .Help("Enable Wi-Fi support");
            if (Symbols.EspressifWifi.Value)
            {
                Symbols.EspressifWireless.Value = true;
            }
        }

        if (!Symbols.ArchChipEsp32p4.Value)
        {
            EspressifBle = this.Config<bool>("ESPRESSIF_BLE")
                .Prompt("BLE")
                .Default(false)
                .Help("Enable BLE support");
            if (Symbols.EspressifBle.Value)
            {
                Symbols.EspressifWireless.Value = true;
            }
        }

        if (Symbols.ArchChipEsp32p4.Value)
        {
            EspressifEmac = this.Config<bool>("ESPRESSIF_EMAC")
                .Prompt("Ethernet MAC")
                .Default(false)
                .Help("Enable Ethernet MAC support.");
            if (Symbols.EspressifEmac.Value)
            {
                Symbols.Net.Value = true;
                Symbols.ArchPhyInterrupt.Value = true;
                Symbols.EspressifHrTimer.Value = true;
                Symbols.SchedLpwork.Value = true;
            }
        }

        if ((RuleValue)(EspressifWifi.Value && EspressifBle.Value) | (RuleValue)(EspressifWifi.Value) & Symbols.EspIeee802154.Raw | Symbols.EspIeee802154.Raw & (RuleValue)(EspressifBle.Value))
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

        if (Symbols.ArchChipEsp32c6.Value || Symbols.ArchChipEsp32h2.Value || Symbols.ArchChipEsp32p4.Value)
        {
            EspMcpwm = this.Config<bool>("ESP_MCPWM")
                .Prompt("Motor Control PWM (MCPWM)")
                .Default(false)
                .Help("Enable support for timer capture and motor control using\nthe Motor Control PWM peripheral.");
        }

        if (Symbols.ArchChipEsp32h2.Value || Symbols.ArchChipEsp32c6.Value || Symbols.ArchChipEsp32p4.Value)
        {
            EspPcnt = this.Config<bool>("ESP_PCNT")
                .Prompt("Pulse Counter (PCNT / QE) Module")
                .Default(false);
            if (Symbols.EspPcnt.Value)
            {
                Symbols.Capture.Value = true;
            }
        }

        if (EspPcnt.Value)
        {
            PulseCounterPcntConfiguration = this.Add(new EspressifPulseCounterPcntConfigurationMenu());
        }
    }
}

internal sealed class EspressifAnalogComparatorConfigurationMenu : Menu
{
    public enum EspressifAnaCompr0RefSrc { Internal, External }
    public enum EspressifAnaCompr0RefVolt { Value0Vdd, Value10Vdd, Value20Vdd, Value30Vdd, Value40Vdd, Value50Vdd, Value60Vdd, Value70Vdd }
    public enum EspressifAnaCompr1RefSrc { Internal, External }
    public enum EspressifAnaCompr1RefVolt { Value0Vdd, Value10Vdd, Value20Vdd, Value30Vdd, Value40Vdd, Value50Vdd, Value60Vdd, Value70Vdd }
    public Choice<EspressifAnaCompr0RefSrc> SelectedEspressifAnaCompr0RefSrc { get; private set; } = null!;
    public Choice<EspressifAnaCompr0RefVolt> SelectedEspressifAnaCompr0RefVolt { get; private set; } = null!;
    public Config<int> EspressifAnaCompr0Debounce { get; private set; } = null!;
    public Choice<EspressifAnaCompr1RefSrc> SelectedEspressifAnaCompr1RefSrc { get; private set; } = null!;
    public Choice<EspressifAnaCompr1RefVolt> SelectedEspressifAnaCompr1RefVolt { get; private set; } = null!;
    public Config<int> EspressifAnaCompr1Debounce { get; private set; } = null!;

    internal EspressifAnalogComparatorConfigurationMenu() : base("Analog Comparator Configuration")
    {
        if (Symbols.EspressifAnaCompr0.Value)
        {
            SelectedEspressifAnaCompr0RefSrc = this.Choice<EspressifAnaCompr0RefSrc>("ESPRESSIF_ANA_COMPR0_REF_SRC", choice =>
            {
                choice.Prompt("Analog comparator0 reference source");
                choice.Default(EspressifAnaCompr0RefSrc.Internal);
                choice.Help("Select reference source for the analog comparator0 unit.");

                choice.Option(EspressifAnaCompr0RefSrc.Internal, "ESPRESSIF_ANA_COMPR0_REF_SRC_INTERNAL", "Internal reference source");

                choice.Option(EspressifAnaCompr0RefSrc.External, "ESPRESSIF_ANA_COMPR0_REF_SRC_EXTERNAL", "External reference source");
            });

            if (SelectedEspressifAnaCompr0RefSrc.Is(EspressifAnaCompr0RefSrc.Internal))
            {
                SelectedEspressifAnaCompr0RefVolt = this.Choice<EspressifAnaCompr0RefVolt>("ESPRESSIF_ANA_COMPR0_REF_VOLT", choice =>
                {
                    choice.Prompt("Analog comparator0 reference voltage");
                    choice.Default(EspressifAnaCompr0RefVolt.Value50Vdd);
                    choice.Help("Select reference source for the analog comparator0 unit.");

                    choice.Option(EspressifAnaCompr0RefVolt.Value0Vdd, "ESPRESSIF_ANA_COMPR0_REF_VOLT_0_VDD", "Internal reference voltage equals to 0% VDD");

                    choice.Option(EspressifAnaCompr0RefVolt.Value10Vdd, "ESPRESSIF_ANA_COMPR0_REF_VOLT_10_VDD", "Internal reference voltage equals to 10% VDD");

                    choice.Option(EspressifAnaCompr0RefVolt.Value20Vdd, "ESPRESSIF_ANA_COMPR0_REF_VOLT_20_VDD", "Internal reference voltage equals to 20% VDD");

                    choice.Option(EspressifAnaCompr0RefVolt.Value30Vdd, "ESPRESSIF_ANA_COMPR0_REF_VOLT_30_VDD", "Internal reference voltage equals to 30% VDD");

                    choice.Option(EspressifAnaCompr0RefVolt.Value40Vdd, "ESPRESSIF_ANA_COMPR0_REF_VOLT_40_VDD", "Internal reference voltage equals to 40% VDD");

                    choice.Option(EspressifAnaCompr0RefVolt.Value50Vdd, "ESPRESSIF_ANA_COMPR0_REF_VOLT_50_VDD", "Internal reference voltage equals to 50% VDD");

                    choice.Option(EspressifAnaCompr0RefVolt.Value60Vdd, "ESPRESSIF_ANA_COMPR0_REF_VOLT_60_VDD", "Internal reference voltage equals to 60% VDD");

                    choice.Option(EspressifAnaCompr0RefVolt.Value70Vdd, "ESPRESSIF_ANA_COMPR0_REF_VOLT_70_VDD", "Internal reference voltage equals to 70% VDD");
                });
            }

            EspressifAnaCompr0Debounce = this.Config<int>("ESPRESSIF_ANA_COMPR0_DEBOUNCE")
                .Prompt("PM_SLEEP delay (milliseconds)")
                .Default(100)
                .Help("The wait time to prevent frequent interrupts caused by signal noise or bouncing in milliseconds.");
        }

        if (Symbols.EspressifAnaCompr1.Value)
        {
            SelectedEspressifAnaCompr1RefSrc = this.Choice<EspressifAnaCompr1RefSrc>("ESPRESSIF_ANA_COMPR1_REF_SRC", choice =>
            {
                choice.Prompt("Analog comparator0 reference source");
                choice.Default(EspressifAnaCompr1RefSrc.Internal);
                choice.Help("Select reference source for the analog comparator0 unit.");

                choice.Option(EspressifAnaCompr1RefSrc.Internal, "ESPRESSIF_ANA_COMPR1_REF_SRC_INTERNAL", "Internal reference source");

                choice.Option(EspressifAnaCompr1RefSrc.External, "ESPRESSIF_ANA_COMPR1_REF_SRC_EXTERNAL", "External reference source");
            });

            if (SelectedEspressifAnaCompr1RefSrc.Is(EspressifAnaCompr1RefSrc.Internal))
            {
                SelectedEspressifAnaCompr1RefVolt = this.Choice<EspressifAnaCompr1RefVolt>("ESPRESSIF_ANA_COMPR1_REF_VOLT", choice =>
                {
                    choice.Prompt("Analog comparator0 reference voltage");
                    choice.Default(EspressifAnaCompr1RefVolt.Value50Vdd);
                    choice.Help("Select reference source for the analog comparator0 unit.");

                    choice.Option(EspressifAnaCompr1RefVolt.Value0Vdd, "ESPRESSIF_ANA_COMPR1_REF_VOLT_0_VDD", "Internal reference voltage equals to 0% VDD");

                    choice.Option(EspressifAnaCompr1RefVolt.Value10Vdd, "ESPRESSIF_ANA_COMPR1_REF_VOLT_10_VDD", "Internal reference voltage equals to 10% VDD");

                    choice.Option(EspressifAnaCompr1RefVolt.Value20Vdd, "ESPRESSIF_ANA_COMPR1_REF_VOLT_20_VDD", "Internal reference voltage equals to 20% VDD");

                    choice.Option(EspressifAnaCompr1RefVolt.Value30Vdd, "ESPRESSIF_ANA_COMPR1_REF_VOLT_30_VDD", "Internal reference voltage equals to 30% VDD");

                    choice.Option(EspressifAnaCompr1RefVolt.Value40Vdd, "ESPRESSIF_ANA_COMPR1_REF_VOLT_40_VDD", "Internal reference voltage equals to 40% VDD");

                    choice.Option(EspressifAnaCompr1RefVolt.Value50Vdd, "ESPRESSIF_ANA_COMPR1_REF_VOLT_50_VDD", "Internal reference voltage equals to 50% VDD");

                    choice.Option(EspressifAnaCompr1RefVolt.Value60Vdd, "ESPRESSIF_ANA_COMPR1_REF_VOLT_60_VDD", "Internal reference voltage equals to 60% VDD");

                    choice.Option(EspressifAnaCompr1RefVolt.Value70Vdd, "ESPRESSIF_ANA_COMPR1_REF_VOLT_70_VDD", "Internal reference voltage equals to 70% VDD");
                });
            }

            EspressifAnaCompr1Debounce = this.Config<int>("ESPRESSIF_ANA_COMPR1_DEBOUNCE")
                .Prompt("PM_SLEEP delay (milliseconds)")
                .Default(100)
                .Help("The wait time to prevent frequent interrupts caused by signal noise or bouncing in milliseconds.");
        }
    }
}

internal sealed class EspressifAdcConfigurationMenu : Menu
{
    public enum EspressifAdc1Attenuation { Value0, Value25, Value6, Value12 }
    public enum EspressifAdc1Mode { OneShot, Continuous }
    public enum EspressifAdc2Attenuation { Value0, Value25, Value6, Value12 }
    public enum EspressifAdc2Mode { OneShot, Continuous }
    public Config<string> EspressifAdc1Devname { get; private set; } = null!;
    public Choice<EspressifAdc1Attenuation> SelectedEspressifAdc1Attenuation { get; private set; } = null!;
    public Config<int> EspressifAdc1Attenuation2 { get; private set; } = null!;
    public Choice<EspressifAdc1Mode> SelectedEspressifAdc1Mode { get; private set; } = null!;
    public EspressifAdc1ChannelSelectionMenu Adc1ChannelSelection { get; private set; } = null!;
    public Config<string> EspressifAdc2Devname { get; private set; } = null!;
    public Choice<EspressifAdc2Attenuation> SelectedEspressifAdc2Attenuation { get; private set; } = null!;
    public Config<int> EspressifAdc2Attenuation2 { get; private set; } = null!;
    public Choice<EspressifAdc2Mode> SelectedEspressifAdc2Mode { get; private set; } = null!;
    public EspressifAdc2ChannelSelectionMenu Adc2ChannelSelection { get; private set; } = null!;

    internal EspressifAdcConfigurationMenu() : base("ADC Configuration")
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

            Adc1ChannelSelection = this.Add(new EspressifAdc1ChannelSelectionMenu());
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

            Adc2ChannelSelection = this.Add(new EspressifAdc2ChannelSelectionMenu());
        }
    }
}

internal sealed class EspressifEthernetConfigurationMenu : Menu
{
    public Config<int> EspressifEthNrxdesc { get; private set; } = null!;
    public Config<int> EspressifEthNtxdesc { get; private set; } = null!;
    public Config<int> EspressifEthDmaBufferSize { get; private set; } = null!;
    public Config<int> EspressifEthTxMaxRetries { get; private set; } = null!;
    public Config<int> EspressifEthPhyAddr { get; private set; } = null!;
    public Config<int> EspressifEthMdcGpio { get; private set; } = null!;
    public Config<int> EspressifEthMdioGpio { get; private set; } = null!;
    public Config<int> EspressifEthRmiiClkGpio { get; private set; } = null!;
    public Config<int> EspressifEthRmiiTxEnGpio { get; private set; } = null!;
    public Config<int> EspressifEthRmiiTxd0Gpio { get; private set; } = null!;
    public Config<int> EspressifEthRmiiTxd1Gpio { get; private set; } = null!;
    public Config<int> EspressifEthRmiiCrsDvGpio { get; private set; } = null!;
    public Config<int> EspressifEthRmiiRxd0Gpio { get; private set; } = null!;
    public Config<int> EspressifEthRmiiRxd1Gpio { get; private set; } = null!;
    public Config<bool> EspressifEthEnablePhyRstpin { get; private set; } = null!;
    public Config<int> EspressifEthPhyRstGpio { get; private set; } = null!;

    internal EspressifEthernetConfigurationMenu() : base("Ethernet Configuration")
    {
        EspressifEthNrxdesc = this.Config<int>("ESPRESSIF_ETH_NRXDESC")
            .Prompt("RX descriptor number")
            .Default(20)
            .Help("Number of DMA receive descriptors/buffers used by the EMAC.\nEach buffer is CONFIG_ESPRESSIF_ETH_DMA_BUFFER_SIZE bytes.\nThe default of 20 provides headroom for TCP-style ACK bursts\nthat arrive while the upper layer is busy submitting a TX burst\n(otherwise the EMAC asserts RX_BUFF_UNAVAILABLE and silently\ndrops incoming frames, forcing TCP retransmissions).");

        EspressifEthNtxdesc = this.Config<int>("ESPRESSIF_ETH_NTXDESC")
            .Prompt("TX descriptor number")
            .Default(20)
            .Help("Number of DMA transmit descriptors/buffers used by the EMAC.\nWith CONFIG_ESPRESSIF_ETH_DMA_BUFFER_SIZE=1600, each descriptor\nholds one Ethernet frame.  TCP send() bursts up to ~12 segments\nback-to-back; 20 descriptors gives ample headroom so that\nesp_eth_transmit() never returns ESP_ERR_NO_MEM mid-burst.\nIf the ring is exhausted, frames are silently dropped and\nretransmissions happen via fast-retransmit/RTO, drastically\ndegrading throughput.");

        EspressifEthDmaBufferSize = this.Config<int>("ESPRESSIF_ETH_DMA_BUFFER_SIZE")
            .Prompt("DMA buffer size (bytes)")
            .Default(1600)
            .Range(static () => RuleValue.From("256"), static () => RuleValue.From("1600"))
            .Help("Size of each DMA buffer used by the EMAC (must match esp_eth's\nCONFIG_ETH_DMA_BUFFER_SIZE).  At the maximum 1600 bytes one\nbuffer holds an entire 1518-byte Ethernet frame, so a typical\nTX uses exactly one descriptor.  Lower values cause the MAC DMA\nto chain multiple descriptors per frame, reducing the effective\nnumber of frames the ring can hold.");

        EspressifEthTxMaxRetries = this.Config<int>("ESPRESSIF_ETH_TX_MAX_RETRIES")
            .Prompt("TX submit retry budget")
            .Default(32)
            .Range(static () => RuleValue.From("1"), static () => RuleValue.From("256"))
            .Help("Number of times emac_transmit() retries esp_eth_transmit() when\nthe DMA TX descriptor ring is fully owned by hardware\n(ESP_ERR_NO_MEM).  Between attempts the driver yields the CPU\nvia sched_yield() so that the RX worker (and any other peer at\nthe same priority) can run while the EMAC DMA drains its TX\ndescriptors in the background.  The default of 32 covers a\nfull ring rotation under sustained TCP bursts while remaining\nbounded; increase if the network has very high latency between\nTX submissions and DMA descriptor recycling.");

        EspressifEthPhyAddr = this.Config<int>("ESPRESSIF_ETH_PHY_ADDR")
            .Prompt("PHY address")
            .Default(1)
            .Range(static () => RuleValue.From("0"), static () => RuleValue.From("31"))
            .Help("Address of the external Ethernet PHY on the SMI (MDC/MDIO) bus.");

        EspressifEthMdcGpio = this.Config<int>("ESPRESSIF_ETH_MDC_GPIO")
            .Prompt("MDC GPIO")
            .Default(31, when: static () => Symbols.ArchChipEsp32p4.Value)
            .Default(-1)
            .Help("GPIO number connected to the PHY MDC pin.  The shipped default\ncorresponds to the ESP32-P4 Function EV Board V1.5.2; override\nfor other boards/SoCs.");

        EspressifEthMdioGpio = this.Config<int>("ESPRESSIF_ETH_MDIO_GPIO")
            .Prompt("MDIO GPIO")
            .Default(52, when: static () => Symbols.ArchChipEsp32p4.Value)
            .Default(-1)
            .Help("GPIO number connected to the PHY MDIO pin.  The shipped default\ncorresponds to the ESP32-P4 Function EV Board V1.5.2; override\nfor other boards/SoCs.");

        EspressifEthRmiiClkGpio = this.Config<int>("ESPRESSIF_ETH_RMII_CLK_GPIO")
            .Prompt("RMII REF_CLK GPIO")
            .Default(50, when: static () => Symbols.ArchChipEsp32p4.Value)
            .Default(-1)
            .Help("GPIO number for the RMII 50MHz reference clock (input).  The\nshipped default corresponds to the ESP32-P4 Function EV Board\nV1.5.2; override for other boards/SoCs.");

        EspressifEthRmiiTxEnGpio = this.Config<int>("ESPRESSIF_ETH_RMII_TX_EN_GPIO")
            .Prompt("RMII TX_EN GPIO")
            .Default(49, when: static () => Symbols.ArchChipEsp32p4.Value)
            .Default(-1)
            .Help("GPIO number connected to the RMII TX_EN pin.  Default is for the\nESP32-P4 Function EV Board V1.5.2.");

        EspressifEthRmiiTxd0Gpio = this.Config<int>("ESPRESSIF_ETH_RMII_TXD0_GPIO")
            .Prompt("RMII TXD0 GPIO")
            .Default(34, when: static () => Symbols.ArchChipEsp32p4.Value)
            .Default(-1)
            .Help("GPIO number connected to the RMII TXD0 pin.  Default is for the\nESP32-P4 Function EV Board V1.5.2.");

        EspressifEthRmiiTxd1Gpio = this.Config<int>("ESPRESSIF_ETH_RMII_TXD1_GPIO")
            .Prompt("RMII TXD1 GPIO")
            .Default(35, when: static () => Symbols.ArchChipEsp32p4.Value)
            .Default(-1)
            .Help("GPIO number connected to the RMII TXD1 pin.  Default is for the\nESP32-P4 Function EV Board V1.5.2.");

        EspressifEthRmiiCrsDvGpio = this.Config<int>("ESPRESSIF_ETH_RMII_CRS_DV_GPIO")
            .Prompt("RMII CRS_DV GPIO")
            .Default(28, when: static () => Symbols.ArchChipEsp32p4.Value)
            .Default(-1)
            .Help("GPIO number connected to the RMII CRS_DV pin.  Default is for\nthe ESP32-P4 Function EV Board V1.5.2.");

        EspressifEthRmiiRxd0Gpio = this.Config<int>("ESPRESSIF_ETH_RMII_RXD0_GPIO")
            .Prompt("RMII RXD0 GPIO")
            .Default(29, when: static () => Symbols.ArchChipEsp32p4.Value)
            .Default(-1)
            .Help("GPIO number connected to the RMII RXD0 pin.  Default is for the\nESP32-P4 Function EV Board V1.5.2.");

        EspressifEthRmiiRxd1Gpio = this.Config<int>("ESPRESSIF_ETH_RMII_RXD1_GPIO")
            .Prompt("RMII RXD1 GPIO")
            .Default(30, when: static () => Symbols.ArchChipEsp32p4.Value)
            .Default(-1)
            .Help("GPIO number connected to the RMII RXD1 pin.  Default is for the\nESP32-P4 Function EV Board V1.5.2.");

        EspressifEthEnablePhyRstpin = this.Config<bool>("ESPRESSIF_ETH_ENABLE_PHY_RSTPIN")
            .Prompt("Enable PHY reset pin")
            .Default(true);

        if (EspressifEthEnablePhyRstpin.Value)
        {
            EspressifEthPhyRstGpio = this.Config<int>("ESPRESSIF_ETH_PHY_RST_GPIO")
                .Prompt("PHY reset GPIO")
                .Default(51, when: static () => Symbols.ArchChipEsp32p4.Value)
                .Default(-1)
                .Help("GPIO number connected to the PHY reset pin.  Default is for the\nESP32-P4 Function EV Board V1.5.2.");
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
            .Range(static () => RuleValue.From("2"), static () => RuleValue.From("25"), when: static () => !Symbols.ArchChipEsp32c6.Value)
            .Range(static () => RuleValue.From("2"), static () => RuleValue.From("128"), when: static () => Symbols.ArchChipEsp32c6.Value)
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
                .Range(static () => RuleValue.From("2"), static () => RuleValue.From("32"), when: static () => !Symbols.ArchChipEsp32c6.Value)
                .Range(static () => RuleValue.From("2"), static () => RuleValue.From("64"), when: static () => Symbols.ArchChipEsp32c6.Value)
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
                .Range(static () => RuleValue.From("2"), static () => RuleValue.From("32"), when: static () => !Symbols.ArchChipEsp32c6.Value)
                .Range(static () => RuleValue.From("2"), static () => RuleValue.From("64"), when: static () => Symbols.ArchChipEsp32c6.Value)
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
            choice.Default(EspressifPowerSaveMode.MinModem, when: static () => Symbols.EspressifWifiBtCoexist.Value);
            choice.Default(EspressifPowerSaveMode.None);
            choice.Help("Wi-Fi supports the Modem-sleep mode which refers to the legacy power-saving mode in the IEEE 802.11 protocol.\nModem-sleep mode works in station-only mode and the station must connect to the AP first. If the Modem-sleep\nmode is enabled, station will switch between active and sleep state periodically. In sleep state, RF, PHY and\nBB are turned off in order to reduce power consumption. Station can keep connection with AP in modem-sleep mode.\n\nModem-sleep mode includes minimum and maximum power-saving modes.\n\nIn minimum power-saving mode, station wakes\nup every DTIM to receive beacon. Broadcast data will not be lost because it is transmitted after DTIM.\nHowever, it cannot save much more power if DTIM is short for DTIM is determined by AP.\n\nIn maximum power-saving mode, station wakes up in every listen interval to receive beacon. This listen interval\ncan be set to be longer than the AP DTIM period. Broadcast data may be lost because station may be in sleep\nstate at DTIM time. If listen interval is longer, more power is saved, but broadcast data is more easy to lose.\nListen interval can be configured by setting ESPRESSIF_WIFI_LISTEN_INTERVAL.\n\nESPRESSIF_POWER_SAVE_NONE disables Modem-sleep mode entirely. Disabling it increases power consumption, but\nminimizes the delay in receiving Wi-Fi data in real time. When Modem-sleep mode is enabled, the delay in\nreceiving Wi-Fi data may be the same as the DTIM cycle (minimum power-saving mode) or the listening interval\n(maximum power-saving mode). Setting ESPRESSIF_POWER_SAVE_NONE is suitable when high throughput is required.");

            choice.Option(EspressifPowerSaveMode.None, "ESPRESSIF_POWER_SAVE_NONE", "No power save");

            choice.Option(EspressifPowerSaveMode.MinModem, "ESPRESSIF_POWER_SAVE_MIN_MODEM", "Minimum modem power saving.");

            choice.Option(EspressifPowerSaveMode.MaxModem, "ESPRESSIF_POWER_SAVE_MAX_MODEM", "Maximum modem power saving");
        });
    }
}

internal sealed class EspressifBleConfigurationMenu : Menu
{
    public Config<string> EspressifBleTtyName { get; private set; } = null!;
    public Config<int> EspressifBleTaskStackSize { get; private set; } = null!;
    public Config<int> EspressifBleTaskPriority { get; private set; } = null!;
    public Config<int> EspressifBleInterruptSaveStatus { get; private set; } = null!;

    internal EspressifBleConfigurationMenu() : base("BLE Configuration")
    {
        if (Symbols.UartBth4.Value)
        {
            EspressifBleTtyName = this.Config<string>("ESPRESSIF_BLE_TTY_NAME")
                .Prompt("BLE TTY device name")
                .Default("/dev/ttyHCI0");
        }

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

internal sealed class EspressifUartConfigurationMenu : Menu
{
    public Config<bool> EspressifUart0Rs485 { get; private set; } = null!;
    public Config<int> EspressifUart0Rs485DirPin { get; private set; } = null!;
    public Config<int> EspressifUart0Rs485DirPolarity { get; private set; } = null!;
    public Config<int> EspressifUart0Txpin { get; private set; } = null!;
    public Config<int> EspressifUart0Rxpin { get; private set; } = null!;
    public Config<int> EspressifUart0Rtspin { get; private set; } = null!;
    public Config<int> EspressifUart0Ctspin { get; private set; } = null!;
    public Config<bool> EspressifUart1Rs485 { get; private set; } = null!;
    public Config<int> EspressifUart1Rs485DirPin { get; private set; } = null!;
    public Config<int> EspressifUart1Rs485DirPolarity { get; private set; } = null!;
    public Config<int> EspressifUart1Txpin { get; private set; } = null!;
    public Config<int> EspressifUart1Rxpin { get; private set; } = null!;
    public Config<int> EspressifUart1Rtspin { get; private set; } = null!;
    public Config<int> EspressifUart1Ctspin { get; private set; } = null!;
    public Config<int> EspressifLpuart0Txpin { get; private set; } = null!;
    public Config<int> EspressifLpuart0Rxpin { get; private set; } = null!;
    public Config<int> EspressifLpuart0Rtspin { get; private set; } = null!;
    public Config<int> EspressifLpuart0Ctspin { get; private set; } = null!;

    internal EspressifUartConfigurationMenu() : base("UART Configuration")
    {
        if (Symbols.EspressifUart0.Value)
        {
            EspressifUart0Rs485 = this.Config<bool>("ESPRESSIF_UART0_RS485")
                .Prompt("RS-485 on UART0")
                .Default(false)
                .Help("Enable RS-485 interface on UART0. Your board config will have to\nprovide GPIO_UART0_RS485_DIR pin definition.");

            if (EspressifUart0Rs485.Value)
            {
                EspressifUart0Rs485DirPin = this.Config<int>("ESPRESSIF_UART0_RS485_DIR_PIN")
                    .Prompt("UART0 RS-485 DIR pin")
                    .Default(10)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("46"))
                    .Help("DIR pin for RS-485 on UART0. This pin will control the RS485 enable\nTX of the RS485 transceiver.");
            }

            if (EspressifUart0Rs485.Value)
            {
                EspressifUart0Rs485DirPolarity = this.Config<int>("ESPRESSIF_UART0_RS485_DIR_POLARITY")
                    .Prompt("UART0 RS-485 DIR pin polarity")
                    .Default(1)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                    .Help("Polarity of DIR pin for RS-485 on UART0. Set to state on DIR pin which\nenables TX (0 - low / nTXEN, 1 - high / TXEN).");
            }

            EspressifUart0Txpin = this.Config<int>("ESPRESSIF_UART0_TXPIN")
                .Prompt("UART0 TX Pin")
                .Default(21, when: static () => Symbols.ArchChipEsp32c3.Value)
                .Default(16, when: static () => Symbols.ArchChipEsp32c6.Value)
                .Default(24, when: static () => Symbols.ArchChipEsp32h2.Value)
                .Default(37, when: static () => Symbols.ArchChipEsp32p4.Value)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("21"), when: static () => Symbols.ArchChipEsp32c3.Value)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("30"), when: static () => Symbols.ArchChipEsp32c6.Value)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("27"), when: static () => Symbols.ArchChipEsp32h2.Value)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("54"), when: static () => Symbols.ArchChipEsp32p4.Value);

            EspressifUart0Rxpin = this.Config<int>("ESPRESSIF_UART0_RXPIN")
                .Prompt("UART0 RX Pin")
                .Default(20, when: static () => Symbols.ArchChipEsp32c3.Value)
                .Default(17, when: static () => Symbols.ArchChipEsp32c6.Value)
                .Default(23, when: static () => Symbols.ArchChipEsp32h2.Value)
                .Default(38, when: static () => Symbols.ArchChipEsp32p4.Value)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("21"), when: static () => Symbols.ArchChipEsp32c3.Value)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("30"), when: static () => Symbols.ArchChipEsp32c6.Value)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("27"), when: static () => Symbols.ArchChipEsp32h2.Value)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("54"), when: static () => Symbols.ArchChipEsp32p4.Value);

            if (Symbols.SerialIflowcontrol.Value)
            {
                EspressifUart0Rtspin = this.Config<int>("ESPRESSIF_UART0_RTSPIN")
                    .Prompt("UART0 RTS Pin")
                    .Default(16, when: static () => Symbols.ArchChipEsp32c3.Value)
                    .Default(15, when: static () => Symbols.ArchChipEsp32c6.Value)
                    .Default(22, when: static () => Symbols.ArchChipEsp32h2.Value)
                    .Default(35, when: static () => Symbols.ArchChipEsp32p4.Value)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("21"), when: static () => Symbols.ArchChipEsp32c3.Value)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("30"), when: static () => Symbols.ArchChipEsp32c6.Value)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("27"), when: static () => Symbols.ArchChipEsp32h2.Value)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("54"), when: static () => Symbols.ArchChipEsp32p4.Value);
            }

            if (Symbols.SerialOflowcontrol.Value)
            {
                EspressifUart0Ctspin = this.Config<int>("ESPRESSIF_UART0_CTSPIN")
                    .Prompt("UART0 CTS Pin")
                    .Default(15, when: static () => Symbols.ArchChipEsp32c3.Value)
                    .Default(14, when: static () => Symbols.ArchChipEsp32c6.Value)
                    .Default(21, when: static () => Symbols.ArchChipEsp32h2.Value)
                    .Default(36, when: static () => Symbols.ArchChipEsp32p4.Value)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("21"), when: static () => Symbols.ArchChipEsp32c3.Value)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("30"), when: static () => Symbols.ArchChipEsp32c6.Value)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("27"), when: static () => Symbols.ArchChipEsp32h2.Value)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("54"), when: static () => Symbols.ArchChipEsp32p4.Value);
            }
        }

        if (Symbols.EspressifUart1.Value)
        {
            EspressifUart1Rs485 = this.Config<bool>("ESPRESSIF_UART1_RS485")
                .Prompt("RS-485 on UART1")
                .Default(false)
                .Help("Enable RS-485 interface on UART1. Your board config will have to\nprovide GPIO_UART1_RS485_DIR pin definition.");

            if (EspressifUart1Rs485.Value)
            {
                EspressifUart1Rs485DirPin = this.Config<int>("ESPRESSIF_UART1_RS485_DIR_PIN")
                    .Prompt("UART1 RS-485 DIR pin")
                    .Default(4)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("21"), when: static () => Symbols.ArchChipEsp32c3.Value)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("30"), when: static () => Symbols.ArchChipEsp32c6.Value)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("27"), when: static () => Symbols.ArchChipEsp32h2.Value)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("54"), when: static () => Symbols.ArchChipEsp32p4.Value)
                    .Help("DIR pin for RS-485 on UART1. This pin will control the RS485 enable\nTX of the RS485 transceiver.");
            }

            if (EspressifUart1Rs485.Value)
            {
                EspressifUart1Rs485DirPolarity = this.Config<int>("ESPRESSIF_UART1_RS485_DIR_POLARITY")
                    .Prompt("UART1 RS-485 DIR pin polarity")
                    .Default(1)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                    .Help("Polarity of DIR pin for RS-485 on UART1. Set to state on DIR pin which\nenables TX (0 - low / nTXEN, 1 - high / TXEN).");
            }

            EspressifUart1Txpin = this.Config<int>("ESPRESSIF_UART1_TXPIN")
                .Prompt("UART1 TX Pin")
                .Default(8, when: static () => Symbols.ArchChipEsp32c3.Value || Symbols.ArchChipEsp32c6.Value || Symbols.ArchChipEsp32h2.Value || Symbols.ArchChipEsp32p4.Value);

            EspressifUart1Rxpin = this.Config<int>("ESPRESSIF_UART1_RXPIN")
                .Prompt("UART1 RX Pin")
                .Default(9, when: static () => Symbols.ArchChipEsp32c3.Value || Symbols.ArchChipEsp32c6.Value || Symbols.ArchChipEsp32h2.Value || Symbols.ArchChipEsp32p4.Value);

            if (Symbols.SerialIflowcontrol.Value)
            {
                EspressifUart1Rtspin = this.Config<int>("ESPRESSIF_UART1_RTSPIN")
                    .Prompt("UART1 RTS Pin")
                    .Default(1, when: static () => Symbols.ArchChipEsp32c3.Value || Symbols.ArchChipEsp32c6.Value || Symbols.ArchChipEsp32h2.Value || Symbols.ArchChipEsp32p4.Value)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("21"), when: static () => Symbols.ArchChipEsp32c3.Value)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("30"), when: static () => Symbols.ArchChipEsp32c6.Value)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("27"), when: static () => Symbols.ArchChipEsp32h2.Value)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("54"), when: static () => Symbols.ArchChipEsp32p4.Value);
            }

            if (Symbols.SerialOflowcontrol.Value)
            {
                EspressifUart1Ctspin = this.Config<int>("ESPRESSIF_UART1_CTSPIN")
                    .Prompt("UART1 CTS Pin")
                    .Default(2, when: static () => Symbols.ArchChipEsp32c3.Value || Symbols.ArchChipEsp32c6.Value || Symbols.ArchChipEsp32h2.Value)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("21"), when: static () => Symbols.ArchChipEsp32c3.Value)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("30"), when: static () => Symbols.ArchChipEsp32c6.Value)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("27"), when: static () => Symbols.ArchChipEsp32h2.Value)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("54"), when: static () => Symbols.ArchChipEsp32p4.Value);
            }
        }

        if (Symbols.EspressifLpUart0.Value)
        {
            EspressifLpuart0Txpin = this.Config<int>("ESPRESSIF_LPUART0_TXPIN")
                .Prompt("LPUART0 TX Pin")
                .Default(5, when: static () => Symbols.ArchChipEsp32c6.Value)
                .Default(14, when: static () => Symbols.ArchChipEsp32p4.Value)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("15"), when: static () => Symbols.ArchChipEsp32p4.Value)
                .Range(static () => RuleValue.From("5"), static () => RuleValue.From("5"), when: static () => Symbols.ArchChipEsp32c6.Value);

            EspressifLpuart0Rxpin = this.Config<int>("ESPRESSIF_LPUART0_RXPIN")
                .Prompt("LPUART0 RX Pin")
                .Default(4, when: static () => Symbols.ArchChipEsp32c6.Value)
                .Default(15, when: static () => Symbols.ArchChipEsp32p4.Value)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("15"), when: static () => Symbols.ArchChipEsp32p4.Value)
                .Range(static () => RuleValue.From("4"), static () => RuleValue.From("4"), when: static () => Symbols.ArchChipEsp32c6.Value);

            if (Symbols.SerialIflowcontrol.Value)
            {
                EspressifLpuart0Rtspin = this.Config<int>("ESPRESSIF_LPUART0_RTSPIN")
                    .Default(2, when: static () => Symbols.ArchChipEsp32c6.Value)
                    .Default(-1, when: static () => Symbols.ArchChipEsp32p4.Value);
            }

            if (Symbols.SerialOflowcontrol.Value)
            {
                EspressifLpuart0Ctspin = this.Config<int>("ESPRESSIF_LPUART0_CTSPIN")
                    .Default(3, when: static () => Symbols.ArchChipEsp32c6.Value)
                    .Default(-1, when: static () => Symbols.ArchChipEsp32p4.Value);
            }
        }
    }
}

internal sealed class EspressifTwaiDriverOptionsMenu : Menu
{
    public enum EspressifTwai0Timing { Value100kbits, Value125kbits, Value250kbits, Value500kbits, Value800kbits }
    public enum EspressifTwai1Timing { Value100kbits, Value125kbits, Value250kbits, Value500kbits, Value800kbits }
    public Config<int> EspressifTwai0Txpin { get; private set; } = null!;
    public Config<int> EspressifTwai0Rxpin { get; private set; } = null!;
    public Choice<EspressifTwai0Timing> SelectedEspressifTwai0Timing { get; private set; } = null!;
    public Config<bool> EspressifTwai0Sam { get; private set; } = null!;
    public Config<int> EspressifTwai1Txpin { get; private set; } = null!;
    public Config<int> EspressifTwai1Rxpin { get; private set; } = null!;
    public Choice<EspressifTwai1Timing> SelectedEspressifTwai1Timing { get; private set; } = null!;
    public Config<bool> EspressifTwai1Sam { get; private set; } = null!;
    public Config<bool> EspressifTwaiTestMode { get; private set; } = null!;

    internal EspressifTwaiDriverOptionsMenu() : base("TWAI driver options")
    {
        if (Symbols.EspressifTwai0.Value)
        {
            EspressifTwai0Txpin = this.Config<int>("ESPRESSIF_TWAI0_TXPIN")
                .Prompt("TWAI0 TX Pin")
                .Default(2);

            EspressifTwai0Rxpin = this.Config<int>("ESPRESSIF_TWAI0_RXPIN")
                .Prompt("TWAI0 RX Pin")
                .Default(3);

            SelectedEspressifTwai0Timing = this.Choice<EspressifTwai0Timing>("ESPRESSIF_TWAI0_TIMING", choice =>
            {
                choice.Prompt("TWAI0 Timing config");
                choice.Default(EspressifTwai0Timing.Value100kbits);
                choice.Help("These options control timing of TWAI0.");

                choice.Option(EspressifTwai0Timing.Value100kbits, "TWAI0_TIMING_100KBITS", "100 KBits");

                choice.Option(EspressifTwai0Timing.Value125kbits, "TWAI0_TIMING_125KBITS", "125 KBits");

                choice.Option(EspressifTwai0Timing.Value250kbits, "TWAI0_TIMING_250KBITS", "250 KBits");

                choice.Option(EspressifTwai0Timing.Value500kbits, "TWAI0_TIMING_500KBITS", "500 KBits");

                choice.Option(EspressifTwai0Timing.Value800kbits, "TWAI0_TIMING_800KBITS", "800 KBits");
            });

            EspressifTwai0Sam = this.Config<bool>("ESPRESSIF_TWAI0_SAM")
                .Prompt("TWAI0 sampling")
                .Default(false)
                .Help("The bus is sampled 3 times (recommended for low to medium speed buses\nto spikes on the bus-line).");
        }

        if (Symbols.EspressifTwai1.Value)
        {
            EspressifTwai1Txpin = this.Config<int>("ESPRESSIF_TWAI1_TXPIN")
                .Prompt("TWAI1 TX Pin")
                .Default(4);

            EspressifTwai1Rxpin = this.Config<int>("ESPRESSIF_TWAI1_RXPIN")
                .Prompt("TWAI1 RX Pin")
                .Default(5);

            SelectedEspressifTwai1Timing = this.Choice<EspressifTwai1Timing>("ESPRESSIF_TWAI1_TIMING", choice =>
            {
                choice.Prompt("TWAI1 Timing config");
                choice.Default(EspressifTwai1Timing.Value100kbits);
                choice.Help("These options control timing of TWAI1.");

                choice.Option(EspressifTwai1Timing.Value100kbits, "TWAI1_TIMING_100KBITS", "100 KBits");

                choice.Option(EspressifTwai1Timing.Value125kbits, "TWAI1_TIMING_125KBITS", "125 KBits");

                choice.Option(EspressifTwai1Timing.Value250kbits, "TWAI1_TIMING_250KBITS", "250 KBits");

                choice.Option(EspressifTwai1Timing.Value500kbits, "TWAI1_TIMING_500KBITS", "500 KBits");

                choice.Option(EspressifTwai1Timing.Value800kbits, "TWAI1_TIMING_800KBITS", "800 KBits");
            });

            EspressifTwai1Sam = this.Config<bool>("ESPRESSIF_TWAI1_SAM")
                .Prompt("TWAI1 sampling")
                .Default(false)
                .Help("The bus is sampled 3 times (recommended for low to medium speed buses\nto spikes on the bus-line).");
        }

        if (Symbols.CanLoopback.Value)
        {
            EspressifTwaiTestMode = this.Config<bool>("ESPRESSIF_TWAI_TEST_MODE")
                .Prompt("TWAI character driver loopback test mode (for testing only)")
                .Default(false)
                .Help("This enables a loopback test mode that attaches the transmitter\nto the receiver internally, being able to test the TWAI\nperipheral without any external connection.");
        }
    }
}

internal sealed class EspressifSpiConfigurationMenu : Menu
{
    public enum EspressifSpi2Mode { ModeMaster, Slave }
    public enum EspressifSpi3Mode { ModeMaster, Slave }
    public enum EspressifSpiBitbangOperationMode { Master }
    public enum EspressifSpiBitbangMode { Mode0, Mode1, Mode2, Mode3 }
    public Config<bool> EspressifSpiSwcs { get; private set; } = null!;
    public Config<bool> EspressifSpiUdcs { get; private set; } = null!;
    public Config<bool> EspressifSpi2Dma { get; private set; } = null!;
    public Config<int> EspressifSpi2DmadescNum { get; private set; } = null!;
    public Config<int> EspressifSpi2Dmathreshold { get; private set; } = null!;
    public Choice<EspressifSpi2Mode> SelectedEspressifSpi2Mode { get; private set; } = null!;
    public Config<int> EspressifSpi2SlaveBufsize { get; private set; } = null!;
    public Config<int> EspressifSpi2Cspin { get; private set; } = null!;
    public Config<int> EspressifSpi2Clkpin { get; private set; } = null!;
    public Config<int> EspressifSpi2Mosipin { get; private set; } = null!;
    public Config<int> EspressifSpi2Misopin { get; private set; } = null!;
    public Config<bool> EspressifSpi3Dma { get; private set; } = null!;
    public Config<int> EspressifSpi3DmadescNum { get; private set; } = null!;
    public Config<int> EspressifSpi3Dmathreshold { get; private set; } = null!;
    public Choice<EspressifSpi3Mode> SelectedEspressifSpi3Mode { get; private set; } = null!;
    public Config<int> EspressifSpi3SlaveBufsize { get; private set; } = null!;
    public Config<int> EspressifSpi3Cspin { get; private set; } = null!;
    public Config<int> EspressifSpi3Clkpin { get; private set; } = null!;
    public Config<int> EspressifSpi3Mosipin { get; private set; } = null!;
    public Config<int> EspressifSpi3Misopin { get; private set; } = null!;
    public Config<int> EspressifLpspi0Cspin { get; private set; } = null!;
    public Config<int> EspressifLpspi0Clkpin { get; private set; } = null!;
    public Config<int> EspressifLpspi0Mosipin { get; private set; } = null!;
    public Config<int> EspressifLpspi0Misopin { get; private set; } = null!;
    public Choice<EspressifSpiBitbangOperationMode> SelectedEspressifSpiBitbangOperationMode { get; private set; } = null!;
    public Config<int> EspressifSpiBitbangCspin { get; private set; } = null!;
    public Config<int> EspressifSpiBitbangClkpin { get; private set; } = null!;
    public Config<int> EspressifSpiBitbangMosipin { get; private set; } = null!;
    public Config<int> EspressifSpiBitbangMisopin { get; private set; } = null!;
    public Choice<EspressifSpiBitbangMode> SelectedEspressifSpiBitbangMode { get; private set; } = null!;
    public Config<bool> EspressifSpiTestMode { get; private set; } = null!;

    internal EspressifSpiConfigurationMenu() : base("SPI configuration")
    {
        if (Symbols.EspressifSpiPeriph.Value)
        {
            EspressifSpiSwcs = this.Config<bool>("ESPRESSIF_SPI_SWCS")
                .Prompt("SPI software CS")
                .Default(false)
                .Help("Use SPI software CS.");
        }

        if (EspressifSpiSwcs.Value)
        {
            if (Symbols.EspressifSpiPeriph.Value)
            {
                EspressifSpiUdcs = this.Config<bool>("ESPRESSIF_SPI_UDCS")
                    .Prompt("User defined CS")
                    .Default(false)
                    .Help("Use user-defined CS.");
            }
        }

        if (Symbols.EspressifSpi2.Value)
        {
            if (Symbols.EspressifDma.Value)
            {
                EspressifSpi2Dma = this.Config<bool>("ESPRESSIF_SPI2_DMA")
                    .Prompt("SPI2 use GDMA")
                    .Default(false)
                    .Help("Enable support for transfers using the GDMA engine.");
            }

            if (EspressifSpi2Dma.Value)
            {
                EspressifSpi2DmadescNum = this.Config<int>("ESPRESSIF_SPI2_DMADESC_NUM")
                    .Prompt("SPI2 Master GDMA maximum number of descriptors")
                    .Default(2)
                    .Help("Configure the maximum number of out-link/in-link descriptors to\nbe chained for a GDMA transfer.");
            }

            if (EspressifSpi2Dma.Value)
            {
                EspressifSpi2Dmathreshold = this.Config<int>("ESPRESSIF_SPI2_DMATHRESHOLD")
                    .Prompt("SPI2 GDMA threshold")
                    .Default(64)
                    .Help("When SPI GDMA is enabled, GDMA transfers whose size are below the\ndefined threshold will be performed by polling logic.");
            }

            SelectedEspressifSpi2Mode = this.Choice<EspressifSpi2Mode>("ESPRESSIF_SPI2_MODE", choice =>
            {
                choice.Prompt("SPI2 mode");
                choice.Default(EspressifSpi2Mode.ModeMaster);

                if (Symbols.SpiDriver.Value)
                {
                    choice.Option(EspressifSpi2Mode.ModeMaster, "ESPRESSIF_SPI2_MODE_MASTER", "SPI2 Master mode")
                        .Help("Configure SPI2 to operate in Master mode.");
                }

                if (Symbols.SpiSlave.Value)
                {
                    choice.Option(EspressifSpi2Mode.Slave, "ESPRESSIF_SPI2_SLAVE", "SPI2 Slave mode")
                        .Help("Configure SPI2 to operate in Slave mode.");
                    if (choice.Is(EspressifSpi2Mode.Slave))
                    {
                        Symbols.EspressifGpioIrq.Value = true;
                        Symbols.EspressifSpiSlave.Value = true;
                    }
                }
            });

            if (SelectedEspressifSpi2Mode.Is(EspressifSpi2Mode.Slave))
            {
                EspressifSpi2SlaveBufsize = this.Config<int>("ESPRESSIF_SPI2_SLAVE_BUFSIZE")
                    .Prompt("SPI2 Slave buffer size")
                    .Default(2048)
                    .Help("Configure the size of SPI2 Slave controller's internal buffers.");
            }

            EspressifSpi2Cspin = this.Config<int>("ESPRESSIF_SPI2_CSPIN")
                .Prompt("SPI2 CS Pin")
                .Default(10, when: static () => Symbols.ArchChipEsp32c3.Value)
                .Default(16, when: static () => Symbols.ArchChipEsp32c6.Value)
                .Default(1, when: static () => Symbols.ArchChipEsp32h2.Value)
                .Default(28, when: static () => Symbols.ArchChipEsp32p4.Value)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("21"), when: static () => Symbols.ArchChipEsp32c3.Value)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("30"), when: static () => Symbols.ArchChipEsp32c6.Value)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("27"), when: static () => Symbols.ArchChipEsp32h2.Value)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("54"), when: static () => Symbols.ArchChipEsp32p4.Value);

            EspressifSpi2Clkpin = this.Config<int>("ESPRESSIF_SPI2_CLKPIN")
                .Prompt("SPI2 CLK Pin")
                .Default(6, when: static () => Symbols.ArchChipEsp32c3.Value)
                .Default(6, when: static () => Symbols.ArchChipEsp32c6.Value)
                .Default(4, when: static () => Symbols.ArchChipEsp32h2.Value)
                .Default(30, when: static () => Symbols.ArchChipEsp32p4.Value)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("21"), when: static () => Symbols.ArchChipEsp32c3.Value)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("30"), when: static () => Symbols.ArchChipEsp32c6.Value)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("27"), when: static () => Symbols.ArchChipEsp32h2.Value)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("54"), when: static () => Symbols.ArchChipEsp32p4.Value);

            EspressifSpi2Mosipin = this.Config<int>("ESPRESSIF_SPI2_MOSIPIN")
                .Prompt("SPI2 MOSI Pin")
                .Default(7, when: static () => Symbols.ArchChipEsp32c3.Value)
                .Default(7, when: static () => Symbols.ArchChipEsp32c6.Value)
                .Default(5, when: static () => Symbols.ArchChipEsp32h2.Value)
                .Default(29, when: static () => Symbols.ArchChipEsp32p4.Value)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("21"), when: static () => Symbols.ArchChipEsp32c3.Value)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("30"), when: static () => Symbols.ArchChipEsp32c6.Value)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("27"), when: static () => Symbols.ArchChipEsp32h2.Value)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("54"), when: static () => Symbols.ArchChipEsp32p4.Value);

            EspressifSpi2Misopin = this.Config<int>("ESPRESSIF_SPI2_MISOPIN")
                .Prompt("SPI2 MISO Pin")
                .Default(2, when: static () => Symbols.ArchChipEsp32c3.Value)
                .Default(2, when: static () => Symbols.ArchChipEsp32c6.Value)
                .Default(0, when: static () => Symbols.ArchChipEsp32h2.Value)
                .Default(31, when: static () => Symbols.ArchChipEsp32p4.Value)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("21"), when: static () => Symbols.ArchChipEsp32c3.Value)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("30"), when: static () => Symbols.ArchChipEsp32c6.Value)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("27"), when: static () => Symbols.ArchChipEsp32h2.Value)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("54"), when: static () => Symbols.ArchChipEsp32p4.Value);
        }

        if (Symbols.EspressifSpi3.Value)
        {
            if (Symbols.EspressifDma.Value)
            {
                EspressifSpi3Dma = this.Config<bool>("ESPRESSIF_SPI3_DMA")
                    .Prompt("SPI3 use GDMA")
                    .Default(false)
                    .Help("Enable support for transfers using the GDMA engine.");
            }

            if (EspressifSpi3Dma.Value)
            {
                EspressifSpi3DmadescNum = this.Config<int>("ESPRESSIF_SPI3_DMADESC_NUM")
                    .Prompt("SPI3 Master GDMA maximum number of descriptors")
                    .Default(2)
                    .Help("Configure the maximum number of out-link/in-link descriptors to\nbe chained for a GDMA transfer.");
            }

            if (EspressifSpi3Dma.Value)
            {
                EspressifSpi3Dmathreshold = this.Config<int>("ESPRESSIF_SPI3_DMATHRESHOLD")
                    .Prompt("SPI3 GDMA threshold")
                    .Default(64)
                    .Help("When SPI GDMA is enabled, GDMA transfers whose size are below the\ndefined threshold will be performed by polling logic.");
            }

            SelectedEspressifSpi3Mode = this.Choice<EspressifSpi3Mode>("ESPRESSIF_SPI3_MODE", choice =>
            {
                choice.Prompt("SPI3 mode");
                choice.Default(EspressifSpi3Mode.ModeMaster);

                if (Symbols.SpiDriver.Value)
                {
                    choice.Option(EspressifSpi3Mode.ModeMaster, "ESPRESSIF_SPI3_MODE_MASTER", "SPI3 Master mode")
                        .Help("Configure SPI3 to operate in Master mode.");
                }

                if (Symbols.SpiSlave.Value)
                {
                    choice.Option(EspressifSpi3Mode.Slave, "ESPRESSIF_SPI3_SLAVE", "SPI3 Slave mode")
                        .Help("Configure SPI3 to operate in Slave mode.");
                    if (choice.Is(EspressifSpi3Mode.Slave))
                    {
                        Symbols.EspressifGpioIrq.Value = true;
                        Symbols.EspressifSpiSlave.Value = true;
                    }
                }
            });

            if (SelectedEspressifSpi3Mode.Is(EspressifSpi3Mode.Slave))
            {
                EspressifSpi3SlaveBufsize = this.Config<int>("ESPRESSIF_SPI3_SLAVE_BUFSIZE")
                    .Prompt("SPI3 Slave buffer size")
                    .Default(2048)
                    .Help("Configure the size of SPI3 Slave controller's internal buffers.");
            }

            EspressifSpi3Cspin = this.Config<int>("ESPRESSIF_SPI3_CSPIN")
                .Prompt("SPI3 CS Pin")
                .Default(20, when: static () => Symbols.ArchChipEsp32p4.Value)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("54"), when: static () => Symbols.ArchChipEsp32p4.Value);

            EspressifSpi3Clkpin = this.Config<int>("ESPRESSIF_SPI3_CLKPIN")
                .Prompt("SPI3 CLK Pin")
                .Default(22, when: static () => Symbols.ArchChipEsp32p4.Value)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("54"), when: static () => Symbols.ArchChipEsp32p4.Value);

            EspressifSpi3Mosipin = this.Config<int>("ESPRESSIF_SPI3_MOSIPIN")
                .Prompt("SPI3 MOSI Pin")
                .Default(21, when: static () => Symbols.ArchChipEsp32p4.Value)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("54"), when: static () => Symbols.ArchChipEsp32p4.Value);

            EspressifSpi3Misopin = this.Config<int>("ESPRESSIF_SPI3_MISOPIN")
                .Prompt("SPI3 MISO Pin")
                .Default(27, when: static () => Symbols.ArchChipEsp32p4.Value)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("54"), when: static () => Symbols.ArchChipEsp32p4.Value);
        }

        if (Symbols.EspressifLpspi0.Value)
        {
            EspressifLpspi0Cspin = this.Config<int>("ESPRESSIF_LPSPI0_CSPIN")
                .Prompt("LP SPI CS Pin")
                .Default(4, when: static () => Symbols.ArchChipEsp32p4.Value)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("15"), when: static () => Symbols.ArchChipEsp32p4.Value);

            EspressifLpspi0Clkpin = this.Config<int>("ESPRESSIF_LPSPI0_CLKPIN")
                .Prompt("LP SPI CLK Pin")
                .Default(8, when: static () => Symbols.ArchChipEsp32p4.Value)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("15"), when: static () => Symbols.ArchChipEsp32p4.Value);

            EspressifLpspi0Mosipin = this.Config<int>("ESPRESSIF_LPSPI0_MOSIPIN")
                .Prompt("LP SPI MOSI Pin")
                .Default(7, when: static () => Symbols.ArchChipEsp32p4.Value)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("15"), when: static () => Symbols.ArchChipEsp32p4.Value);

            EspressifLpspi0Misopin = this.Config<int>("ESPRESSIF_LPSPI0_MISOPIN")
                .Prompt("LP SPI MISO Pin")
                .Default(6, when: static () => Symbols.ArchChipEsp32p4.Value)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("15"), when: static () => Symbols.ArchChipEsp32p4.Value);
        }

        if (Symbols.EspressifSpiBitbang.Value)
        {
            SelectedEspressifSpiBitbangOperationMode = this.Choice<EspressifSpiBitbangOperationMode>("ESPRESSIF_SPI_BITBANG_OPERATION_MODE", choice =>
            {
                choice.Prompt("SPI Bitbang mode");
                choice.Default(EspressifSpiBitbangOperationMode.Master);

                if (Symbols.SpiDriver.Value)
                {
                    choice.Option(EspressifSpiBitbangOperationMode.Master, "ESPRESSIF_SPI_BITBANG_OPERATION_MODE_MASTER", "SPI Bitbang Master mode")
                        .Help("Configure SPI Bitbang to operate in Master mode.");
                }
            });

            EspressifSpiBitbangCspin = this.Config<int>("ESPRESSIF_SPI_BITBANG_CSPIN")
                .Prompt("SPI Bitbang CS Pin")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("21"), when: static () => Symbols.ArchChipEsp32c3.Value)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("30"), when: static () => Symbols.ArchChipEsp32c6.Value)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("27"), when: static () => Symbols.ArchChipEsp32h2.Value)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("54"), when: static () => Symbols.ArchChipEsp32p4.Value);

            EspressifSpiBitbangClkpin = this.Config<int>("ESPRESSIF_SPI_BITBANG_CLKPIN")
                .Prompt("SPI Bitbang CLK Pin")
                .Default(1)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("21"), when: static () => Symbols.ArchChipEsp32c3.Value)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("30"), when: static () => Symbols.ArchChipEsp32c6.Value)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("27"), when: static () => Symbols.ArchChipEsp32h2.Value)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("54"), when: static () => Symbols.ArchChipEsp32p4.Value);

            EspressifSpiBitbangMosipin = this.Config<int>("ESPRESSIF_SPI_BITBANG_MOSIPIN")
                .Prompt("SPI Bitbang MOSI Pin")
                .Default(2)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("21"), when: static () => Symbols.ArchChipEsp32c3.Value)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("30"), when: static () => Symbols.ArchChipEsp32c6.Value)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("27"), when: static () => Symbols.ArchChipEsp32h2.Value)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("54"), when: static () => Symbols.ArchChipEsp32p4.Value);

            EspressifSpiBitbangMisopin = this.Config<int>("ESPRESSIF_SPI_BITBANG_MISOPIN")
                .Prompt("SPI Bitbang MISO Pin")
                .Default(3)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("21"), when: static () => Symbols.ArchChipEsp32c3.Value)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("30"), when: static () => Symbols.ArchChipEsp32c6.Value)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("27"), when: static () => Symbols.ArchChipEsp32h2.Value)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("54"), when: static () => Symbols.ArchChipEsp32p4.Value);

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

        if (Symbols.SystemSpitool.Raw)
        {
            if (Symbols.EspressifSpiPeriph.Value)
            {
                EspressifSpiTestMode = this.Config<bool>("ESPRESSIF_SPI_TEST_MODE")
                    .Prompt("SPI driver loopback test mode (for testing only)")
                    .Default(false)
                    .Help("This enables a loopback test mode that attaches the transmitter\nto the receiver internally, being able to test the SPI\nperipheral without any external connection.");
            }
        }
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
            .Help("This option enables keeping track of the IRAM-enabled interrupts by\nregistering its execution when non-IRAM interrupts are disabled. It\nkeeps track of the IRQ executed and register how many times since\nboot it was executed. Generally used for testing.");
    }
}

internal sealed class EspressifSpiFlashConfigurationMenu : Menu
{
    public enum EspressifFlashMode { Dio, Dout, Qio, Qout }
    public enum EspressifFlashFreq { Value80m, Value64m, Value40m, Value26m, Value20m }
    public Choice<EspressifFlashMode> SelectedEspressifFlashMode { get; private set; } = null!;
    public Choice<EspressifFlashFreq> SelectedEspressifFlashFreq { get; private set; } = null!;
    public Config<string> EspressifFlashFreq2 { get; private set; } = null!;
    public Config<bool> EspressifSpiFlashUseRomCode { get; private set; } = null!;
    public Config<bool> EspressifSpiFlashUse32bitAddress { get; private set; } = null!;

    internal EspressifSpiFlashConfigurationMenu() : base("SPI Flash Configuration")
    {
        SelectedEspressifFlashMode = this.Choice<EspressifFlashMode>("ESPRESSIF_FLASH_MODE", choice =>
        {
            choice.Prompt("SPI Flash mode");
            choice.Default(EspressifFlashMode.Dio);
            choice.Help("These options control how many I/O pins are used for communication with the attached SPI Flash chip.\nThe option selected here is then used by esptool when flashing.");

            choice.Option(EspressifFlashMode.Dio, "ESPRESSIF_FLASH_MODE_DIO", "Dual IO (DIO)");

            choice.Option(EspressifFlashMode.Dout, "ESPRESSIF_FLASH_MODE_DOUT", "Dual Output (DOUT)");

            choice.Option(EspressifFlashMode.Qio, "ESPRESSIF_FLASH_MODE_QIO", "Quad IO (QIO)");

            choice.Option(EspressifFlashMode.Qout, "ESPRESSIF_FLASH_MODE_QOUT", "Quad Output (QOUT)");
        });

        SelectedEspressifFlashFreq = this.Choice<EspressifFlashFreq>("ESPRESSIF_FLASH_FREQ", choice =>
        {
            choice.Prompt("SPI Flash frequency");
            choice.Default(EspressifFlashFreq.Value40m, when: static () => Symbols.Esp32p4RevMin0.Value);
            choice.Default(EspressifFlashFreq.Value40m, when: static () => Symbols.ArchChipEsp32p4.Value && Symbols.EspressifIdfEnvFpga.Value);
            choice.Default(EspressifFlashFreq.Value80m, when: static () => Symbols.ArchChipEsp32c3.Value || Symbols.ArchChipEsp32c6.Value || Symbols.ArchChipEsp32p4.Value);
            choice.Default(EspressifFlashFreq.Value64m, when: static () => Symbols.ArchChipEsp32h2.Value);
            choice.Help("SPI Flash frequency.");

            if (Symbols.ArchChipEsp32c3.Value || Symbols.ArchChipEsp32c6.Value || Symbols.ArchChipEsp32p4.Value)
            {
                if (!Symbols.Esp32p4RevMin0.Value)
                {
                    choice.Option(EspressifFlashFreq.Value80m, "ESPRESSIF_FLASH_FREQ_80M", "80 MHz");
                }
            }

            if (Symbols.ArchChipEsp32h2.Value)
            {
                choice.Option(EspressifFlashFreq.Value64m, "ESPRESSIF_FLASH_FREQ_64M", "64 MHz");
            }

            if (Symbols.ArchChipEsp32c3.Value || Symbols.ArchChipEsp32c6.Value || Symbols.ArchChipEsp32p4.Value)
            {
                choice.Option(EspressifFlashFreq.Value40m, "ESPRESSIF_FLASH_FREQ_40M", "40 MHz");
            }

            if (Symbols.ArchChipEsp32c3.Value || Symbols.ArchChipEsp32c6.Value)
            {
                choice.Option(EspressifFlashFreq.Value26m, "ESPRESSIF_FLASH_FREQ_26M", "26 MHz");
            }

            if (Symbols.ArchChipEsp32c3.Value || Symbols.ArchChipEsp32c6.Value || Symbols.ArchChipEsp32p4.Value)
            {
                choice.Option(EspressifFlashFreq.Value20m, "ESPRESSIF_FLASH_FREQ_20M", "20 MHz");
            }
        });

        EspressifFlashFreq2 = this.Config<string>("ESPRESSIF_FLASH_FREQ")
            .Default("80m", when: static () => Symbols.EspressifFlashFreq120M.Value)
            .Default("80m", when: () => SelectedEspressifFlashFreq.Is(EspressifFlashFreq.Value80m))
            .Default("60m", when: static () => Symbols.EspressifFlashFreq60M.Raw)
            .Default("48m", when: () => SelectedEspressifFlashFreq.Is(EspressifFlashFreq.Value64m))
            .Default("48m", when: static () => Symbols.EspressifFlashFreq48M.Raw)
            .Default("24m", when: static () => Symbols.EspressifFlashFreq32M.Raw)
            .Default("30m", when: static () => Symbols.EspressifFlashFreq30M.Raw)
            .Default("24m", when: static () => Symbols.EspressifFlashFreq24M.Raw)
            .Default("40m", when: () => SelectedEspressifFlashFreq.Is(EspressifFlashFreq.Value40m))
            .Default("26m", when: () => SelectedEspressifFlashFreq.Is(EspressifFlashFreq.Value26m))
            .Default("20m", when: () => SelectedEspressifFlashFreq.Is(EspressifFlashFreq.Value20m))
            .Default("12m", when: static () => Symbols.EspressifFlashFreq16M.Raw)
            .Default("20m");

        if (Symbols.ArchChipEsp32c3.Value)
        {
            EspressifSpiFlashUseRomCode = this.Config<bool>("ESPRESSIF_SPI_FLASH_USE_ROM_CODE")
                .Prompt("Use SPI flash driver in ROM")
                .Default(false)
                .Help("Use functions in ROM for SPI flash driver instead of\nsource code.");
        }

        EspressifSpiFlashUse32bitAddress = this.Config<bool>("ESPRESSIF_SPI_FLASH_USE_32BIT_ADDRESS")
            .Prompt("SPI flash uses 32-bit address")
            .Default(false)
            .Help("SPI flash driver in ROM only support 24-bit address access,\nif select the option, it will force to use source code instead\nof functions in ROM, so that SPI flash driver can access full\n32-bit address.");
    }
}

internal sealed class EspressifUserStorageMtdConfigurationMenu : Menu
{
    public Config<bool> EspressifMtd { get; private set; } = null!;
    public Config<int> EspressifSpiflashMtdBlksize { get; private set; } = null!;
    public Config<bool> EspressifStorageMtdDebug { get; private set; } = null!;
    public Config<Hex> EspressifStorageMtdOffset { get; private set; } = null!;
    public Config<Hex> EspressifStorageMtdSize { get; private set; } = null!;

    internal EspressifUserStorageMtdConfigurationMenu() : base("User Storage MTD Configuration")
    {
        EspressifMtd = this.Config<bool>("ESPRESSIF_MTD")
            .Prompt("MTD driver")
            .Default(true)
            .Help("Initialize an MTD driver for the SPI Flash, which will\nadd an entry at /dev for application access from userspace.");
        if (Symbols.EspressifMtd.Value)
        {
            Symbols.Mtd.Value = true;
            Symbols.MtdByteWrite.Value = true;
            Symbols.MtdPartition.Value = true;
        }

        if (EspressifMtd.Value)
        {
            EspressifSpiflashMtdBlksize = this.Config<int>("ESPRESSIF_SPIFLASH_MTD_BLKSIZE")
                .Prompt("Storage MTD block size")
                .Default(64)
                .Help("Block size for MTD driver in kB. This size must be divisible by 2");
        }

        if (EspressifMtd.Value && Symbols.DebugFsInfo.Value)
        {
            EspressifStorageMtdDebug = this.Config<bool>("ESPRESSIF_STORAGE_MTD_DEBUG")
                .Prompt("Storage MTD Debug")
                .Default(false)
                .Help("If this option is enabled, Storage MTD driver read and write functions\nwill output input parameters and return values (if applicable).");
        }

        if (EspressifMtd.Value)
        {
            EspressifStorageMtdOffset = this.Config<Hex>("ESPRESSIF_STORAGE_MTD_OFFSET")
                .Prompt("Storage MTD base address in SPI Flash")
                .Default(static () => RuleValue.From("0x180000"), when: static () => !Symbols.EspressifBootloaderMcuboot.Value)
                .Default(static () => RuleValue.From("0x300000"), when: static () => Symbols.EspressifBootloaderMcuboot.Value)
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

internal sealed class EspressifRtcConfigurationMenu : Menu
{
    public enum EspressifRtcClkSrc { IntRc, ExtXtal, ExtOsc, Int8md256 }
    public Choice<EspressifRtcClkSrc> SelectedEspressifRtcClkSrc { get; private set; } = null!;

    internal EspressifRtcConfigurationMenu() : base("RTC Configuration")
    {
        SelectedEspressifRtcClkSrc = this.Choice<EspressifRtcClkSrc>("ESPRESSIF_RTC_CLK_SRC", choice =>
        {
            choice.Prompt("RTC clock source");
            choice.Default(EspressifRtcClkSrc.IntRc);
            choice.Help("Choose which clock is used as RTC clock source.\n\n- \"Internal 90KHz oscillator\" option provides lowest deep sleep current\n        consumption, and does not require extra external components. However\n        frequency stability with respect to temperature is poor, so time may\n        drift in deep/light sleep modes.\n- \"External 32KHz crystal\" provides better frequency stability, at the\n        expense of slightly higher (1uA) deep sleep current consumption.\n- \"External 32KHz oscillator\" allows using 32KHz clock generated by an\n        external circuit. In this case, external clock signal must be connected\n        to 32K_XN pin. Amplitude should be <1.2V in case of sine wave signal,\n        and <1V in case of square wave signal. Common mode voltage should be\n        0.1 < Vcm < 0.5Vamp, where Vamp is the signal amplitude.\n        Additionally, 1nF capacitor must be connected between 32K_XP pin and\n        ground. 32K_XP pin can not be used as a GPIO in this case.\n- \"Internal 8.5MHz oscillator divided by 256\" option results in higher\n        deep sleep current (by 5uA) but has better frequency stability than\n        the internal 90KHz oscillator. It does not require external components.");

            choice.Option(EspressifRtcClkSrc.IntRc, "ESPRESSIF_RTC_CLK_INT_RC", "Internal 90KHz RC oscillator");

            choice.Option(EspressifRtcClkSrc.ExtXtal, "ESPRESSIF_RTC_CLK_EXT_XTAL", "External 32KHz crystal");
            if (choice.Is(EspressifRtcClkSrc.ExtXtal))
            {
                Symbols.EspSystemRtcExtXtal.Raw = "y";
            }

            choice.Option(EspressifRtcClkSrc.ExtOsc, "ESPRESSIF_RTC_CLK_EXT_OSC", "External 32KHz oscillator at 32K_XN pin");
            if (choice.Is(EspressifRtcClkSrc.ExtOsc))
            {
                Symbols.EspSystemRtcExtXtal.Raw = "y";
            }

            choice.Option(EspressifRtcClkSrc.Int8md256, "ESPRESSIF_RTC_CLK_INT_8MD256", "Internal 8.5MHz oscillator, divided by 256 (~33kHz)");
        });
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

    internal EspressifLedcConfigurationMenu() : base("LEDC configuration")
    {
        EspressifLedcHpoint = this.Config<Hex>("ESPRESSIF_LEDC_HPOINT")
            .Prompt("LEDC hpoint value")
            .Default(static () => RuleValue.From("0x0000"))
            .Range(static () => RuleValue.From("0x0"), static () => RuleValue.From("0xfffff"));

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
                .Default(13)
                .Range(static () => RuleValue.From("1"), static () => RuleValue.From("14"), when: static () => Symbols.ArchChipEsp32c3.Value && !(Symbols.ArchChipEsp32c6.Value || Symbols.ArchChipEsp32h2.Value))
                .Range(static () => RuleValue.From("1"), static () => RuleValue.From("20"), when: static () => !Symbols.ArchChipEsp32c3.Value && (Symbols.ArchChipEsp32c6.Value || Symbols.ArchChipEsp32h2.Value))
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
                .Default(13)
                .Range(static () => RuleValue.From("1"), static () => RuleValue.From("14"), when: static () => Symbols.ArchChipEsp32c3.Value && !(Symbols.ArchChipEsp32c6.Value || Symbols.ArchChipEsp32h2.Value))
                .Range(static () => RuleValue.From("1"), static () => RuleValue.From("20"), when: static () => !Symbols.ArchChipEsp32c3.Value && (Symbols.ArchChipEsp32c6.Value || Symbols.ArchChipEsp32h2.Value))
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
                .Default(13)
                .Range(static () => RuleValue.From("1"), static () => RuleValue.From("14"), when: static () => Symbols.ArchChipEsp32c3.Value && !(Symbols.ArchChipEsp32c6.Value || Symbols.ArchChipEsp32h2.Value))
                .Range(static () => RuleValue.From("1"), static () => RuleValue.From("20"), when: static () => !Symbols.ArchChipEsp32c3.Value && (Symbols.ArchChipEsp32c6.Value || Symbols.ArchChipEsp32h2.Value))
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
                .Default(13)
                .Range(static () => RuleValue.From("1"), static () => RuleValue.From("14"), when: static () => Symbols.ArchChipEsp32c3.Value && !(Symbols.ArchChipEsp32c6.Value || Symbols.ArchChipEsp32h2.Value))
                .Range(static () => RuleValue.From("1"), static () => RuleValue.From("20"), when: static () => !Symbols.ArchChipEsp32c3.Value && (Symbols.ArchChipEsp32c6.Value || Symbols.ArchChipEsp32h2.Value))
                .Help("Timer resolution in bits. The resolution is the number of bits used to by the timer\ncounter to generate the PWM signal. The duty cycle provided by the upper layers\nwill be scaled to fit the resolution.");
        }

        EspressifLedcChannel0Pin = this.Config<int>("ESPRESSIF_LEDC_CHANNEL0_PIN")
            .Prompt("Channel 0 pin")
            .Default(2);

        EspressifLedcChannel1Pin = this.Config<int>("ESPRESSIF_LEDC_CHANNEL1_PIN")
            .Prompt("Channel 1 pin")
            .Default(3);

        EspressifLedcChannel2Pin = this.Config<int>("ESPRESSIF_LEDC_CHANNEL2_PIN")
            .Prompt("Channel 2 pin")
            .Default(4);

        EspressifLedcChannel3Pin = this.Config<int>("ESPRESSIF_LEDC_CHANNEL3_PIN")
            .Prompt("Channel 3 pin")
            .Default(5);

        if (Symbols.PwmNchannels.Raw > RuleValue.From("1"))
        {
            EspressifLedcChannel4Pin = this.Config<int>("ESPRESSIF_LEDC_CHANNEL4_PIN")
                .Prompt("Channel 4 pin")
                .Default(6);

            EspressifLedcChannel5Pin = this.Config<int>("ESPRESSIF_LEDC_CHANNEL5_PIN")
                .Prompt("Channel 5 pin")
                .Default(7);
        }
    }
}

internal sealed class EspressifTouchSensorConfigurationMenu : Menu
{
    public enum EspTouchMode { OneShot, Continuous }
    public Config<bool> EspTouchChannel1 { get; private set; } = null!;
    public Config<bool> EspTouchChannel2 { get; private set; } = null!;
    public Config<bool> EspTouchChannel3 { get; private set; } = null!;
    public Config<bool> EspTouchChannel4 { get; private set; } = null!;
    public Config<bool> EspTouchChannel5 { get; private set; } = null!;
    public Config<bool> EspTouchChannel6 { get; private set; } = null!;
    public Config<bool> EspTouchChannel7 { get; private set; } = null!;
    public Config<bool> EspTouchChannel8 { get; private set; } = null!;
    public Config<bool> EspTouchChannel9 { get; private set; } = null!;
    public Config<bool> EspTouchChannel10 { get; private set; } = null!;
    public Config<bool> EspTouchChannel11 { get; private set; } = null!;
    public Config<bool> EspTouchChannel12 { get; private set; } = null!;
    public Config<bool> EspTouchChannel13 { get; private set; } = null!;
    public Config<bool> EspTouchChannel14 { get; private set; } = null!;
    public Choice<EspTouchMode> SelectedEspTouchMode { get; private set; } = null!;
    public Config<bool> EspTouchIrq { get; private set; } = null!;
    public Config<bool> EspTouchInverted { get; private set; } = null!;
    public Config<bool> EspTouchFilter { get; private set; } = null!;
    public Config<int> EspTouchDenoiseLvl { get; private set; } = null!;

    internal EspressifTouchSensorConfigurationMenu() : base("Touch Sensor Configuration")
    {
        EspTouchChannel1 = this.Config<bool>("ESP_TOUCH_CHANNEL1")
            .Prompt("Touch Sensor Channel 1(IO2)")
            .Default(false)
            .Help("Enable touch sensor channel 1 (IO2).");

        EspTouchChannel2 = this.Config<bool>("ESP_TOUCH_CHANNEL2")
            .Prompt("Touch Sensor Channel 2(IO3)")
            .Default(false)
            .Help("Enable touch sensor channel 2 (IO3).");

        EspTouchChannel3 = this.Config<bool>("ESP_TOUCH_CHANNEL3")
            .Prompt("Touch Sensor Channel 3(IO4)")
            .Default(false)
            .Help("Enable touch sensor channel 3 (IO4).");

        EspTouchChannel4 = this.Config<bool>("ESP_TOUCH_CHANNEL4")
            .Prompt("Touch Sensor Channel 4(IO5)")
            .Default(false)
            .Help("Enable touch sensor channel 4 (IO5).");

        EspTouchChannel5 = this.Config<bool>("ESP_TOUCH_CHANNEL5")
            .Prompt("Touch Sensor Channel 5(IO6)")
            .Default(false)
            .Help("Enable touch sensor channel 5 (IO6).");

        EspTouchChannel6 = this.Config<bool>("ESP_TOUCH_CHANNEL6")
            .Prompt("Touch Sensor Channel 6(IO7)")
            .Default(false)
            .Help("Enable touch sensor channel 6 (IO7).");

        EspTouchChannel7 = this.Config<bool>("ESP_TOUCH_CHANNEL7")
            .Prompt("Touch Sensor Channel 7(IO8)")
            .Default(false)
            .Help("Enable touch sensor channel 7 (IO8).");

        EspTouchChannel8 = this.Config<bool>("ESP_TOUCH_CHANNEL8")
            .Prompt("Touch Sensor Channel 8(IO9)")
            .Default(false)
            .Help("Enable touch sensor channel 8 (IO9).");

        EspTouchChannel9 = this.Config<bool>("ESP_TOUCH_CHANNEL9")
            .Prompt("Touch Sensor Channel 9(IO10)")
            .Default(false)
            .Help("Enable touch sensor channel 9 (IO10).");

        EspTouchChannel10 = this.Config<bool>("ESP_TOUCH_CHANNEL10")
            .Prompt("Touch Sensor Channel 10(IO11)")
            .Default(false)
            .Help("Enable touch sensor channel 10 (IO11).");

        EspTouchChannel11 = this.Config<bool>("ESP_TOUCH_CHANNEL11")
            .Prompt("Touch Sensor Channel 11(IO12)")
            .Default(false)
            .Help("Enable touch sensor channel 11 (IO12).");

        EspTouchChannel12 = this.Config<bool>("ESP_TOUCH_CHANNEL12")
            .Prompt("Touch Sensor Channel 12(IO13)")
            .Default(false)
            .Help("Enable touch sensor channel 12 (IO13).");

        EspTouchChannel13 = this.Config<bool>("ESP_TOUCH_CHANNEL13")
            .Prompt("Touch Sensor Channel 13(IO14)")
            .Default(false)
            .Help("Enable touch sensor channel 13 (IO14).");

        EspTouchChannel14 = this.Config<bool>("ESP_TOUCH_CHANNEL14")
            .Prompt("Touch Sensor Channel 14(IO15)")
            .Default(false)
            .Help("Enable touch sensor channel 14 (IO15).");

        SelectedEspTouchMode = this.Choice<EspTouchMode>("ESP_TOUCH_MODE", choice =>
        {
            choice.Prompt("Touch Sensor Mode");
            choice.Default(EspTouchMode.Continuous);
            choice.Help("Select operating mode for touch sensor.");

            choice.Option(EspTouchMode.OneShot, "ESP_TOUCH_MODE_ONE_SHOT", "One-Shot Mode");

            choice.Option(EspTouchMode.Continuous, "ESP_TOUCH_MODE_CONTINUOUS", "Continuous Mode");
        });

        if (Symbols.ArchIrqbuttons.Value)
        {
            EspTouchIrq = this.Config<bool>("ESP_TOUCH_IRQ")
                .Prompt("Enable touch pad interrupts")
                .Default(false)
                .Help("Enable interrupt support for the touch pads.");
        }

        EspTouchInverted = this.Config<bool>("ESP_TOUCH_INVERTED")
            .Prompt("Touch pad inverted threshold detection")
            .Default(false)
            .Help("Detect touch activity when read value is lower than threshold.");

        EspTouchFilter = this.Config<bool>("ESP_TOUCH_FILTER")
            .Prompt("Touch pad filter")
            .Default(true)
            .Help("Enable internal filter for the touch pads.");

        if (EspTouchFilter.Value)
        {
            EspTouchDenoiseLvl = this.Config<int>("ESP_TOUCH_DENOISE_LVL")
                .Prompt("Touch pad denoise level")
                .Default(1)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("4"))
                .Help("Internal denoise level for the touch pads.");
        }
    }
}

internal sealed class EspressifI2sConfigurationMenu : Menu
{
    public enum EspressifI2s0Role { Master, Slave }
    public enum EspressifI2s0DataBitWidth { Value8bit, Value16bit, Value24bit, Value32bit }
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
    public Config<int> I2sDmadescNum { get; private set; } = null!;

    internal EspressifI2sConfigurationMenu() : base("I2S Configuration")
    {
        EspressifI2sMaxinflight = this.Config<int>("ESPRESSIF_I2S_MAXINFLIGHT")
            .Prompt("I2S queue size")
            .Default(4)
            .Help("This is the total number of transfers, both RX and TX, that can be\nenqueued before the caller is required to wait.  This setting\ndetermines the number certain queue data structures that will be\npre-allocated.");

        if (Symbols.EspressifI2s0.Value)
        {
            EspressifI2s0Rx = this.Config<bool>("ESPRESSIF_I2S0_RX")
                .Prompt("Enable I2S receiver")
                .Default(true)
                .Help("Enable I2S receiver (port 0)");

            EspressifI2s0Tx = this.Config<bool>("ESPRESSIF_I2S0_TX")
                .Prompt("Enable I2S transmitter")
                .Default(true)
                .Help("Enable I2S transmitter (port 0)");

            SelectedEspressifI2s0Role = this.Choice<EspressifI2s0Role>("ESPRESSIF_I2S0_ROLE", choice =>
            {
                choice.Prompt("I2S0 role");
                choice.Default(EspressifI2s0Role.Master);
                choice.Help("Selects the operation role of the I2S0.");

                choice.Option(EspressifI2s0Role.Master, "ESPRESSIF_I2S0_ROLE_MASTER", "Master");

                choice.Option(EspressifI2s0Role.Slave, "ESPRESSIF_I2S0_ROLE_SLAVE", "Slave");
            });

            SelectedEspressifI2s0DataBitWidth = this.Choice<EspressifI2s0DataBitWidth>("ESPRESSIF_I2S0_DATA_BIT_WIDTH", choice =>
            {
                choice.Prompt("Bit width");
                choice.Default(EspressifI2s0DataBitWidth.Value16bit);
                choice.Help("Selects the valid data bits per sample.\nNote that this option may be overwritten by the audio\naccording to the bit width of the file being played");

                choice.Option(EspressifI2s0DataBitWidth.Value8bit, "ESPRESSIF_I2S0_DATA_BIT_WIDTH_8BIT", "8 bits");

                choice.Option(EspressifI2s0DataBitWidth.Value16bit, "ESPRESSIF_I2S0_DATA_BIT_WIDTH_16BIT", "16 bits");

                choice.Option(EspressifI2s0DataBitWidth.Value24bit, "ESPRESSIF_I2S0_DATA_BIT_WIDTH_24BIT", "24 bits");

                choice.Option(EspressifI2s0DataBitWidth.Value32bit, "ESPRESSIF_I2S0_DATA_BIT_WIDTH_32BIT", "32 bits");
            });

            EspressifI2s0SampleRate = this.Config<int>("ESPRESSIF_I2S0_SAMPLE_RATE")
                .Prompt("I2S0 sample rate")
                .Default(44100)
                .Range(static () => RuleValue.From("8000"), static () => RuleValue.From("48000"))
                .Help("Selects the sample rate.\nNote that this option may be overwritten by the audio\naccording to the bit width of the file being played");

            EspressifI2s0Bclkpin = this.Config<int>("ESPRESSIF_I2S0_BCLKPIN")
                .Prompt("I2S0 BCLK pin")
                .Default(4)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("21"), when: static () => Symbols.ArchChipEsp32c3.Value)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("30"), when: static () => Symbols.ArchChipEsp32c6.Value)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("27"), when: static () => Symbols.ArchChipEsp32h2.Value)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("54"), when: static () => Symbols.ArchChipEsp32p4.Value);

            EspressifI2s0Wspin = this.Config<int>("ESPRESSIF_I2S0_WSPIN")
                .Prompt("I2S0 WS pin")
                .Default(5)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("21"), when: static () => Symbols.ArchChipEsp32c3.Value)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("30"), when: static () => Symbols.ArchChipEsp32c6.Value)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("27"), when: static () => Symbols.ArchChipEsp32h2.Value)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("54"), when: static () => Symbols.ArchChipEsp32p4.Value);

            if (EspressifI2s0Rx.Value)
            {
                EspressifI2s0Dinpin = this.Config<int>("ESPRESSIF_I2S0_DINPIN")
                    .Prompt("I2S0 DIN pin")
                    .Default(19, when: static () => !Symbols.ArchChipEsp32h2.Value)
                    .Default(11, when: static () => Symbols.ArchChipEsp32h2.Value)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("21"), when: static () => Symbols.ArchChipEsp32c3.Value)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("30"), when: static () => Symbols.ArchChipEsp32c6.Value)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("27"), when: static () => Symbols.ArchChipEsp32h2.Value)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("54"), when: static () => Symbols.ArchChipEsp32p4.Value);
            }

            if (EspressifI2s0Tx.Value)
            {
                EspressifI2s0Doutpin = this.Config<int>("ESPRESSIF_I2S0_DOUTPIN")
                    .Prompt("I2S0 DOUT pin")
                    .Default(18, when: static () => !Symbols.ArchChipEsp32h2.Value)
                    .Default(10, when: static () => Symbols.ArchChipEsp32h2.Value)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("21"), when: static () => Symbols.ArchChipEsp32c3.Value)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("30"), when: static () => Symbols.ArchChipEsp32c6.Value)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("27"), when: static () => Symbols.ArchChipEsp32h2.Value)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("54"), when: static () => Symbols.ArchChipEsp32p4.Value);
            }

            if (SelectedEspressifI2s0Role.Is(EspressifI2s0Role.Master))
            {
                EspressifI2s0Mclk = this.Config<bool>("ESPRESSIF_I2S0_MCLK")
                    .Prompt("Enable I2S Master Clock")
                    .Default(false)
                    .Help("Enable I2S master clock");
            }

            if (EspressifI2s0Mclk.Value)
            {
                EspressifI2s0Mclkpin = this.Config<int>("ESPRESSIF_I2S0_MCLKPIN")
                    .Prompt("I2S MCLK pin")
                    .Default(0)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("21"), when: static () => Symbols.ArchChipEsp32c3.Value)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("30"), when: static () => Symbols.ArchChipEsp32c6.Value)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("27"), when: static () => Symbols.ArchChipEsp32h2.Value)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("54"), when: static () => Symbols.ArchChipEsp32p4.Value);
            }
        }

        I2sDmadescNum = this.Config<int>("I2S_DMADESC_NUM")
            .Prompt("I2S DMA maximum number of descriptors")
            .Default(2)
            .Help("Configure the maximum number of out-link/in-link descriptors to\nbe chained for an I2S DMA transfer.");
    }
}

internal sealed class EspressifI2cConfigurationMenu : Menu
{
    public enum EspressifI2c0Mode { MasterMode, SlaveMode }
    public enum EspressifI2c1Mode { MasterMode, SlaveMode }
    public enum EspressifLpi2cMode { Mode }
    public enum EspressifI2cBitbangMode { Mode }
    public enum EspressifI2cTestModeMasterPeriph { I2c0, I2c1, LpI2c0 }
    public enum EspressifI2cTestModeSlavePeriph { I2c0, I2c1 }
    public Choice<EspressifI2c0Mode> SelectedEspressifI2c0Mode { get; private set; } = null!;
    public Config<int> EspressifI2c0Sclpin { get; private set; } = null!;
    public Config<int> EspressifI2c0Sdapin { get; private set; } = null!;
    public Choice<EspressifI2c1Mode> SelectedEspressifI2c1Mode { get; private set; } = null!;
    public Config<int> EspressifI2c1Sclpin { get; private set; } = null!;
    public Config<int> EspressifI2c1Sdapin { get; private set; } = null!;
    public Choice<EspressifLpi2cMode> SelectedEspressifLpi2cMode { get; private set; } = null!;
    public Config<int> EspressifLpi2c0Sclpin { get; private set; } = null!;
    public Config<int> EspressifLpi2c0Sdapin { get; private set; } = null!;
    public Choice<EspressifI2cBitbangMode> SelectedEspressifI2cBitbangMode { get; private set; } = null!;
    public Config<int> EspressifI2cBitbangSclpin { get; private set; } = null!;
    public Config<int> EspressifI2cBitbangSdapin { get; private set; } = null!;
    public Config<int> EspressifI2ctimeosec { get; private set; } = null!;
    public Config<int> EspressifI2ctimeoms { get; private set; } = null!;
    public Config<bool> EspressifI2cTestMode { get; private set; } = null!;
    public Choice<EspressifI2cTestModeMasterPeriph> SelectedEspressifI2cTestModeMasterPeriph { get; private set; } = null!;
    public Choice<EspressifI2cTestModeSlavePeriph> SelectedEspressifI2cTestModeSlavePeriph { get; private set; } = null!;

    internal EspressifI2cConfigurationMenu() : base("I2C Configuration")
    {
        if (Symbols.EspressifI2c0.Value)
        {
            if (Symbols.EspressifI2c0.Value)
            {
                SelectedEspressifI2c0Mode = this.Choice<EspressifI2c0Mode>("ESPRESSIF_I2C0_MODE", choice =>
                {
                    choice.Prompt("I2C0 Mode");
                    choice.Default(EspressifI2c0Mode.MasterMode);

                    choice.Option(EspressifI2c0Mode.MasterMode, "ESPRESSIF_I2C0_MASTER_MODE", "I2C0 Master Mode");
                    if (choice.Is(EspressifI2c0Mode.MasterMode))
                    {
                        Symbols.EspressifI2cPeriphMasterMode.Value = true;
                    }

                    choice.Option(EspressifI2c0Mode.SlaveMode, "ESPRESSIF_I2C0_SLAVE_MODE", "I2C0 Slave Mode");
                    if (choice.Is(EspressifI2c0Mode.SlaveMode))
                    {
                        Symbols.I2cSlave.Value = true;
                        Symbols.I2cSlaveDriver.Value = true;
                        Symbols.EspressifI2cPeriphSlaveMode.Value = true;
                    }
                });
            }

            EspressifI2c0Sclpin = this.Config<int>("ESPRESSIF_I2C0_SCLPIN")
                .Prompt("I2C0 SCL Pin")
                .Default(6, when: static () => !Symbols.EspressifLpi2c.Value)
                .Default(23, when: static () => Symbols.EspressifLpi2c.Value)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("21"), when: static () => Symbols.ArchChipEsp32c3.Value)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("30"), when: static () => Symbols.ArchChipEsp32c6.Value)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("27"), when: static () => Symbols.ArchChipEsp32h2.Value)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("54"), when: static () => Symbols.ArchChipEsp32p4.Value);

            EspressifI2c0Sdapin = this.Config<int>("ESPRESSIF_I2C0_SDAPIN")
                .Prompt("I2C0 SDA Pin")
                .Default(5, when: static () => !Symbols.EspressifLpi2c.Value)
                .Default(22, when: static () => Symbols.EspressifLpi2c.Value)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("21"), when: static () => Symbols.ArchChipEsp32c3.Value)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("30"), when: static () => Symbols.ArchChipEsp32c6.Value)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("27"), when: static () => Symbols.ArchChipEsp32h2.Value)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("54"), when: static () => Symbols.ArchChipEsp32p4.Value);
        }

        if (Symbols.EspressifI2c1.Value)
        {
            if (Symbols.EspressifI2c1.Value)
            {
                SelectedEspressifI2c1Mode = this.Choice<EspressifI2c1Mode>("ESPRESSIF_I2C1_MODE", choice =>
                {
                    choice.Prompt("I2C1 Mode");
                    choice.Default(EspressifI2c1Mode.MasterMode);

                    choice.Option(EspressifI2c1Mode.MasterMode, "ESPRESSIF_I2C1_MASTER_MODE", "I2C1 Master Mode");
                    if (choice.Is(EspressifI2c1Mode.MasterMode))
                    {
                        Symbols.EspressifI2cPeriphMasterMode.Value = true;
                    }

                    choice.Option(EspressifI2c1Mode.SlaveMode, "ESPRESSIF_I2C1_SLAVE_MODE", "I2C1 Slave Mode");
                    if (choice.Is(EspressifI2c1Mode.SlaveMode))
                    {
                        Symbols.I2cSlave.Value = true;
                        Symbols.I2cSlaveDriver.Value = true;
                        Symbols.EspressifI2cPeriphSlaveMode.Value = true;
                    }
                });
            }

            EspressifI2c1Sclpin = this.Config<int>("ESPRESSIF_I2C1_SCLPIN")
                .Prompt("I2C1 SCL Pin")
                .Default(2)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("21"), when: static () => Symbols.ArchChipEsp32c3.Value)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("30"), when: static () => Symbols.ArchChipEsp32c6.Value)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("27"), when: static () => Symbols.ArchChipEsp32h2.Value)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("54"), when: static () => Symbols.ArchChipEsp32p4.Value);

            EspressifI2c1Sdapin = this.Config<int>("ESPRESSIF_I2C1_SDAPIN")
                .Prompt("I2C1 SDA Pin")
                .Default(1)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("21"), when: static () => Symbols.ArchChipEsp32c3.Value)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("30"), when: static () => Symbols.ArchChipEsp32c6.Value)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("27"), when: static () => Symbols.ArchChipEsp32h2.Value)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("54"), when: static () => Symbols.ArchChipEsp32p4.Value);
        }

        if (Symbols.EspressifLpi2c.Value)
        {
            SelectedEspressifLpi2cMode = this.Choice<EspressifLpi2cMode>("ESPRESSIF_LPI2C_MODE", choice =>
            {
                choice.Prompt("LPI2C Mode");
                choice.Default(EspressifLpi2cMode.Mode);

                choice.Option(EspressifLpi2cMode.Mode, "ESPRESSIF_LPI2C_MASTER_MODE", "LP I2C0 Master Mode");
                if (choice.Is(EspressifLpi2cMode.Mode))
                {
                    Symbols.EspressifI2cPeriphMasterMode.Value = true;
                }
            });

            if (Symbols.EspressifLpI2c0.Value)
            {
                EspressifLpi2c0Sclpin = this.Config<int>("ESPRESSIF_LPI2C0_SCLPIN")
                    .Prompt("LPI2C0 SCL Pin")
                    .Default(7, when: static () => Symbols.ArchChipEsp32c6.Value)
                    .Default(4, when: static () => Symbols.ArchChipEsp32p4.Value)
                    .Range(static () => RuleValue.From("7"), static () => RuleValue.From("7"), when: static () => Symbols.ArchChipEsp32c6.Value)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("15"), when: static () => Symbols.ArchChipEsp32p4.Value)
                    .Range(static () => RuleValue.From("7"), static () => RuleValue.From("7"), when: static () => Symbols.ArchChipEsp32c6.Value);

                EspressifLpi2c0Sdapin = this.Config<int>("ESPRESSIF_LPI2C0_SDAPIN")
                    .Prompt("LPI2C0 SDA Pin")
                    .Default(6, when: static () => Symbols.ArchChipEsp32c6.Value)
                    .Default(5, when: static () => Symbols.ArchChipEsp32p4.Value)
                    .Range(static () => RuleValue.From("6"), static () => RuleValue.From("6"), when: static () => Symbols.ArchChipEsp32c6.Value)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("15"), when: static () => Symbols.ArchChipEsp32p4.Value)
                    .Range(static () => RuleValue.From("6"), static () => RuleValue.From("6"), when: static () => Symbols.ArchChipEsp32c6.Value);
            }
        }

        if (Symbols.EspressifI2cBitbang.Value)
        {
            SelectedEspressifI2cBitbangMode = this.Choice<EspressifI2cBitbangMode>("ESPRESSIF_I2C_BITBANG_MODE", choice =>
            {
                choice.Prompt("I2C Bitbang Mode");
                choice.Default(EspressifI2cBitbangMode.Mode);

                choice.Option(EspressifI2cBitbangMode.Mode, "ESPRESSIF_I2C_BITBANG_MASTER_MODE", "I2C Bitbang Master Mode");
            });

            EspressifI2cBitbangSclpin = this.Config<int>("ESPRESSIF_I2C_BITBANG_SCLPIN")
                .Prompt("I2C Bitbang SCL Pin")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("21"), when: static () => Symbols.ArchChipEsp32c3.Value)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("30"), when: static () => Symbols.ArchChipEsp32c6.Value)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("27"), when: static () => Symbols.ArchChipEsp32h2.Value)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("54"), when: static () => Symbols.ArchChipEsp32p4.Value);

            EspressifI2cBitbangSdapin = this.Config<int>("ESPRESSIF_I2C_BITBANG_SDAPIN")
                .Prompt("I2C Bitbang SDA Pin")
                .Default(1)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("21"), when: static () => Symbols.ArchChipEsp32c3.Value)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("30"), when: static () => Symbols.ArchChipEsp32c6.Value)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("27"), when: static () => Symbols.ArchChipEsp32h2.Value)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("54"), when: static () => Symbols.ArchChipEsp32p4.Value);
        }

        if (Symbols.EspressifI2cPeriphMasterMode.Value)
        {
            EspressifI2ctimeosec = this.Config<int>("ESPRESSIF_I2CTIMEOSEC")
                .Prompt("Timeout seconds")
                .Default(0);
        }

        if (Symbols.EspressifI2cPeriphMasterMode.Value)
        {
            EspressifI2ctimeoms = this.Config<int>("ESPRESSIF_I2CTIMEOMS")
                .Prompt("Timeout milliseconds")
                .Default(500);
        }

        if (!Symbols.ArchChipEsp32c3.Value)
        {
            if (Symbols.EspressifI2cPeriphMasterMode.Value && Symbols.EspressifI2cPeriphSlaveMode.Value)
            {
                EspressifI2cTestMode = this.Config<bool>("ESPRESSIF_I2C_TEST_MODE")
                    .Prompt("I2C driver loopback test mode (for testing only)")
                    .Default(false)
                    .Help("This enables a loopback test mode that attaches the master I2C peripheral\nto the slave device internally, being able to test the I2C peripheral\nwithout any external connection.");
            }
        }

        if (EspressifI2cTestMode.Value)
        {
            if (Symbols.EspressifI2cPeriphMasterMode.Value)
            {
                SelectedEspressifI2cTestModeMasterPeriph = this.Choice<EspressifI2cTestModeMasterPeriph>("ESPRESSIF_I2C_TEST_MODE_MASTER_PERIPH", choice =>
                {
                    choice.Prompt("I2C Test Master Device");
                    choice.Default(EspressifI2cTestModeMasterPeriph.I2c1);

                    if (SelectedEspressifI2c0Mode.Is(EspressifI2c0Mode.MasterMode))
                    {
                        if (!Symbols.EspressifLpI2c0.Value && Symbols.EspressifI2c1.Value)
                        {
                            choice.Option(EspressifI2cTestModeMasterPeriph.I2c0, "ESPRESSIF_I2C_TEST_MODE_MASTER_I2C0", "I2C0 Master Mode");
                        }
                    }

                    if (SelectedEspressifI2c1Mode.Is(EspressifI2c1Mode.MasterMode))
                    {
                        choice.Option(EspressifI2cTestModeMasterPeriph.I2c1, "ESPRESSIF_I2C_TEST_MODE_MASTER_I2C1", "I2C1 Master Mode");
                    }

                    if (Symbols.EspressifLpI2c0.Value)
                    {
                        choice.Option(EspressifI2cTestModeMasterPeriph.LpI2c0, "ESPRESSIF_I2C_TEST_MODE_MASTER_LP_I2C0", "LP I2C0 Master Mode");
                    }
                });
            }

            if (Symbols.EspressifI2cPeriphSlaveMode.Value)
            {
                SelectedEspressifI2cTestModeSlavePeriph = this.Choice<EspressifI2cTestModeSlavePeriph>("ESPRESSIF_I2C_TEST_MODE_SLAVE_PERIPH", choice =>
                {
                    choice.Prompt("I2C Test Slave Device");
                    choice.Default(EspressifI2cTestModeSlavePeriph.I2c0);

                    if (SelectedEspressifI2c0Mode.Is(EspressifI2c0Mode.SlaveMode))
                    {
                        choice.Option(EspressifI2cTestModeSlavePeriph.I2c0, "ESPRESSIF_I2C_TEST_MODE_SLAVE_I2C0", "I2C0 Slave Mode");
                    }

                    if (SelectedEspressifI2c1Mode.Is(EspressifI2c1Mode.SlaveMode))
                    {
                        choice.Option(EspressifI2cTestModeSlavePeriph.I2c1, "ESPRESSIF_I2C_TEST_MODE_SLAVE_I2C1", "I2C1 Slave Mode");
                    }
                });
            }
        }
    }
}

internal sealed class EspressifMcpwmConfigurationMenu : Menu
{
    public Config<bool> EspMcpwmMotor { get; private set; } = null!;
    public EspressifMcpwmMotorConfigurationMenu McpwmMotorConfiguration { get; private set; } = null!;
    public Config<bool> EspMcpwmCapture { get; private set; } = null!;
    public Config<bool> EspMcpwmCaptureCh0 { get; private set; } = null!;
    public Config<int> EspMcpwmCaptureCh0Gpio { get; private set; } = null!;
    public Config<bool> EspMcpwmCaptureCh1 { get; private set; } = null!;
    public Config<int> EspMcpwmCaptureCh1Gpio { get; private set; } = null!;
    public Config<bool> EspMcpwmCaptureCh2 { get; private set; } = null!;
    public Config<int> EspMcpwmCaptureCh2Gpio { get; private set; } = null!;
    public Config<bool> EspMcpwmTestLoopback { get; private set; } = null!;

    internal EspressifMcpwmConfigurationMenu() : base("MCPWM Configuration")
    {
        EspMcpwmMotor = this.Config<bool>("ESP_MCPWM_MOTOR")
            .Prompt("MCPWM Motor Support")
            .Default(false);

        if (EspMcpwmMotor.Value)
        {
            McpwmMotorConfiguration = this.Add(new EspressifMcpwmMotorConfigurationMenu());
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
                    .Default(18)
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
                    .Default(19)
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
                    .Default(20)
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

internal sealed class EspressifBrownoutDetectorConfigurationMenu : Menu
{
    public enum EspressifBrownoutDetLvlSel { Value7, Value6, Value5, Value4, Value3, Value2 }
    public Choice<EspressifBrownoutDetLvlSel> SelectedEspressifBrownoutDetLvlSel { get; private set; } = null!;
    public Config<int> EspressifBrownoutDetLvl { get; private set; } = null!;

    internal EspressifBrownoutDetectorConfigurationMenu() : base("Brownout Detector Configuration")
    {
        SelectedEspressifBrownoutDetLvlSel = this.Choice<EspressifBrownoutDetLvlSel>("ESPRESSIF_BROWNOUT_DET_LVL_SEL", choice =>
        {
            choice.Prompt("Brownout voltage level");
            choice.Default(EspressifBrownoutDetLvlSel.Value7);
            choice.Help("The brownout detector will reset the chip when the supply voltage is\napproximately below this level. Note that there may be some variation\nof brownout voltage level between each chip.");

            choice.Option(EspressifBrownoutDetLvlSel.Value7, "ESPRESSIF_BROWNOUT_DET_LVL_SEL_7", "2.51V");

            choice.Option(EspressifBrownoutDetLvlSel.Value6, "ESPRESSIF_BROWNOUT_DET_LVL_SEL_6", "2.64V");

            choice.Option(EspressifBrownoutDetLvlSel.Value5, "ESPRESSIF_BROWNOUT_DET_LVL_SEL_5", "2.76V");

            choice.Option(EspressifBrownoutDetLvlSel.Value4, "ESPRESSIF_BROWNOUT_DET_LVL_SEL_4", "2.92V");

            choice.Option(EspressifBrownoutDetLvlSel.Value3, "ESPRESSIF_BROWNOUT_DET_LVL_SEL_3", "3.10V");

            choice.Option(EspressifBrownoutDetLvlSel.Value2, "ESPRESSIF_BROWNOUT_DET_LVL_SEL_2", "3.27V");
        });

        EspressifBrownoutDetLvl = this.Config<int>("ESPRESSIF_BROWNOUT_DET_LVL")
            .Default(2, when: () => SelectedEspressifBrownoutDetLvlSel.Is(EspressifBrownoutDetLvlSel.Value2))
            .Default(3, when: () => SelectedEspressifBrownoutDetLvlSel.Is(EspressifBrownoutDetLvlSel.Value3))
            .Default(4, when: () => SelectedEspressifBrownoutDetLvlSel.Is(EspressifBrownoutDetLvlSel.Value4))
            .Default(5, when: () => SelectedEspressifBrownoutDetLvlSel.Is(EspressifBrownoutDetLvlSel.Value5))
            .Default(6, when: () => SelectedEspressifBrownoutDetLvlSel.Is(EspressifBrownoutDetLvlSel.Value6))
            .Default(7, when: () => SelectedEspressifBrownoutDetLvlSel.Is(EspressifBrownoutDetLvlSel.Value7));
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

internal sealed class EspressifUlpWakeupLpIoSourcesMenu : Menu
{
    public EspressifGPIOsToWakeupUlpWhenLowMenu GPIOsToWakeupUlpWhenLow { get; private set; } = null!;
    public EspressifGPIOsToWakeupUlpWhenHighMenu GPIOsToWakeupUlpWhenHigh { get; private set; } = null!;

    internal EspressifUlpWakeupLpIoSourcesMenu() : base("ULP Wakeup LP IO Sources")
    {
        GPIOsToWakeupUlpWhenLow = this.Add(new EspressifGPIOsToWakeupUlpWhenLowMenu());

        GPIOsToWakeupUlpWhenHigh = this.Add(new EspressifGPIOsToWakeupUlpWhenHighMenu());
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
    public Choice<PmExt1WakeupTriggerMode> SelectedPmExt1WakeupTriggerMode { get; private set; } = null!;

    internal EspressifPmExt1WakeupSourcesMenu() : base("PM EXT1 Wakeup Sources")
    {
        if (Symbols.ArchChipEsp32c6.Value || Symbols.ArchChipEsp32p4.Value)
        {
            PmExt1WakeupRtcGpio0 = this.Config<bool>("PM_EXT1_WAKEUP_RTC_GPIO0")
                .Prompt("RTC_GPIO0")
                .Default(false)
                .Help("Enable RTC GPIO0 as an EXT1 wakeup source.");
        }

        if (Symbols.ArchChipEsp32c6.Value || Symbols.ArchChipEsp32p4.Value)
        {
            PmExt1WakeupRtcGpio1 = this.Config<bool>("PM_EXT1_WAKEUP_RTC_GPIO1")
                .Prompt("RTC_GPIO1")
                .Default(false)
                .Help("Enable RTC GPIO1 as an EXT1 wakeup source.");
        }

        if (Symbols.ArchChipEsp32c6.Value || Symbols.ArchChipEsp32p4.Value)
        {
            PmExt1WakeupRtcGpio2 = this.Config<bool>("PM_EXT1_WAKEUP_RTC_GPIO2")
                .Prompt("RTC_GPIO2")
                .Default(false)
                .Help("Enable RTC GPIO2 as an EXT1 wakeup source.");
        }

        if (Symbols.ArchChipEsp32c6.Value || Symbols.ArchChipEsp32p4.Value)
        {
            PmExt1WakeupRtcGpio3 = this.Config<bool>("PM_EXT1_WAKEUP_RTC_GPIO3")
                .Prompt("RTC_GPIO3")
                .Default(false)
                .Help("Enable RTC GPIO3 as an EXT1 wakeup source.");
        }

        if (Symbols.ArchChipEsp32c6.Value || Symbols.ArchChipEsp32p4.Value)
        {
            PmExt1WakeupRtcGpio4 = this.Config<bool>("PM_EXT1_WAKEUP_RTC_GPIO4")
                .Prompt("RTC_GPIO4")
                .Default(false)
                .Help("Enable RTC GPIO4 as an EXT1 wakeup source.");
        }

        if (Symbols.ArchChipEsp32c6.Value || Symbols.ArchChipEsp32p4.Value)
        {
            PmExt1WakeupRtcGpio5 = this.Config<bool>("PM_EXT1_WAKEUP_RTC_GPIO5")
                .Prompt("RTC_GPIO5")
                .Default(false)
                .Help("Enable RTC GPIO5 as an EXT1 wakeup source.");
        }

        if (Symbols.ArchChipEsp32c6.Value || Symbols.ArchChipEsp32p4.Value)
        {
            PmExt1WakeupRtcGpio6 = this.Config<bool>("PM_EXT1_WAKEUP_RTC_GPIO6")
                .Prompt("RTC_GPIO6")
                .Default(false)
                .Help("Enable RTC GPIO6 as an EXT1 wakeup source.");
        }

        if (Symbols.ArchChipEsp32c6.Value || Symbols.ArchChipEsp32p4.Value)
        {
            PmExt1WakeupRtcGpio7 = this.Config<bool>("PM_EXT1_WAKEUP_RTC_GPIO7")
                .Prompt("RTC_GPIO7")
                .Default(false)
                .Help("Enable RTC GPIO7 as an EXT1 wakeup source.");
        }

        if (Symbols.ArchChipEsp32h2.Value || Symbols.ArchChipEsp32p4.Value)
        {
            PmExt1WakeupRtcGpio8 = this.Config<bool>("PM_EXT1_WAKEUP_RTC_GPIO8")
                .Prompt("RTC_GPIO8")
                .Default(false)
                .Help("Enable RTC GPIO8 as an EXT1 wakeup source.");
        }

        if (Symbols.ArchChipEsp32h2.Value || Symbols.ArchChipEsp32p4.Value)
        {
            PmExt1WakeupRtcGpio9 = this.Config<bool>("PM_EXT1_WAKEUP_RTC_GPIO9")
                .Prompt("RTC_GPIO9")
                .Default(false)
                .Help("Enable RTC GPIO9 as an EXT1 wakeup source.");
        }

        if (Symbols.ArchChipEsp32h2.Value || Symbols.ArchChipEsp32p4.Value)
        {
            PmExt1WakeupRtcGpio10 = this.Config<bool>("PM_EXT1_WAKEUP_RTC_GPIO10")
                .Prompt("RTC_GPIO10")
                .Default(false)
                .Help("Enable RTC GPIO10 as an EXT1 wakeup source.");
        }

        if (Symbols.ArchChipEsp32h2.Value || Symbols.ArchChipEsp32p4.Value)
        {
            PmExt1WakeupRtcGpio11 = this.Config<bool>("PM_EXT1_WAKEUP_RTC_GPIO11")
                .Prompt("RTC_GPIO11")
                .Default(false)
                .Help("Enable RTC GPIO11 as an EXT1 wakeup source.");
        }

        if (Symbols.ArchChipEsp32h2.Value || Symbols.ArchChipEsp32p4.Value)
        {
            PmExt1WakeupRtcGpio12 = this.Config<bool>("PM_EXT1_WAKEUP_RTC_GPIO12")
                .Prompt("RTC_GPIO12")
                .Default(false)
                .Help("Enable RTC GPIO12 as an EXT1 wakeup source.");
        }

        if (Symbols.ArchChipEsp32h2.Value || Symbols.ArchChipEsp32p4.Value)
        {
            PmExt1WakeupRtcGpio13 = this.Config<bool>("PM_EXT1_WAKEUP_RTC_GPIO13")
                .Prompt("RTC_GPIO13")
                .Default(false)
                .Help("Enable RTC GPIO13 as an EXT1 wakeup source.");
        }

        if (Symbols.ArchChipEsp32h2.Value || Symbols.ArchChipEsp32p4.Value)
        {
            PmExt1WakeupRtcGpio14 = this.Config<bool>("PM_EXT1_WAKEUP_RTC_GPIO14")
                .Prompt("RTC_GPIO14")
                .Default(false)
                .Help("Enable RTC GPIO14 as an EXT1 wakeup source.");
        }

        if (Symbols.ArchChipEsp32p4.Value)
        {
            PmExt1WakeupRtcGpio15 = this.Config<bool>("PM_EXT1_WAKEUP_RTC_GPIO15")
                .Prompt("RTC_GPIO15")
                .Default(false)
                .Help("Enable RTC GPIO15 as an EXT1 wakeup source.");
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
    public Config<bool> PmGpioWakeupGpio49 { get; private set; } = null!;
    public Config<bool> PmGpioWakeupGpio50 { get; private set; } = null!;
    public Config<bool> PmGpioWakeupGpio51 { get; private set; } = null!;
    public Config<bool> PmGpioWakeupGpio52 { get; private set; } = null!;
    public Config<bool> PmGpioWakeupGpio53 { get; private set; } = null!;
    public Config<bool> PmGpioWakeupGpio54 { get; private set; } = null!;
    public Config<bool> PmGpioWakeupGpio55 { get; private set; } = null!;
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

        if (!Symbols.ArchChipEsp32c3.Value)
        {
            PmGpioWakeupGpio22 = this.Config<bool>("PM_GPIO_WAKEUP_GPIO22")
                .Prompt("GPIO22")
                .Default(false)
                .Help("Enable GPIO22 as an GPIO wakeup source.");
        }

        if (!Symbols.ArchChipEsp32c3.Value)
        {
            PmGpioWakeupGpio23 = this.Config<bool>("PM_GPIO_WAKEUP_GPIO23")
                .Prompt("GPIO23")
                .Default(false)
                .Help("Enable GPIO23 as an GPIO wakeup source.");
        }

        if (!Symbols.ArchChipEsp32c3.Value)
        {
            PmGpioWakeupGpio24 = this.Config<bool>("PM_GPIO_WAKEUP_GPIO24")
                .Prompt("GPIO24")
                .Default(false)
                .Help("Enable GPIO24 as an GPIO wakeup source.");
        }

        if (!Symbols.ArchChipEsp32c3.Value)
        {
            PmGpioWakeupGpio25 = this.Config<bool>("PM_GPIO_WAKEUP_GPIO25")
                .Prompt("GPIO25")
                .Default(false)
                .Help("Enable GPIO25 as an GPIO wakeup source.");
        }

        if (!Symbols.ArchChipEsp32c3.Value)
        {
            PmGpioWakeupGpio26 = this.Config<bool>("PM_GPIO_WAKEUP_GPIO26")
                .Prompt("GPIO26")
                .Default(false)
                .Help("Enable GPIO26 as an GPIO wakeup source.");
        }

        if (!Symbols.ArchChipEsp32c3.Value)
        {
            PmGpioWakeupGpio27 = this.Config<bool>("PM_GPIO_WAKEUP_GPIO27")
                .Prompt("GPIO27")
                .Default(false)
                .Help("Enable GPIO27 as an GPIO wakeup source.");
        }

        if (Symbols.ArchChipEsp32c6.Value || Symbols.ArchChipEsp32p4.Value)
        {
            PmGpioWakeupGpio28 = this.Config<bool>("PM_GPIO_WAKEUP_GPIO28")
                .Prompt("GPIO28")
                .Default(false)
                .Help("Enable GPIO28 as an GPIO wakeup source.");
        }

        if (Symbols.ArchChipEsp32c6.Value || Symbols.ArchChipEsp32p4.Value)
        {
            PmGpioWakeupGpio29 = this.Config<bool>("PM_GPIO_WAKEUP_GPIO29")
                .Prompt("GPIO29")
                .Default(false)
                .Help("Enable GPIO29 as an GPIO wakeup source.");
        }

        if (Symbols.ArchChipEsp32c6.Value || Symbols.ArchChipEsp32p4.Value)
        {
            PmGpioWakeupGpio30 = this.Config<bool>("PM_GPIO_WAKEUP_GPIO30")
                .Prompt("GPIO30")
                .Default(false)
                .Help("Enable GPIO30 as an GPIO wakeup source.");
        }

        if (Symbols.ArchChipEsp32p4.Value)
        {
            PmGpioWakeupGpio31 = this.Config<bool>("PM_GPIO_WAKEUP_GPIO31")
                .Prompt("GPIO31")
                .Default(false)
                .Help("Enable GPIO31 as an GPIO wakeup source.");
        }

        if (Symbols.ArchChipEsp32p4.Value)
        {
            PmGpioWakeupGpio32 = this.Config<bool>("PM_GPIO_WAKEUP_GPIO32")
                .Prompt("GPIO32")
                .Default(false)
                .Help("Enable GPIO32 as an GPIO wakeup source.");
        }

        if (Symbols.ArchChipEsp32p4.Value)
        {
            PmGpioWakeupGpio33 = this.Config<bool>("PM_GPIO_WAKEUP_GPIO33")
                .Prompt("GPIO33")
                .Default(false)
                .Help("Enable GPIO33 as an GPIO wakeup source.");
        }

        if (Symbols.ArchChipEsp32p4.Value)
        {
            PmGpioWakeupGpio34 = this.Config<bool>("PM_GPIO_WAKEUP_GPIO34")
                .Prompt("GPIO34")
                .Default(false)
                .Help("Enable GPIO34 as an GPIO wakeup source.");
        }

        if (Symbols.ArchChipEsp32p4.Value)
        {
            PmGpioWakeupGpio35 = this.Config<bool>("PM_GPIO_WAKEUP_GPIO35")
                .Prompt("GPIO35")
                .Default(false)
                .Help("Enable GPIO35 as an GPIO wakeup source.");
        }

        if (Symbols.ArchChipEsp32p4.Value)
        {
            PmGpioWakeupGpio36 = this.Config<bool>("PM_GPIO_WAKEUP_GPIO36")
                .Prompt("GPIO36")
                .Default(false)
                .Help("Enable GPIO36 as an GPIO wakeup source.");
        }

        if (Symbols.ArchChipEsp32p4.Value)
        {
            PmGpioWakeupGpio37 = this.Config<bool>("PM_GPIO_WAKEUP_GPIO37")
                .Prompt("GPIO37")
                .Default(false)
                .Help("Enable GPIO37 as an GPIO wakeup source.");
        }

        if (Symbols.ArchChipEsp32p4.Value)
        {
            PmGpioWakeupGpio38 = this.Config<bool>("PM_GPIO_WAKEUP_GPIO38")
                .Prompt("GPIO38")
                .Default(false)
                .Help("Enable GPIO38 as an GPIO wakeup source.");
        }

        if (Symbols.ArchChipEsp32p4.Value)
        {
            PmGpioWakeupGpio39 = this.Config<bool>("PM_GPIO_WAKEUP_GPIO39")
                .Prompt("GPIO39")
                .Default(false)
                .Help("Enable GPIO39 as an GPIO wakeup source.");
        }

        if (Symbols.ArchChipEsp32p4.Value)
        {
            PmGpioWakeupGpio40 = this.Config<bool>("PM_GPIO_WAKEUP_GPIO40")
                .Prompt("GPIO40")
                .Default(false)
                .Help("Enable GPIO40 as an GPIO wakeup source.");
        }

        if (Symbols.ArchChipEsp32p4.Value)
        {
            PmGpioWakeupGpio41 = this.Config<bool>("PM_GPIO_WAKEUP_GPIO41")
                .Prompt("GPIO41")
                .Default(false)
                .Help("Enable GPIO41 as an GPIO wakeup source.");
        }

        if (Symbols.ArchChipEsp32p4.Value)
        {
            PmGpioWakeupGpio42 = this.Config<bool>("PM_GPIO_WAKEUP_GPIO42")
                .Prompt("GPIO42")
                .Default(false)
                .Help("Enable GPIO42 as an GPIO wakeup source.");
        }

        if (Symbols.ArchChipEsp32p4.Value)
        {
            PmGpioWakeupGpio43 = this.Config<bool>("PM_GPIO_WAKEUP_GPIO43")
                .Prompt("GPIO43")
                .Default(false)
                .Help("Enable GPIO43 as an GPIO wakeup source.");
        }

        if (Symbols.ArchChipEsp32p4.Value)
        {
            PmGpioWakeupGpio44 = this.Config<bool>("PM_GPIO_WAKEUP_GPIO44")
                .Prompt("GPIO44")
                .Default(false)
                .Help("Enable GPIO44 as an GPIO wakeup source.");
        }

        if (Symbols.ArchChipEsp32p4.Value)
        {
            PmGpioWakeupGpio45 = this.Config<bool>("PM_GPIO_WAKEUP_GPIO45")
                .Prompt("GPIO45")
                .Default(false)
                .Help("Enable GPIO45 as an GPIO wakeup source.");
        }

        if (Symbols.ArchChipEsp32p4.Value)
        {
            PmGpioWakeupGpio46 = this.Config<bool>("PM_GPIO_WAKEUP_GPIO46")
                .Prompt("GPIO46")
                .Default(false)
                .Help("Enable GPIO46 as an GPIO wakeup source.");
        }

        if (Symbols.ArchChipEsp32p4.Value)
        {
            PmGpioWakeupGpio47 = this.Config<bool>("PM_GPIO_WAKEUP_GPIO47")
                .Prompt("GPIO47")
                .Default(false)
                .Help("Enable GPIO47 as an GPIO wakeup source.");
        }

        if (Symbols.ArchChipEsp32p4.Value)
        {
            PmGpioWakeupGpio48 = this.Config<bool>("PM_GPIO_WAKEUP_GPIO48")
                .Prompt("GPIO48")
                .Default(false)
                .Help("Enable GPIO48 as an GPIO wakeup source.");
        }

        if (Symbols.ArchChipEsp32p4.Value)
        {
            PmGpioWakeupGpio49 = this.Config<bool>("PM_GPIO_WAKEUP_GPIO49")
                .Prompt("GPIO49")
                .Default(false)
                .Help("Enable GPIO49 as an GPIO wakeup source.");
        }

        if (Symbols.ArchChipEsp32p4.Value)
        {
            PmGpioWakeupGpio50 = this.Config<bool>("PM_GPIO_WAKEUP_GPIO50")
                .Prompt("GPIO50")
                .Default(false)
                .Help("Enable GPIO50 as an GPIO wakeup source.");
        }

        if (Symbols.ArchChipEsp32p4.Value)
        {
            PmGpioWakeupGpio51 = this.Config<bool>("PM_GPIO_WAKEUP_GPIO51")
                .Prompt("GPIO51")
                .Default(false)
                .Help("Enable GPIO51 as an GPIO wakeup source.");
        }

        if (Symbols.ArchChipEsp32p4.Value)
        {
            PmGpioWakeupGpio52 = this.Config<bool>("PM_GPIO_WAKEUP_GPIO52")
                .Prompt("GPIO52")
                .Default(false)
                .Help("Enable GPIO52 as an GPIO wakeup source.");
        }

        if (Symbols.ArchChipEsp32p4.Value)
        {
            PmGpioWakeupGpio53 = this.Config<bool>("PM_GPIO_WAKEUP_GPIO53")
                .Prompt("GPIO53")
                .Default(false)
                .Help("Enable GPIO53 as an GPIO wakeup source.");
        }

        if (Symbols.ArchChipEsp32p4.Value)
        {
            PmGpioWakeupGpio54 = this.Config<bool>("PM_GPIO_WAKEUP_GPIO54")
                .Prompt("GPIO54")
                .Default(false)
                .Help("Enable GPIO54 as an GPIO wakeup source.");
        }

        if (Symbols.ArchChipEsp32p4.Value)
        {
            PmGpioWakeupGpio55 = this.Config<bool>("PM_GPIO_WAKEUP_GPIO55")
                .Prompt("GPIO55")
                .Default(false)
                .Help("Enable GPIO55 as an GPIO wakeup source.");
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
    public enum PmUartWakeupMode { ActiveEdgeThresholdMode, FifoThresholdMode, StartBitMode, CharSeqMode }
    public Choice<PmUartWakeupUartNum> SelectedPmUartWakeupUartNum { get; private set; } = null!;
    public Choice<PmUartWakeupMode> SelectedPmUartWakeupMode { get; private set; } = null!;
    public Config<int> PmUartWakeupActiveEdgeThreshold { get; private set; } = null!;
    public Config<int> PmUartWakeupFifoThreshold { get; private set; } = null!;
    public Config<string> PmUartWakeupCharSeq { get; private set; } = null!;

    internal EspressifPmUartWakeupSourcesMenu() : base("PM UART Wakeup Sources")
    {
        SelectedPmUartWakeupUartNum = this.Choice<PmUartWakeupUartNum>("PM_UART_WAKEUP_UART_NUM", choice =>
        {
            choice.Prompt("PM UART Wakeup UART Number");
            choice.Default(PmUartWakeupUartNum.Uart0, when: static () => Symbols.EspressifUart0.Value);
            choice.Default(PmUartWakeupUartNum.Uart1, when: static () => Symbols.EspressifUart1.Value);

            if (Symbols.EspressifUart0.Value)
            {
                choice.Option(PmUartWakeupUartNum.Uart0, "PM_UART_WAKEUP_UART0", "Wake the chip up when UART0 gets a data");
            }

            if (Symbols.EspressifUart1.Value)
            {
                choice.Option(PmUartWakeupUartNum.Uart1, "PM_UART_WAKEUP_UART1", "Wake the chip up when UART1 gets a data");
            }
        });

        SelectedPmUartWakeupMode = this.Choice<PmUartWakeupMode>("PM_UART_WAKEUP_MODE", choice =>
        {
            choice.Prompt("PM UART Wakeup Mode");
            choice.Default(PmUartWakeupMode.StartBitMode, when: static () => !Symbols.ArchChipEsp32c3.Value);
            choice.Default(PmUartWakeupMode.ActiveEdgeThresholdMode, when: static () => Symbols.ArchChipEsp32c3.Value);

            choice.Option(PmUartWakeupMode.ActiveEdgeThresholdMode, "PM_UART_WAKEUP_ACTIVE_EDGE_THRESHOLD_MODE", "Wake-up triggered by active edge threshold");

            if (!Symbols.ArchChipEsp32c3.Value)
            {
                choice.Option(PmUartWakeupMode.FifoThresholdMode, "PM_UART_WAKEUP_FIFO_THRESHOLD_MODE", "Wake-up triggered by the number of bytes received in the RX FIFO");
            }

            if (!Symbols.ArchChipEsp32c3.Value)
            {
                choice.Option(PmUartWakeupMode.StartBitMode, "PM_UART_WAKEUP_START_BIT_MODE", "Wake-up triggered by the detection of a start bit");
            }

            if (!Symbols.ArchChipEsp32c3.Value)
            {
                choice.Option(PmUartWakeupMode.CharSeqMode, "PM_UART_WAKEUP_CHAR_SEQ_MODE", "Wake-up triggered by detecting a specific character sequence");
            }
        });

        if (SelectedPmUartWakeupMode.Is(PmUartWakeupMode.ActiveEdgeThresholdMode))
        {
            PmUartWakeupActiveEdgeThreshold = this.Config<int>("PM_UART_WAKEUP_ACTIVE_EDGE_THRESHOLD")
                .Prompt("Number of RXD edge changes to to trigger wake-up")
                .Default(3);
        }

        if (SelectedPmUartWakeupMode.Is(PmUartWakeupMode.FifoThresholdMode))
        {
            PmUartWakeupFifoThreshold = this.Config<int>("PM_UART_WAKEUP_FIFO_THRESHOLD")
                .Prompt("Number of bytes needed to receive in the RX FIFO to trigger wake-up")
                .Default(8);
        }

        if (SelectedPmUartWakeupMode.Is(PmUartWakeupMode.CharSeqMode))
        {
            PmUartWakeupCharSeq = this.Config<string>("PM_UART_WAKEUP_CHAR_SEQ")
                .Prompt("Character sequence to trigger wake-up")
                .Default("esp");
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

internal sealed class EspressifAdc1ChannelSelectionMenu : Menu
{
    public Config<bool> EspressifAdc1Ch0 { get; private set; } = null!;
    public Config<bool> EspressifAdc1Ch1 { get; private set; } = null!;
    public Config<bool> EspressifAdc1Ch2 { get; private set; } = null!;
    public Config<bool> EspressifAdc1Ch3 { get; private set; } = null!;
    public Config<bool> EspressifAdc1Ch4 { get; private set; } = null!;
    public Config<bool> EspressifAdc1Ch5 { get; private set; } = null!;
    public Config<bool> EspressifAdc1Ch6 { get; private set; } = null!;
    public Config<bool> EspressifAdc1Ch7 { get; private set; } = null!;

    internal EspressifAdc1ChannelSelectionMenu() : base("ADC 1 Channel Selection")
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

        if (Symbols.ArchChipEsp32c6.Value || Symbols.ArchChipEsp32p4.Value)
        {
            EspressifAdc1Ch5 = this.Config<bool>("ESPRESSIF_ADC_1_CH5")
                .Prompt("Channel 5")
                .Default(false);
        }

        if (Symbols.ArchChipEsp32c6.Value || Symbols.ArchChipEsp32p4.Value)
        {
            EspressifAdc1Ch6 = this.Config<bool>("ESPRESSIF_ADC_1_CH6")
                .Prompt("Channel 6")
                .Default(false);
        }

        if (Symbols.ArchChipEsp32p4.Value)
        {
            EspressifAdc1Ch7 = this.Config<bool>("ESPRESSIF_ADC_1_CH7")
                .Prompt("Channel 6")
                .Default(false);
        }
    }
}

internal sealed class EspressifAdc2ChannelSelectionMenu : Menu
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

    internal EspressifAdc2ChannelSelectionMenu() : base("ADC 2 Channel Selection")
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

        if (!Symbols.ArchChipEsp32p4.Value)
        {
            EspressifAdc2Ch7 = this.Config<bool>("ESPRESSIF_ADC_2_CH7")
                .Prompt("Channel 7")
                .Default(false);
        }

        if (!Symbols.ArchChipEsp32p4.Value)
        {
            EspressifAdc2Ch8 = this.Config<bool>("ESPRESSIF_ADC_2_CH8")
                .Prompt("Channel 8")
                .Default(false);
        }

        if (!Symbols.ArchChipEsp32p4.Value)
        {
            EspressifAdc2Ch9 = this.Config<bool>("ESPRESSIF_ADC_2_CH9")
                .Prompt("Channel 9")
                .Default(false);
        }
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

internal sealed class EspressifMcpwmMotorConfigurationMenu : Menu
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

    internal EspressifMcpwmMotorConfigurationMenu() : base("MCPWM Motor Configuration")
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
                    .Default(20, when: static () => Symbols.ArchChipEsp32c6.Value)
                    .Default(10, when: static () => Symbols.ArchChipEsp32h2.Value)
                    .Default(10, when: static () => Symbols.ArchChipEsp32p4.Value)
                    .Help("Output pin assigned to channel 0 PWM output PWM_A.");

                EspMcpwmMotorCh0PwmbGpio = this.Config<int>("ESP_MCPWM_MOTOR_CH0_PWMB_GPIO")
                    .Prompt("Output Pin PWM_B")
                    .Default(21, when: static () => Symbols.ArchChipEsp32c6.Value)
                    .Default(11, when: static () => Symbols.ArchChipEsp32h2.Value)
                    .Default(11, when: static () => Symbols.ArchChipEsp32p4.Value)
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
                        .Default(9)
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

internal sealed class EspressifGPIOsToWakeupUlpWhenLowMenu : Menu
{
    public Config<bool> EspressifUlpWakeupLpIo0Low { get; private set; } = null!;
    public Config<bool> EspressifUlpWakeupLpIo1Low { get; private set; } = null!;
    public Config<bool> EspressifUlpWakeupLpIo2Low { get; private set; } = null!;
    public Config<bool> EspressifUlpWakeupLpIo3Low { get; private set; } = null!;
    public Config<bool> EspressifUlpWakeupLpIo4Low { get; private set; } = null!;
    public Config<bool> EspressifUlpWakeupLpIo5Low { get; private set; } = null!;
    public Config<bool> EspressifUlpWakeupLpIo6Low { get; private set; } = null!;
    public Config<bool> EspressifUlpWakeupLpIo7Low { get; private set; } = null!;
    public Config<bool> EspressifUlpWakeupLpIo8Low { get; private set; } = null!;
    public Config<bool> EspressifUlpWakeupLpIo9Low { get; private set; } = null!;
    public Config<bool> EspressifUlpWakeupLpIo10Low { get; private set; } = null!;
    public Config<bool> EspressifUlpWakeupLpIo11Low { get; private set; } = null!;
    public Config<bool> EspressifUlpWakeupLpIo12Low { get; private set; } = null!;
    public Config<bool> EspressifUlpWakeupLpIo13Low { get; private set; } = null!;
    public Config<bool> EspressifUlpWakeupLpIo14Low { get; private set; } = null!;

    internal EspressifGPIOsToWakeupUlpWhenLowMenu() : base("GPIOs to wakeup ULP when low")
    {
        EspressifUlpWakeupLpIo0Low = this.Config<bool>("ESPRESSIF_ULP_WAKEUP_LP_IO0_LOW")
            .Prompt("LP_IO0")
            .Default(false)
            .Help("Wakeup ULP when LP_GPIO0 is low.");

        EspressifUlpWakeupLpIo1Low = this.Config<bool>("ESPRESSIF_ULP_WAKEUP_LP_IO1_LOW")
            .Prompt("LP_IO1")
            .Default(false)
            .Help("Wakeup ULP when LP_GPIO1 is low.");

        EspressifUlpWakeupLpIo2Low = this.Config<bool>("ESPRESSIF_ULP_WAKEUP_LP_IO2_LOW")
            .Prompt("LP_IO2")
            .Default(false)
            .Help("Wakeup ULP when LP_GPIO2 is low.");

        EspressifUlpWakeupLpIo3Low = this.Config<bool>("ESPRESSIF_ULP_WAKEUP_LP_IO3_LOW")
            .Prompt("LP_IO3")
            .Default(false)
            .Help("Wakeup ULP when LP_GPIO3 is low.");

        EspressifUlpWakeupLpIo4Low = this.Config<bool>("ESPRESSIF_ULP_WAKEUP_LP_IO4_LOW")
            .Prompt("LP_IO4")
            .Default(false)
            .Help("Wakeup ULP when LP_GPIO4 is low.");

        EspressifUlpWakeupLpIo5Low = this.Config<bool>("ESPRESSIF_ULP_WAKEUP_LP_IO5_LOW")
            .Prompt("LP_IO5")
            .Default(false)
            .Help("Wakeup ULP when LP_GPIO5 is low.");

        EspressifUlpWakeupLpIo6Low = this.Config<bool>("ESPRESSIF_ULP_WAKEUP_LP_IO6_LOW")
            .Prompt("LP_IO6")
            .Default(false)
            .Help("Wakeup ULP when LP_GPIO6 is low.");

        EspressifUlpWakeupLpIo7Low = this.Config<bool>("ESPRESSIF_ULP_WAKEUP_LP_IO7_LOW")
            .Prompt("LP_IO7")
            .Default(false)
            .Help("Wakeup ULP when LP_GPIO7 is low.");

        if (Symbols.ArchChipEsp32p4.Value)
        {
            EspressifUlpWakeupLpIo8Low = this.Config<bool>("ESPRESSIF_ULP_WAKEUP_LP_IO8_LOW")
                .Prompt("LP_IO8")
                .Default(false)
                .Help("Wakeup ULP when LP_GPIO8 is low");
        }

        if (Symbols.ArchChipEsp32p4.Value)
        {
            EspressifUlpWakeupLpIo9Low = this.Config<bool>("ESPRESSIF_ULP_WAKEUP_LP_IO9_LOW")
                .Prompt("LP_IO9")
                .Default(false)
                .Help("Wakeup ULP when LP_GPIO9 is low");
        }

        if (Symbols.ArchChipEsp32p4.Value)
        {
            EspressifUlpWakeupLpIo10Low = this.Config<bool>("ESPRESSIF_ULP_WAKEUP_LP_IO10_LOW")
                .Prompt("LP_IO10")
                .Default(false)
                .Help("Wakeup ULP when LP_GPIO10 is low");
        }

        if (Symbols.ArchChipEsp32p4.Value)
        {
            EspressifUlpWakeupLpIo11Low = this.Config<bool>("ESPRESSIF_ULP_WAKEUP_LP_IO11_LOW")
                .Prompt("LP_IO11")
                .Default(false)
                .Help("Wakeup ULP when LP_GPIO11 is low");
        }

        if (Symbols.ArchChipEsp32p4.Value)
        {
            EspressifUlpWakeupLpIo12Low = this.Config<bool>("ESPRESSIF_ULP_WAKEUP_LP_IO12_LOW")
                .Prompt("LP_IO12")
                .Default(false)
                .Help("Wakeup ULP when LP_GPIO12 is low");
        }

        if (Symbols.ArchChipEsp32p4.Value)
        {
            EspressifUlpWakeupLpIo13Low = this.Config<bool>("ESPRESSIF_ULP_WAKEUP_LP_IO13_LOW")
                .Prompt("LP_IO13")
                .Default(false)
                .Help("Wakeup ULP when LP_GPIO13 is low");
        }

        if (Symbols.ArchChipEsp32p4.Value)
        {
            EspressifUlpWakeupLpIo14Low = this.Config<bool>("ESPRESSIF_ULP_WAKEUP_LP_IO14_LOW")
                .Prompt("LP_IO14")
                .Default(false)
                .Help("Wakeup ULP when LP_GPIO14 is low");
        }
    }
}

internal sealed class EspressifGPIOsToWakeupUlpWhenHighMenu : Menu
{
    public Config<bool> EspressifUlpWakeupLpIo0High { get; private set; } = null!;
    public Config<bool> EspressifUlpWakeupLpIo1High { get; private set; } = null!;
    public Config<bool> EspressifUlpWakeupLpIo2High { get; private set; } = null!;
    public Config<bool> EspressifUlpWakeupLpIo3High { get; private set; } = null!;
    public Config<bool> EspressifUlpWakeupLpIo4High { get; private set; } = null!;
    public Config<bool> EspressifUlpWakeupLpIo5High { get; private set; } = null!;
    public Config<bool> EspressifUlpWakeupLpIo6High { get; private set; } = null!;
    public Config<bool> EspressifUlpWakeupLpIo7High { get; private set; } = null!;
    public Config<bool> EspressifUlpWakeupLpIo8High { get; private set; } = null!;
    public Config<bool> EspressifUlpWakeupLpIo9High { get; private set; } = null!;
    public Config<bool> EspressifUlpWakeupLpIo10High { get; private set; } = null!;
    public Config<bool> EspressifUlpWakeupLpIo11High { get; private set; } = null!;
    public Config<bool> EspressifUlpWakeupLpIo12High { get; private set; } = null!;
    public Config<bool> EspressifUlpWakeupLpIo13High { get; private set; } = null!;
    public Config<bool> EspressifUlpWakeupLpIo14High { get; private set; } = null!;

    internal EspressifGPIOsToWakeupUlpWhenHighMenu() : base("GPIOs to wakeup ULP when high")
    {
        EspressifUlpWakeupLpIo0High = this.Config<bool>("ESPRESSIF_ULP_WAKEUP_LP_IO0_HIGH")
            .Prompt("LP_IO0")
            .Default(false)
            .Help("Wakeup ULP when LP_GPIO0 is high.");

        EspressifUlpWakeupLpIo1High = this.Config<bool>("ESPRESSIF_ULP_WAKEUP_LP_IO1_HIGH")
            .Prompt("LP_IO1")
            .Default(false)
            .Help("Wakeup ULP when LP_GPIO1 is high.");

        EspressifUlpWakeupLpIo2High = this.Config<bool>("ESPRESSIF_ULP_WAKEUP_LP_IO2_HIGH")
            .Prompt("LP_IO2")
            .Default(false)
            .Help("Wakeup ULP when LP_GPIO2 is high.");

        EspressifUlpWakeupLpIo3High = this.Config<bool>("ESPRESSIF_ULP_WAKEUP_LP_IO3_HIGH")
            .Prompt("LP_IO3")
            .Default(false)
            .Help("Wakeup ULP when LP_GPIO3 is high.");

        EspressifUlpWakeupLpIo4High = this.Config<bool>("ESPRESSIF_ULP_WAKEUP_LP_IO4_HIGH")
            .Prompt("LP_IO4")
            .Default(false)
            .Help("Wakeup ULP when LP_GPIO4 is high.");

        EspressifUlpWakeupLpIo5High = this.Config<bool>("ESPRESSIF_ULP_WAKEUP_LP_IO5_HIGH")
            .Prompt("LP_IO5")
            .Default(false)
            .Help("Wakeup ULP when LP_GPIO5 is high.");

        EspressifUlpWakeupLpIo6High = this.Config<bool>("ESPRESSIF_ULP_WAKEUP_LP_IO6_HIGH")
            .Prompt("LP_IO6")
            .Default(false)
            .Help("Wakeup ULP when LP_GPIO6 is high.");

        EspressifUlpWakeupLpIo7High = this.Config<bool>("ESPRESSIF_ULP_WAKEUP_LP_IO7_HIGH")
            .Prompt("LP_IO7")
            .Default(false)
            .Help("Wakeup ULP when LP_GPIO7 is high.");

        if (Symbols.ArchChipEsp32p4.Value)
        {
            EspressifUlpWakeupLpIo8High = this.Config<bool>("ESPRESSIF_ULP_WAKEUP_LP_IO8_HIGH")
                .Prompt("LP_IO8")
                .Default(false)
                .Help("Wakeup ULP when LP_GPIO8 is high");
        }

        if (Symbols.ArchChipEsp32p4.Value)
        {
            EspressifUlpWakeupLpIo9High = this.Config<bool>("ESPRESSIF_ULP_WAKEUP_LP_IO9_HIGH")
                .Prompt("LP_IO9")
                .Default(false)
                .Help("Wakeup ULP when LP_GPIO9 is high");
        }

        if (Symbols.ArchChipEsp32p4.Value)
        {
            EspressifUlpWakeupLpIo10High = this.Config<bool>("ESPRESSIF_ULP_WAKEUP_LP_IO10_HIGH")
                .Prompt("LP_IO10")
                .Default(false)
                .Help("Wakeup ULP when LP_GPIO10 is high");
        }

        if (Symbols.ArchChipEsp32p4.Value)
        {
            EspressifUlpWakeupLpIo11High = this.Config<bool>("ESPRESSIF_ULP_WAKEUP_LP_IO11_HIGH")
                .Prompt("LP_IO11")
                .Default(false)
                .Help("Wakeup ULP when LP_GPIO11 is high");
        }

        if (Symbols.ArchChipEsp32p4.Value)
        {
            EspressifUlpWakeupLpIo12High = this.Config<bool>("ESPRESSIF_ULP_WAKEUP_LP_IO12_HIGH")
                .Prompt("LP_IO12")
                .Default(false)
                .Help("Wakeup ULP when LP_GPIO12 is high");
        }

        if (Symbols.ArchChipEsp32p4.Value)
        {
            EspressifUlpWakeupLpIo13High = this.Config<bool>("ESPRESSIF_ULP_WAKEUP_LP_IO13_HIGH")
                .Prompt("LP_IO13")
                .Default(false)
                .Help("Wakeup ULP when LP_GPIO13 is high");
        }

        if (Symbols.ArchChipEsp32p4.Value)
        {
            EspressifUlpWakeupLpIo14High = this.Config<bool>("ESPRESSIF_ULP_WAKEUP_LP_IO14_HIGH")
                .Prompt("LP_IO14")
                .Default(false)
                .Help("Wakeup ULP when LP_GPIO14 is high");
        }
    }
}
