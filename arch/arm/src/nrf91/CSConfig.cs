using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Arch.Arm.Src.Nrf91;

internal sealed class Nrf91Menu : Menu
{
    public enum NRF91ChipSelection { Nrf9160 }
    public Choice<NRF91ChipSelection> SelectedNRF91ChipSelection { get; private set; } = null!;
    public Config<bool> Nrf91CpuappMemRam256 { get; private set; } = null!;
    public Config<Hex> Nrf91CpuappMemRamSize { get; private set; } = null!;
    public Config<bool> Nrf91CpuappMemFlash1024 { get; private set; } = null!;
    public Config<Hex> Nrf91CpuappMemFlashSize { get; private set; } = null!;
    public Config<bool> Nrf91EnableApprotect { get; private set; } = null!;
    public Config<bool> Nrf91UicrHfxoWorkaround { get; private set; } = null!;
    public Config<bool> Nrf91LfxoErrata31Workaround { get; private set; } = null!;
    public Config<bool> Nrf91DcdcErrata15Workaround { get; private set; } = null!;
    public Config<bool> Nrf91FicrNsWorkaround { get; private set; } = null!;
    public Config<bool> Nrf91I2cMaster { get; private set; } = null!;
    public Config<bool> Nrf91SpiMaster { get; private set; } = null!;
    public Config<bool> Nrf91Ipc { get; private set; } = null!;
    public Config<bool> Nrf91Uart { get; private set; } = null!;
    public Config<bool> Nrf91Timer { get; private set; } = null!;
    public Config<bool> Nrf91Pwm { get; private set; } = null!;
    public Config<bool> Nrf91Rtc { get; private set; } = null!;
    public Config<bool> Nrf91Serial0 { get; private set; } = null!;
    public Config<bool> Nrf91Serial2 { get; private set; } = null!;
    public Config<bool> Nrf91Serial3 { get; private set; } = null!;
    public Config<bool> Nrf91Serial4 { get; private set; } = null!;
    public Nrf91NRF91PeripheralSelectionMenu NRF91PeripheralSelection { get; private set; } = null!;
    public Nrf91SpuConfigurationMenu SpuConfiguration { get; private set; } = null!;
    public Config<Hex> Nrf91NonsecureRamFicrOffset { get; private set; } = null!;
    public Config<bool> Nrf91NonsecureRamFicr { get; private set; } = null!;
    public Nrf91ClockConfigurationMenu ClockConfiguration { get; private set; } = null!;
    public Nrf91SystemTimerMenu SystemTimer { get; private set; } = null!;
    public Config<bool> Nrf91FlashPrefetch { get; private set; } = null!;
    public Config<bool> Nrf91Progmem { get; private set; } = null!;
    public Nrf91GpioInterruptConfigurationMenu GpioInterruptConfiguration { get; private set; } = null!;
    public Nrf91PwmConfigurationMenu PwmConfiguration { get; private set; } = null!;
    public Nrf91SaadcConfigurationMenu SaadcConfiguration { get; private set; } = null!;
    public Nrf91SpiConfigurationMenu SpiConfiguration { get; private set; } = null!;
    public Nrf91I2cMasterConfigurationMenu I2cMasterConfiguration { get; private set; } = null!;
    public Config<bool> Nrf91Modem { get; private set; } = null!;
    public Config<Hex> Nrf91ModemShmemTxSize { get; private set; } = null!;
    public Config<Hex> Nrf91ModemShmemRxSize { get; private set; } = null!;
    public Config<Hex> Nrf91ModemShmemTraceSize { get; private set; } = null!;
    public Config<Hex> Nrf91ModemShmemSize { get; private set; } = null!;
    public Config<bool> Nrf91ModemLog { get; private set; } = null!;
    public Config<bool> Nrf91ModemAt { get; private set; } = null!;
    public Config<bool> Nrf91ModemLtem { get; private set; } = null!;
    public Config<bool> Nrf91ModemNbiot { get; private set; } = null!;
    public Config<bool> Nrf91ModemGnss { get; private set; } = null!;
    public Config<int> Nrf91ModemPreference { get; private set; } = null!;

    internal Nrf91Menu()
    {
        this.Comment("nRF91 Configuration Options");

        if (Symbols.ArchChipNrf91.Value)
        {
            SelectedNRF91ChipSelection = this.Choice<NRF91ChipSelection>(choice =>
            {
                choice.Prompt("nRF91 Chip Selection");
                choice.Default(NRF91ChipSelection.Nrf9160);

                choice.Option(NRF91ChipSelection.Nrf9160, "ARCH_CHIP_NRF9160", "nRF9160");
            });
        }

        Nrf91CpuappMemRam256 = this.Config<bool>("NRF91_CPUAPP_MEM_RAM_256")
            .Default(true);

        Nrf91CpuappMemRamSize = this.Config<Hex>("NRF91_CPUAPP_MEM_RAM_SIZE")
            .Default(static () => RuleValue.From("0x040000"), when: () => Nrf91CpuappMemRam256.Value);

        Nrf91CpuappMemFlash1024 = this.Config<bool>("NRF91_CPUAPP_MEM_FLASH_1024")
            .Default(true);

        Nrf91CpuappMemFlashSize = this.Config<Hex>("NRF91_CPUAPP_MEM_FLASH_SIZE")
            .Default(static () => RuleValue.From("0x100000"), when: () => Nrf91CpuappMemFlash1024.Value);

        if (!Symbols.ArchTrustzoneNonsecure.Value)
        {
            Nrf91EnableApprotect = this.Config<bool>("NRF91_ENABLE_APPROTECT")
                .Prompt("nRF91 enable APPROTECT")
                .Default(false);

            Nrf91UicrHfxoWorkaround = this.Config<bool>("NRF91_UICR_HFXO_WORKAROUND")
                .Prompt("nRF91 enable UICR HFXO workaround")
                .Default(true);

            Nrf91LfxoErrata31Workaround = this.Config<bool>("NRF91_LFXO_ERRATA31_WORKAROUND")
                .Prompt("nRF91 enable LFXO errata 31 workaround")
                .Default(true);

            Nrf91DcdcErrata15Workaround = this.Config<bool>("NRF91_DCDC_ERRATA15_WORKAROUND")
                .Prompt("nRF91 enable DCDC errata 15 workaround")
                .Default(true);
        }

        Nrf91FicrNsWorkaround = this.Config<bool>("NRF91_FICR_NS_WORKAROUND")
            .Prompt("nRF91 access to FICR in non-secure environment")
            .Default(true);

        Nrf91I2cMaster = this.Config<bool>("NRF91_I2C_MASTER")
            .Default(false);

        Nrf91SpiMaster = this.Config<bool>("NRF91_SPI_MASTER")
            .Default(false);

        Nrf91Ipc = this.Config<bool>("NRF91_IPC");

        Nrf91Uart = this.Config<bool>("NRF91_UART")
            .Default(false);

        Nrf91Timer = this.Config<bool>("NRF91_TIMER")
            .Default(false);

        Nrf91Pwm = this.Config<bool>("NRF91_PWM")
            .Default(false);

        Nrf91Rtc = this.Config<bool>("NRF91_RTC")
            .Default(false);

        Nrf91Serial0 = this.Config<bool>("NRF91_SERIAL0")
            .Default(false);

        Nrf91Serial2 = this.Config<bool>("NRF91_SERIAL2")
            .Default(false);

        Nrf91Serial3 = this.Config<bool>("NRF91_SERIAL3")
            .Default(false);

        Nrf91Serial4 = this.Config<bool>("NRF91_SERIAL4")
            .Default(false);

        NRF91PeripheralSelection = this.Add(new Nrf91NRF91PeripheralSelectionMenu());

        SpuConfiguration = this.Add(new Nrf91SpuConfigurationMenu());

        Nrf91NonsecureRamFicrOffset = this.Config<Hex>("NRF91_NONSECURE_RAM_FICR_OFFSET")
            .Default(static () => RuleValue.From("0x1000"));

        Nrf91NonsecureRamFicr = this.Config<bool>("NRF91_NONSECURE_RAM_FICR")
            .Prompt("Support for non-secure FICR in RAM")
            .Default(false)
            .Help("Support for non-secure FICR in RAM.\nThe last page 4KiB of the RAM is recerved for this.");

        ClockConfiguration = this.Add(new Nrf91ClockConfigurationMenu());

        SystemTimer = this.Add(new Nrf91SystemTimerMenu());

        if (!Symbols.ArchTrustzoneNonsecure.Value)
        {
            Nrf91FlashPrefetch = this.Config<bool>("NRF91_FLASH_PREFETCH")
                .Prompt("Enable FLASH Pre-fetch")
                .Default(true)
                .Help("Enable FLASH prefetch");
        }

        Nrf91Progmem = this.Config<bool>("NRF91_PROGMEM")
            .Prompt("FLASH program memory")
            .Default(false)
            .Help("Enable support FLASH interfaces as defined in include/nuttx/progmem.h");
        if (Symbols.Nrf91Progmem.Value)
        {
            Symbols.ArchHaveProgmem.Value = true;
        }

        GpioInterruptConfiguration = this.Add(new Nrf91GpioInterruptConfigurationMenu());

        PwmConfiguration = this.Add(new Nrf91PwmConfigurationMenu());

        SaadcConfiguration = this.Add(new Nrf91SaadcConfigurationMenu());

        SpiConfiguration = this.Add(new Nrf91SpiConfigurationMenu());

        I2cMasterConfiguration = this.Add(new Nrf91I2cMasterConfigurationMenu());

        if (Symbols.AllowBsdnordicComponents.Value && Symbols.ArchTrustzoneNonsecure.Value)
        {
            Nrf91Modem = this.Config<bool>("NRF91_MODEM")
                .Prompt("nRF91 modem")
                .Default(false);
            if (Symbols.Nrf91Modem.Value)
            {
                Symbols.ArchIrqprio.Value = true;
                Symbols.Nrf91Ipc.Value = true;
                Symbols.Nrf91UseLfclk.Value = true;
                Symbols.Modem.Value = true;
                Symbols.NetdevModemLteIoctl.Value = true;
            }
        }

        if (Nrf91Modem.Value)
        {
            Nrf91ModemShmemTxSize = this.Config<Hex>("NRF91_MODEM_SHMEM_TX_SIZE")
                .Prompt("Modem shmem RX size")
                .Default(static () => RuleValue.From("0x2000"));

            Nrf91ModemShmemRxSize = this.Config<Hex>("NRF91_MODEM_SHMEM_RX_SIZE")
                .Prompt("Modem shmem RX size")
                .Default(static () => RuleValue.From("0x2000"));

            Nrf91ModemShmemTraceSize = this.Config<Hex>("NRF91_MODEM_SHMEM_TRACE_SIZE")
                .Prompt("Modem shmem TRACE size")
                .Default(static () => RuleValue.From("0"));

            Nrf91ModemShmemSize = this.Config<Hex>("NRF91_MODEM_SHMEM_SIZE")
                .Prompt("Modem shmem size")
                .Default(static () => RuleValue.From("0x44e8"))
                .Help("Shared memory size for the modem library must be calculated by user:\n        CONFIG_NRF91_MODEM_SHMEM_SIZE = NRF_MODEM_SHMEM_CTRL_SIZE +\n        CONFIG_NRF91_MODEM_SHMEM_TX_SIZE + CONFIG_NRF91_MODEM_SHMEM_TX_SIZE +\n        CONFIG_NRF91_MODEM_SHMEM_TRACE_SIZE\n\nwhere:\n        NRF_MODEM_SHMEM_CTRL_SIZE is a constant for a given library build\n        and can be found in nrf_modem/include/nrf_modem.h file.");

            Nrf91ModemLog = this.Config<bool>("NRF91_MODEM_LOG")
                .Prompt("Modem with logs")
                .Default(false);

            Nrf91ModemAt = this.Config<bool>("NRF91_MODEM_AT")
                .Prompt("Modem AT interface support")
                .Default(true);

            Nrf91ModemLtem = this.Config<bool>("NRF91_MODEM_LTEM")
                .Prompt("Modem LTE-M mode support")
                .Default(true);

            Nrf91ModemNbiot = this.Config<bool>("NRF91_MODEM_NBIOT")
                .Prompt("Modem NB-IoT mode support")
                .Default(false);

            if (Symbols.SensorsGnss.Value)
            {
                Nrf91ModemGnss = this.Config<bool>("NRF91_MODEM_GNSS")
                    .Prompt("Modem GNSS support")
                    .Default(true);
            }

            Nrf91ModemPreference = this.Config<int>("NRF91_MODEM_PREFERENCE")
                .Prompt("Modem mode preference")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("4"))
                .Help("0 - No preference. Initial system selection is based on history data and USIM\n1 - LTE-M preferred\n2 - NB-IoT preferred\n3 - Network selection priorities override system priority, but LTE-M is preferred\n4 - Network selection priorities override system priority, but NB-IoT is preferred\n\nFor details look at \"nRF9160 AT Commands Command Reference Guid\" from Nordic,\nsection \"5.27 System mode\"");
        }
    }
}

internal sealed class Nrf91NRF91PeripheralSelectionMenu : Menu
{
    public Config<bool> Nrf91Gpiote { get; private set; } = null!;
    public Config<bool> Nrf91I2c0Master { get; private set; } = null!;
    public Config<bool> Nrf91I2c1Master { get; private set; } = null!;
    public Config<bool> Nrf91I2c2Master { get; private set; } = null!;
    public Config<bool> Nrf91I2c3Master { get; private set; } = null!;
    public Config<bool> Nrf91Spi0Master { get; private set; } = null!;
    public Config<bool> Nrf91Spi1Master { get; private set; } = null!;
    public Config<bool> Nrf91Spi2Master { get; private set; } = null!;
    public Config<bool> Nrf91Spi3Master { get; private set; } = null!;
    public Config<bool> Nrf91Uart0 { get; private set; } = null!;
    public Config<bool> Nrf91Uart1 { get; private set; } = null!;
    public Config<bool> Nrf91Timer0 { get; private set; } = null!;
    public Config<bool> Nrf91Timer1 { get; private set; } = null!;
    public Config<bool> Nrf91Timer2 { get; private set; } = null!;
    public Config<bool> Nrf91Pwm0 { get; private set; } = null!;
    public Config<bool> Nrf91Pwm1 { get; private set; } = null!;
    public Config<bool> Nrf91Pwm2 { get; private set; } = null!;
    public Config<bool> Nrf91Pwm3 { get; private set; } = null!;
    public Config<bool> Nrf91Saadc { get; private set; } = null!;
    public Config<bool> Nrf91Rtc0 { get; private set; } = null!;
    public Config<bool> Nrf91Rtc1 { get; private set; } = null!;

    internal Nrf91NRF91PeripheralSelectionMenu() : base("nRF91 Peripheral Selection")
    {
        Nrf91Gpiote = this.Config<bool>("NRF91_GPIOTE")
            .Prompt("GPIOTE (GPIO interrupts)")
            .Default(false);

        Nrf91I2c0Master = this.Config<bool>("NRF91_I2C0_MASTER")
            .Prompt("I2C0 Master")
            .Default(false);
        if (Symbols.Nrf91I2c0Master.Value)
        {
            Symbols.Nrf91I2cMaster.Value = true;
            Symbols.Nrf91Serial0.Value = true;
        }

        Nrf91I2c1Master = this.Config<bool>("NRF91_I2C1_MASTER")
            .Prompt("I2C1 Master")
            .Default(false);
        if (Symbols.Nrf91I2c1Master.Value)
        {
            Symbols.Nrf91I2cMaster.Value = true;
            Symbols.Nrf91Serial1.Raw = "y";
        }

        Nrf91I2c2Master = this.Config<bool>("NRF91_I2C2_MASTER")
            .Prompt("I2C2 Master")
            .Default(false);
        if (Symbols.Nrf91I2c2Master.Value)
        {
            Symbols.Nrf91I2cMaster.Value = true;
            Symbols.Nrf91Serial2.Value = true;
        }

        Nrf91I2c3Master = this.Config<bool>("NRF91_I2C3_MASTER")
            .Prompt("I2C3 Master")
            .Default(false);
        if (Symbols.Nrf91I2c3Master.Value)
        {
            Symbols.Nrf91I2cMaster.Value = true;
            Symbols.Nrf91Serial3.Value = true;
        }

        Nrf91Spi0Master = this.Config<bool>("NRF91_SPI0_MASTER")
            .Prompt("SPI0 Master")
            .Default(false);
        if (Symbols.Nrf91Spi0Master.Value)
        {
            Symbols.Nrf91SpiMaster.Value = true;
            Symbols.Nrf91Serial0.Value = true;
        }

        Nrf91Spi1Master = this.Config<bool>("NRF91_SPI1_MASTER")
            .Prompt("SPI1 Master")
            .Default(false);
        if (Symbols.Nrf91Spi1Master.Value)
        {
            Symbols.Nrf91SpiMaster.Value = true;
            Symbols.Nrf91Serial1.Raw = "y";
        }

        Nrf91Spi2Master = this.Config<bool>("NRF91_SPI2_MASTER")
            .Prompt("SPI2 Master")
            .Default(false);
        if (Symbols.Nrf91Spi2Master.Value)
        {
            Symbols.Nrf91SpiMaster.Value = true;
            Symbols.Nrf91Serial2.Value = true;
        }

        Nrf91Spi3Master = this.Config<bool>("NRF91_SPI3_MASTER")
            .Prompt("SPI3 Master")
            .Default(false);
        if (Symbols.Nrf91Spi3Master.Value)
        {
            Symbols.Nrf91SpiMaster.Value = true;
            Symbols.Nrf91Serial3.Value = true;
        }

        Nrf91Uart0 = this.Config<bool>("NRF91_UART0")
            .Prompt("UART0")
            .Default(false);
        if (Symbols.Nrf91Uart0.Value)
        {
            Symbols.Uart0Serialdriver.Value = true;
            Symbols.Nrf91Uart.Value = true;
            Symbols.Nrf91Serial0.Value = true;
        }

        Nrf91Uart1 = this.Config<bool>("NRF91_UART1")
            .Prompt("UART1")
            .Default(false);
        if (Symbols.Nrf91Uart1.Value)
        {
            Symbols.Uart1Serialdriver.Value = true;
            Symbols.Nrf91Uart.Value = true;
            Symbols.Nrf91Serial1.Raw = "y";
        }

        Nrf91Timer0 = this.Config<bool>("NRF91_TIMER0")
            .Prompt("TIMER0")
            .Default(false);
        if (Symbols.Nrf91Timer0.Value)
        {
            Symbols.Nrf91Timer.Value = true;
        }

        Nrf91Timer1 = this.Config<bool>("NRF91_TIMER1")
            .Prompt("TIMER1")
            .Default(false);
        if (Symbols.Nrf91Timer1.Value)
        {
            Symbols.Nrf91Timer.Value = true;
        }

        Nrf91Timer2 = this.Config<bool>("NRF91_TIMER2")
            .Prompt("TIMER2");
        if (Symbols.Nrf91Timer2.Value)
        {
            Symbols.Nrf91Timer.Value = true;
        }

        Nrf91Pwm0 = this.Config<bool>("NRF91_PWM0")
            .Prompt("PWM0")
            .Default(false);
        if (Symbols.Nrf91Pwm0.Value)
        {
            Symbols.Nrf91Pwm.Value = true;
        }

        Nrf91Pwm1 = this.Config<bool>("NRF91_PWM1")
            .Prompt("PWM1")
            .Default(false);
        if (Symbols.Nrf91Pwm1.Value)
        {
            Symbols.Nrf91Pwm.Value = true;
        }

        Nrf91Pwm2 = this.Config<bool>("NRF91_PWM2")
            .Prompt("PWM2")
            .Default(false);
        if (Symbols.Nrf91Pwm2.Value)
        {
            Symbols.Nrf91Pwm.Value = true;
        }

        Nrf91Pwm3 = this.Config<bool>("NRF91_PWM3")
            .Prompt("PWM3")
            .Default(false);
        if (Symbols.Nrf91Pwm3.Value)
        {
            Symbols.Nrf91Pwm.Value = true;
        }

        Nrf91Saadc = this.Config<bool>("NRF91_SAADC")
            .Prompt("SAADC")
            .Default(false);

        Nrf91Rtc0 = this.Config<bool>("NRF91_RTC0")
            .Prompt("RTC0")
            .Default(false);
        if (Symbols.Nrf91Rtc0.Value)
        {
            Symbols.Nrf91Rtc.Value = true;
        }

        Nrf91Rtc1 = this.Config<bool>("NRF91_RTC1")
            .Prompt("RTC1")
            .Default(false);
        if (Symbols.Nrf91Rtc1.Value)
        {
            Symbols.Nrf91Rtc.Value = true;
        }
    }
}

internal sealed class Nrf91SpuConfigurationMenu : Menu
{
    public enum SpuConfiguration { Custom, Nonsecure, None }
    public Choice<SpuConfiguration> SelectedSpuConfiguration { get; private set; } = null!;
    public Config<bool> Nrf91RegulatorsNs { get; private set; } = null!;
    public Config<bool> Nrf91PowerclockNs { get; private set; } = null!;
    public Config<bool> Nrf91Gpio0Ns { get; private set; } = null!;
    public Config<bool> Nrf91Gpiote1Ns { get; private set; } = null!;
    public Config<bool> Nrf91NvmcNs { get; private set; } = null!;
    public Config<bool> Nrf91Serial0Ns { get; private set; } = null!;
    public Config<bool> Nrf91Serial1Ns { get; private set; } = null!;
    public Config<bool> Nrf91Serial2Ns { get; private set; } = null!;
    public Config<bool> Nrf91Serial3Ns { get; private set; } = null!;
    public Config<bool> Nrf91Serial4Ns { get; private set; } = null!;
    public Config<bool> Nrf91Timer0Ns { get; private set; } = null!;
    public Config<bool> Nrf91Timer1Ns { get; private set; } = null!;
    public Config<bool> Nrf91Timer2Ns { get; private set; } = null!;
    public Config<bool> Nrf91Rtc0Ns { get; private set; } = null!;
    public Config<bool> Nrf91Wdt0Ns { get; private set; } = null!;
    public Config<bool> Nrf91Wdt1Ns { get; private set; } = null!;
    public Config<bool> Nrf91Rtc0Ns2 { get; private set; } = null!;
    public Config<bool> Nrf91Rtc1Ns { get; private set; } = null!;
    public Config<bool> Nrf91Pwm0Ns { get; private set; } = null!;
    public Config<bool> Nrf91Pwm1Ns { get; private set; } = null!;
    public Config<bool> Nrf91Pwm2Ns { get; private set; } = null!;
    public Config<bool> Nrf91Pwm3Ns { get; private set; } = null!;
    public Config<bool> Nrf91IpcNs { get; private set; } = null!;
    public Config<int> Nrf91FlashNsStart { get; private set; } = null!;
    public Config<int> Nrf91RamNsStart { get; private set; } = null!;

    internal Nrf91SpuConfigurationMenu() : base("SPU configuration")
    {
        if (Symbols.ArchTrustzoneSecure.Value)
        {
            SelectedSpuConfiguration = this.Choice<SpuConfiguration>(choice =>
            {
                choice.Prompt("SPU configuration");
                choice.Default(SpuConfiguration.None);

                choice.Option(SpuConfiguration.Custom, "NRF91_SPU_CUSTOM", "Custom SPU configuration")
                    .Help("Enables board-specific NRF91 SPU configuration.");

                choice.Option(SpuConfiguration.Nonsecure, "NRF91_SPU_NONSECURE", "Non-secure SPU configuration");

                choice.Option(SpuConfiguration.None, "NRF91_SPU_NONE", "No SPU configuration");
            });
        }

        if (SelectedSpuConfiguration.Is(SpuConfiguration.Nonsecure))
        {
            Nrf91RegulatorsNs = this.Config<bool>("NRF91_REGULATORS_NS")
                .Prompt("REGULATORS non-secure")
                .Default(false);

            Nrf91PowerclockNs = this.Config<bool>("NRF91_POWERCLOCK_NS")
                .Prompt("POWER/CLOCK non-secure")
                .Default(false);

            Nrf91Gpio0Ns = this.Config<bool>("NRF91_GPIO0_NS")
                .Prompt("GPIO0 non-secure")
                .Default(false);

            Nrf91Gpiote1Ns = this.Config<bool>("NRF91_GPIOTE1_NS")
                .Prompt("GPIOTE1 non-secure")
                .Default(false)
                .Help("Grant the non-secure GPIOTE instance (GPIOTE1) to the non-secure\ndomain, so a non-secure application can use GPIO interrupts.");

            Nrf91NvmcNs = this.Config<bool>("NRF91_NVMC_NS")
                .Prompt("NVMC non-secure")
                .Default(false);

            Nrf91Serial0Ns = this.Config<bool>("NRF91_SERIAL0_NS")
                .Prompt("SERIAL0 non-secure")
                .Default(false);

            Nrf91Serial1Ns = this.Config<bool>("NRF91_SERIAL1_NS")
                .Prompt("SERIAL1 non-secure")
                .Default(false);

            Nrf91Serial2Ns = this.Config<bool>("NRF91_SERIAL2_NS")
                .Prompt("SERIAL2 non-secure")
                .Default(false);

            Nrf91Serial3Ns = this.Config<bool>("NRF91_SERIAL3_NS")
                .Prompt("SERIAL3 non-secure")
                .Default(false);

            Nrf91Serial4Ns = this.Config<bool>("NRF91_SERIAL4_NS")
                .Prompt("SERIAL4 non-secure")
                .Default(false);

            Nrf91Timer0Ns = this.Config<bool>("NRF91_TIMER0_NS")
                .Prompt("TIMER0 non-secure")
                .Default(false);

            Nrf91Timer1Ns = this.Config<bool>("NRF91_TIMER1_NS")
                .Prompt("TIMER1 non-secure")
                .Default(false);

            Nrf91Timer2Ns = this.Config<bool>("NRF91_TIMER2_NS")
                .Prompt("TIMER2 non-secure")
                .Default(false);

            Nrf91Rtc0Ns = this.Config<bool>("NRF91_RTC0_NS")
                .Prompt("RTC0 non-secure")
                .Default(false);

            Nrf91Wdt0Ns = this.Config<bool>("NRF91_WDT0_NS")
                .Prompt("WDT0 non-secure")
                .Default(false);

            Nrf91Wdt1Ns = this.Config<bool>("NRF91_WDT1_NS")
                .Prompt("WDT1 non-secure")
                .Default(false);

            Nrf91Rtc0Ns2 = this.Config<bool>("NRF91_RTC0_NS")
                .Prompt("RTC0 non-secure")
                .Default(false);

            Nrf91Rtc1Ns = this.Config<bool>("NRF91_RTC1_NS")
                .Prompt("RTC1 non-secure")
                .Default(false);

            Nrf91Pwm0Ns = this.Config<bool>("NRF91_PWM0_NS")
                .Prompt("PWM0 non-secure")
                .Default(false);

            Nrf91Pwm1Ns = this.Config<bool>("NRF91_PWM1_NS")
                .Prompt("PWM1 non-secure")
                .Default(false);

            Nrf91Pwm2Ns = this.Config<bool>("NRF91_PWM2_NS")
                .Prompt("PWM2 non-secure")
                .Default(false);

            Nrf91Pwm3Ns = this.Config<bool>("NRF91_PWM3_NS")
                .Prompt("PWM3 non-secure")
                .Default(false);

            Nrf91IpcNs = this.Config<bool>("NRF91_IPC_NS")
                .Prompt("IPC non-secure")
                .Default(false);

            Nrf91FlashNsStart = this.Config<int>("NRF91_FLASH_NS_START")
                .Prompt("FLASH non-secure region start")
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("32"))
                .Default(0);

            Nrf91RamNsStart = this.Config<int>("NRF91_RAM_NS_START")
                .Prompt("RAM non-secure region start")
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("32"))
                .Default(0);
        }
    }
}

internal sealed class Nrf91ClockConfigurationMenu : Menu
{
    public enum LfclkSource { Xtal, Rc }
    public Config<bool> Nrf91HfclkXtal { get; private set; } = null!;
    public Config<bool> Nrf91UseLfclk { get; private set; } = null!;
    public Choice<LfclkSource> SelectedLfclkSource { get; private set; } = null!;

    internal Nrf91ClockConfigurationMenu() : base("Clock Configuration")
    {
        Nrf91HfclkXtal = this.Config<bool>("NRF91_HFCLK_XTAL")
            .Prompt("Enable HFCLK from external crystal")
            .Default(false)
            .Help("If the board includes an external high-frequency crystal, enable this\noption to supply the HFCLK. If this option is disabled, the internal\noscillator will be used.");

        Nrf91UseLfclk = this.Config<bool>("NRF91_USE_LFCLK")
            .Prompt("Enable LFCLK")
            .Default(false)
            .Help("Enable low-frequency clock.");

        if (Nrf91UseLfclk.Value)
        {
            SelectedLfclkSource = this.Choice<LfclkSource>(choice =>
            {
                choice.Prompt("LFCLK source");
                choice.Default(LfclkSource.Xtal);

                choice.Option(LfclkSource.Xtal, "NRF91_LFCLK_XTAL", "External 32.768Khz crystal");

                choice.Option(LfclkSource.Rc, "NRF91_LFCLK_RC", "Internal RC oscillator");
            });
        }
    }
}

internal sealed class Nrf91SystemTimerMenu : Menu
{
    public enum SystemTimerSource { Systick, Rtc }
    public Config<bool> Nrf91Systimer { get; private set; } = null!;
    public Choice<SystemTimerSource> SelectedSystemTimerSource { get; private set; } = null!;
    public Config<int> Nrf91SystimerRtcInstance { get; private set; } = null!;

    internal Nrf91SystemTimerMenu() : base("System Timer")
    {
        Nrf91Systimer = this.Config<bool>("NRF91_SYSTIMER")
            .Default(true);

        SelectedSystemTimerSource = this.Choice<SystemTimerSource>(choice =>
        {
            choice.Prompt("System Timer Source");
            choice.Default(SystemTimerSource.Systick);
            choice.Help("Choose which hardware resource will drive NuttX\nsystem time");

            choice.Option(SystemTimerSource.Systick, "NRF91_SYSTIMER_SYSTICK", "SysTick")
                .Help("Use ARM SysTick. It can be used for tickless and\nnon-tickless mode.\n\nNOTE: nrf91 implementation of WFE/WFI involves is\nincompatible with SysTick. This means that if\nyou choose this option, WFE/WFI will not be used\nin idle loop.");
            if (choice.Is(SystemTimerSource.Systick))
            {
                Symbols.TimerArch.Value = true;
                Symbols.Timer.Value = true;
                Symbols.Armv8mSystick.Value = true;
            }

            choice.Option(SystemTimerSource.Rtc, "NRF91_SYSTIMER_RTC", "RTC")
                .Help("Use RTC timer in tickless mode.");
            if (choice.Is(SystemTimerSource.Rtc))
            {
                Symbols.Nrf91Rtc.Value = true;
                Symbols.SchedTickless.Value = true;
                Symbols.SchedTicklessAlarm.Value = true;
                Symbols.Nrf91UseLfclk.Value = true;
            }
        });

        if (SelectedSystemTimerSource.Is(SystemTimerSource.Rtc))
        {
            Nrf91SystimerRtcInstance = this.Config<int>("NRF91_SYSTIMER_RTC_INSTANCE")
                .Prompt("RTC timer instance")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("1"))
                .Help("Which RTC instance to use to drive the system timer");
        }
    }
}

internal sealed class Nrf91GpioInterruptConfigurationMenu : Menu
{
    public Config<bool> Nrf91PerPinInterrupts { get; private set; } = null!;

    internal Nrf91GpioInterruptConfigurationMenu() : base("GPIO Interrupt Configuration")
    {
        if (Symbols.Nrf91Gpiote.Value)
        {
            Nrf91PerPinInterrupts = this.Config<bool>("NRF91_PER_PIN_INTERRUPTS")
                .Prompt("Per-pin interrupt callbacks")
                .Default(static () => !Symbols.DefaultSmall.Value)
                .Help("The GPIOTE peripheral supports a limited number of channels which can\nbe set to EVENT mode and thus generate interrupts on pin state changes.\nAnother mechanism offered by the GPIO/GPIOTE peripherals is the PORT\nevent. This event is generated from a signal shared by all pins in\nthe GPIO port.\n\nThis option enables the ability to set per-pin callbacks that will\nbe invoked from the main GPIOTE ISR when a PORT event is generated.\nAs this involves extra storage to store each callback, this option can\nbe disabled to save space. In such case, it is possible to set a callback\nfor the whole PORT event directly.");
        }
    }
}

internal sealed class Nrf91PwmConfigurationMenu : Menu
{
    public Config<bool> Nrf91PwmMultichan { get; private set; } = null!;
    public Config<bool> Nrf91Pwm0Ch0 { get; private set; } = null!;
    public Config<bool> Nrf91Pwm0Ch1 { get; private set; } = null!;
    public Config<bool> Nrf91Pwm0Ch2 { get; private set; } = null!;
    public Config<bool> Nrf91Pwm0Ch3 { get; private set; } = null!;
    public Config<bool> Nrf91Pwm1Ch0 { get; private set; } = null!;
    public Config<bool> Nrf91Pwm1Ch1 { get; private set; } = null!;
    public Config<bool> Nrf91Pwm1Ch2 { get; private set; } = null!;
    public Config<bool> Nrf91Pwm1Ch3 { get; private set; } = null!;
    public Config<bool> Nrf91Pwm2Ch0 { get; private set; } = null!;
    public Config<bool> Nrf91Pwm2Ch1 { get; private set; } = null!;
    public Config<bool> Nrf91Pwm2Ch2 { get; private set; } = null!;
    public Config<bool> Nrf91Pwm2Ch3 { get; private set; } = null!;
    public Config<bool> Nrf91Pwm3Ch0 { get; private set; } = null!;
    public Config<bool> Nrf91Pwm3Ch1 { get; private set; } = null!;
    public Config<bool> Nrf91Pwm3Ch2 { get; private set; } = null!;
    public Config<bool> Nrf91Pwm3Ch3 { get; private set; } = null!;
    public Config<int> Nrf91Pwm0Channel { get; private set; } = null!;
    public Config<int> Nrf91Pwm1Channel { get; private set; } = null!;
    public Config<int> Nrf91Pwm2Channel { get; private set; } = null!;
    public Config<int> Nrf91Pwm3Channel { get; private set; } = null!;

    internal Nrf91PwmConfigurationMenu() : base("PWM configuration")
    {
        if (Symbols.Nrf91Pwm.Value)
        {
            Nrf91PwmMultichan = this.Config<bool>("NRF91_PWM_MULTICHAN")
                .Prompt("PWM Multiple Output Channels")
                .Default(false);

            if (Nrf91PwmMultichan.Value)
            {
                if (Symbols.Nrf91Pwm0.Value)
                {
                    Nrf91Pwm0Ch0 = this.Config<bool>("NRF91_PWM0_CH0")
                        .Prompt("PWM0 Channel 0 Output")
                        .Default(false)
                        .Help("Enables channel 0 output.");

                    Nrf91Pwm0Ch1 = this.Config<bool>("NRF91_PWM0_CH1")
                        .Prompt("PWM0 Channel 1 Output")
                        .Default(false)
                        .Help("Enables channel 1 output.");

                    Nrf91Pwm0Ch2 = this.Config<bool>("NRF91_PWM0_CH2")
                        .Prompt("PWM0 Channel 2 Output")
                        .Default(false)
                        .Help("Enables channel 2 output.");

                    Nrf91Pwm0Ch3 = this.Config<bool>("NRF91_PWM0_CH3")
                        .Prompt("PWM0 Channel 3 Output")
                        .Default(false)
                        .Help("Enables channel 3 output.");
                }

                if (Symbols.Nrf91Pwm1.Value)
                {
                    Nrf91Pwm1Ch0 = this.Config<bool>("NRF91_PWM1_CH0")
                        .Prompt("PWM1 Channel 0 Output")
                        .Default(false)
                        .Help("Enables channel 0 output.");

                    Nrf91Pwm1Ch1 = this.Config<bool>("NRF91_PWM1_CH1")
                        .Prompt("PWM1 Channel 1 Output")
                        .Default(false)
                        .Help("Enables channel 1 output.");

                    Nrf91Pwm1Ch2 = this.Config<bool>("NRF91_PWM1_CH2")
                        .Prompt("PWM1 Channel 2 Output")
                        .Default(false)
                        .Help("Enables channel 2 output.");

                    Nrf91Pwm1Ch3 = this.Config<bool>("NRF91_PWM1_CH3")
                        .Prompt("PWM1 Channel 3 Output")
                        .Default(false)
                        .Help("Enables channel 3 output.");
                }

                if (Symbols.Nrf91Pwm2.Value)
                {
                    Nrf91Pwm2Ch0 = this.Config<bool>("NRF91_PWM2_CH0")
                        .Prompt("PWM2 Channel 0 Output")
                        .Default(false)
                        .Help("Enables channel 0 output.");

                    Nrf91Pwm2Ch1 = this.Config<bool>("NRF91_PWM2_CH1")
                        .Prompt("PWM2 Channel 1 Output")
                        .Default(false)
                        .Help("Enables channel 1 output.");

                    Nrf91Pwm2Ch2 = this.Config<bool>("NRF91_PWM2_CH2")
                        .Prompt("PWM2 Channel 2 Output")
                        .Default(false)
                        .Help("Enables channel 2 output.");

                    Nrf91Pwm2Ch3 = this.Config<bool>("NRF91_PWM2_CH3")
                        .Prompt("PWM2 Channel 3 Output")
                        .Default(false)
                        .Help("Enables channel 3 output.");
                }

                if (Symbols.Nrf91Pwm3.Value)
                {
                    Nrf91Pwm3Ch0 = this.Config<bool>("NRF91_PWM3_CH0")
                        .Prompt("PWM3 Channel 0 Output")
                        .Default(false)
                        .Help("Enables channel 0 output.");

                    Nrf91Pwm3Ch1 = this.Config<bool>("NRF91_PWM3_CH1")
                        .Prompt("PWM3 Channel 1 Output")
                        .Default(false)
                        .Help("Enables channel 1 output.");

                    Nrf91Pwm3Ch2 = this.Config<bool>("NRF91_PWM3_CH2")
                        .Prompt("PWM3 Channel 2 Output")
                        .Default(false)
                        .Help("Enables channel 2 output.");

                    Nrf91Pwm3Ch3 = this.Config<bool>("NRF91_PWM3_CH3")
                        .Prompt("PWM3 Channel 3 Output")
                        .Default(false)
                        .Help("Enables channel 3 output.");
                }
            }

            if (!Nrf91PwmMultichan.Value)
            {
                if (Symbols.Nrf91Pwm0.Value)
                {
                    Nrf91Pwm0Channel = this.Config<int>("NRF91_PWM0_CHANNEL")
                        .Prompt("PWM0 Output Channel")
                        .Default(0)
                        .Range(static () => RuleValue.From("0"), static () => RuleValue.From("3"));
                }

                if (Symbols.Nrf91Pwm1.Value)
                {
                    Nrf91Pwm1Channel = this.Config<int>("NRF91_PWM1_CHANNEL")
                        .Prompt("PWM1 Output Channel")
                        .Default(0)
                        .Range(static () => RuleValue.From("0"), static () => RuleValue.From("3"));
                }

                if (Symbols.Nrf91Pwm2.Value)
                {
                    Nrf91Pwm2Channel = this.Config<int>("NRF91_PWM2_CHANNEL")
                        .Prompt("PWM2 Output Channel")
                        .Default(0)
                        .Range(static () => RuleValue.From("0"), static () => RuleValue.From("3"));
                }

                if (Symbols.Nrf91Pwm3.Value)
                {
                    Nrf91Pwm3Channel = this.Config<int>("NRF91_PWM3_CHANNEL")
                        .Prompt("PWM3 Output Channel")
                        .Default(0)
                        .Range(static () => RuleValue.From("0"), static () => RuleValue.From("3"));
                }
            }
        }
    }
}

internal sealed class Nrf91SaadcConfigurationMenu : Menu
{
    public enum SaadcTriggerSelection { Task, Timer }
    public Choice<SaadcTriggerSelection> SelectedSaadcTriggerSelection { get; private set; } = null!;
    public Config<int> Nrf91SaadcTimerCc { get; private set; } = null!;
    public Config<int> Nrf91SaadcOversample { get; private set; } = null!;
    public Config<int> Nrf91SaadcResolution { get; private set; } = null!;
    public Config<int> Nrf91SaadcChannels { get; private set; } = null!;
    public Config<bool> Nrf91SaadcLimits { get; private set; } = null!;

    internal Nrf91SaadcConfigurationMenu() : base("SAADC Configuration")
    {
        if (Symbols.Nrf91Saadc.Value)
        {
            SelectedSaadcTriggerSelection = this.Choice<SaadcTriggerSelection>(choice =>
            {
                choice.Prompt("SAADC trigger selection");
                choice.Default(SaadcTriggerSelection.Task);
                choice.Help("Choose mode for sample rate control");

                choice.Option(SaadcTriggerSelection.Task, "NRF91_SAADC_TASK", "SAADC Task trigger");

                choice.Option(SaadcTriggerSelection.Timer, "NRF91_SAADC_TIMER", "SAADC Timer trigger");
            });

            if (SelectedSaadcTriggerSelection.Is(SaadcTriggerSelection.Timer))
            {
                Nrf91SaadcTimerCc = this.Config<int>("NRF91_SAADC_TIMER_CC")
                    .Prompt("SAADC Timer CC")
                    .Default(0)
                    .Range(static () => RuleValue.From("80"), static () => RuleValue.From("2047"));
            }

            Nrf91SaadcOversample = this.Config<int>("NRF91_SAADC_OVERSAMPLE")
                .Prompt("SAADC oversample")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("8"))
                .Help("SAADC oversample control");

            Nrf91SaadcResolution = this.Config<int>("NRF91_SAADC_RESOLUTION")
                .Prompt("SAADC resolution")
                .Default(0)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("3"))
                .Help("SAADC resolution 0 - 8 bits, 1 - 10 bits, 2 - 12 bits, 3 - 14 bits");

            Nrf91SaadcChannels = this.Config<int>("NRF91_SAADC_CHANNELS")
                .Prompt("SAADC channels")
                .Default(8)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("8"))
                .Help("SAADC channels");

            Nrf91SaadcLimits = this.Config<bool>("NRF91_SAADC_LIMITS")
                .Prompt("SAADC limits enable")
                .Default(false)
                .Help("SAADC limist enable");
        }
    }
}

internal sealed class Nrf91SpiConfigurationMenu : Menu
{
    public Config<bool> Nrf91SpiMasterInterrupts { get; private set; } = null!;

    internal Nrf91SpiConfigurationMenu() : base("SPI Configuration")
    {
        if (Symbols.Nrf91SpiMaster.Value)
        {
            Nrf91SpiMasterInterrupts = this.Config<bool>("NRF91_SPI_MASTER_INTERRUPTS")
                .Prompt("SPI Master interrupts support")
                .Default(false);
        }
    }
}

internal sealed class Nrf91I2cMasterConfigurationMenu : Menu
{
    public Config<bool> Nrf91I2cMasterDisableNostart { get; private set; } = null!;
    public Config<int> Nrf91I2cMasterCopyBufSize { get; private set; } = null!;

    internal Nrf91I2cMasterConfigurationMenu() : base("I2C Master Configuration")
    {
        if (Symbols.Nrf91I2cMaster.Value)
        {
            Nrf91I2cMasterDisableNostart = this.Config<bool>("NRF91_I2C_MASTER_DISABLE_NOSTART")
                .Prompt("Disable the I2C Master NOSTART flag support")
                .Default(false)
                .Help("To combine two i2c messages that are part of a\nsingle transaction (NO_STOP-NO_START) the nrf91\nhardware requires these be joined into a single\ntransfer. This can be expensive and some devices\ncan get away with multi-part transfers as separate\ntransfers.  Enable this at your own risk!");

            if (!Nrf91I2cMasterDisableNostart.Value)
            {
                Nrf91I2cMasterCopyBufSize = this.Config<int>("NRF91_I2C_MASTER_COPY_BUF_SIZE")
                    .Prompt("Static buffer size for NOSTART flag support")
                    .Default(4)
                    .Help("To combine two i2c messages that are part of a\nsingle transaction (NO_STOP-NO_START) the nrf91\nhardware requires these be joined into a single\ntransfer. This static buffer will be used if the\ntransaction will fit otherwise it will fall back\non malloc.");
            }
        }
    }
}
