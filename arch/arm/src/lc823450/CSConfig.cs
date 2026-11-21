using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Arch.Arm.Src.Lc823450;

internal sealed class Lc823450Menu : Menu
{
    public Lc823450PeripheralSupportMenu PeripheralSupport { get; private set; } = null!;

    internal Lc823450Menu()
    {
        this.Comment("LC823450 Configuration Options");

        PeripheralSupport = this.Add(new Lc823450PeripheralSupportMenu());
    }
}

internal sealed class Lc823450PeripheralSupportMenu : Menu
{
    public enum HsDriverCurrentBoost { Value0, Value5, Value10 }
    public Config<bool> Lc823450Ipl2 { get; private set; } = null!;
    public Config<bool> Lc823450Uart0 { get; private set; } = null!;
    public Config<bool> Lc823450Uart1 { get; private set; } = null!;
    public Config<bool> Lc823450Uart2 { get; private set; } = null!;
    public Config<bool> Lc823450Wdt { get; private set; } = null!;
    public Config<bool> Lc823450Spifi { get; private set; } = null!;
    public Config<bool> Lc823450SpifiQuadio { get; private set; } = null!;
    public Config<bool> Lc823450SpifiBoot { get; private set; } = null!;
    public Config<bool> Lc823450Sdif { get; private set; } = null!;
    public Config<bool> Lc823450SdifPatch { get; private set; } = null!;
    public Config<bool> Lc823450SdifSdc { get; private set; } = null!;
    public Config<bool> Lc823450SdcDma { get; private set; } = null!;
    public Config<bool> Lc823450Mtd { get; private set; } = null!;
    public Config<int> MtdDevMax { get; private set; } = null!;
    public Config<int> MtdDevnoEmmc { get; private set; } = null!;
    public Config<int> MtdDevnoSdc { get; private set; } = null!;
    public Config<string> MtdDevpath0 { get; private set; } = null!;
    public Config<string> MtdDevpath1 { get; private set; } = null!;
    public Config<string> MtdConfigDevpath { get; private set; } = null!;
    public Config<string> MtdRecoveryDevpath { get; private set; } = null!;
    public Config<string> MtdKernelDevpath { get; private set; } = null!;
    public Config<string> MtdEtcDevpath { get; private set; } = null!;
    public Config<string> MtdSystemDevpath { get; private set; } = null!;
    public Config<string> MtdLogDevpath { get; private set; } = null!;
    public Config<string> MtdCacheDevpath { get; private set; } = null!;
    public Config<string> MtdCpDevpath { get; private set; } = null!;
    public Config<int> MtdCpStartblock { get; private set; } = null!;
    public Config<int> Lc823450I2cTimeosec { get; private set; } = null!;
    public Config<int> Lc823450I2cTimeoms { get; private set; } = null!;
    public Config<bool> Lc823450I2c0 { get; private set; } = null!;
    public Config<bool> Lc823450I2c1 { get; private set; } = null!;
    public Config<bool> Lc823450I2s0 { get; private set; } = null!;
    public Config<bool> Lc823450SpiDma { get; private set; } = null!;
    public Config<bool> Lc823450Pwm0Ch0 { get; private set; } = null!;
    public Config<bool> Lc823450Pwm0Ch1 { get; private set; } = null!;
    public Config<bool> Lc823450Pwm1Ch0 { get; private set; } = null!;
    public Config<bool> Lc823450Pwm1Ch1 { get; private set; } = null!;
    public Choice<HsDriverCurrentBoost> SelectedHsDriverCurrentBoost { get; private set; } = null!;
    public Config<bool> Lc823450Lsistby { get; private set; } = null!;
    public Config<bool> Lc823450Mtm0Tick { get; private set; } = null!;
    public Config<bool> Lc823450SleepMode { get; private set; } = null!;
    public Config<bool> HrtTimer { get; private set; } = null!;
    public Config<bool> Dvfs { get; private set; } = null!;

    internal Lc823450PeripheralSupportMenu() : base("LC823450 Peripheral Support")
    {
        Lc823450Ipl2 = this.Config<bool>("LC823450_IPL2")
            .Prompt("IPL2")
            .Default(false);
        if (Symbols.Lc823450Ipl2.Value)
        {
            Symbols.Bch.Value = true;
        }

        Lc823450Uart0 = this.Config<bool>("LC823450_UART0")
            .Prompt("UART0")
            .Default(false);
        if (Symbols.Lc823450Uart0.Value)
        {
            Symbols.Uart0Serialdriver.Value = true;
            Symbols.ArchHaveSerialTermios.Value = true;
        }

        Lc823450Uart1 = this.Config<bool>("LC823450_UART1")
            .Prompt("UART1")
            .Default(false);
        if (Symbols.Lc823450Uart1.Value)
        {
            Symbols.Uart1Serialdriver.Value = true;
            Symbols.ArchHaveSerialTermios.Value = true;
        }

        Lc823450Uart2 = this.Config<bool>("LC823450_UART2")
            .Prompt("UART2")
            .Default(false);
        if (Symbols.Lc823450Uart2.Value)
        {
            Symbols.Uart2Serialdriver.Value = true;
            Symbols.ArchHaveSerialTermios.Value = true;
        }

        Lc823450Wdt = this.Config<bool>("LC823450_WDT")
            .Prompt("Watchdog")
            .Default(false);
        if (Symbols.Lc823450Wdt.Value)
        {
            Symbols.Watchdog.Value = true;
        }

        Lc823450Spifi = this.Config<bool>("LC823450_SPIFI")
            .Prompt("SPI Flash Interface (SPIFI)")
            .Default(false);

        if (Lc823450Spifi.Value)
        {
            Lc823450SpifiQuadio = this.Config<bool>("LC823450_SPIFI_QUADIO")
                .Prompt("SPIFI 4bit access")
                .Default(true);

            Lc823450SpifiBoot = this.Config<bool>("LC823450_SPIFI_BOOT")
                .Prompt("Boot from an external SPI flash")
                .Default(false);
        }

        Lc823450Sdif = this.Config<bool>("LC823450_SDIF")
            .Prompt("SD/eMMC driver")
            .Default(true);

        if (Lc823450Sdif.Value)
        {
            Lc823450SdifPatch = this.Config<bool>("LC823450_SDIF_PATCH")
                .Prompt("SD/eMMC driver patch support")
                .Default(false);

            Lc823450SdifSdc = this.Config<bool>("LC823450_SDIF_SDC")
                .Prompt("SD card support")
                .Default(false);

            Lc823450SdcDma = this.Config<bool>("LC823450_SDC_DMA")
                .Prompt("DMA support for eMMC/SD")
                .Default(true);
            if (Symbols.Lc823450SdcDma.Value)
            {
                Symbols.ArchDma.Value = true;
            }
        }

        Lc823450Mtd = this.Config<bool>("LC823450_MTD")
            .Prompt("LC823450 MTD devices")
            .Default(false)
            .Help("Build support for LC823450 MTD eMMC/uSD");
        if (Symbols.Lc823450Mtd.Value)
        {
            Symbols.MtdPartition.Value = true;
        }

        if (Lc823450Mtd.Value)
        {
            MtdDevMax = this.Config<int>("MTD_DEV_MAX")
                .Prompt("Max MTD devices")
                .Default(2);

            MtdDevnoEmmc = this.Config<int>("MTD_DEVNO_EMMC")
                .Prompt("Device No. for eMMC")
                .Default(0);

            MtdDevnoSdc = this.Config<int>("MTD_DEVNO_SDC")
                .Prompt("Device No. for SD")
                .Default(1);

            MtdDevpath0 = this.Config<string>("MTD_DEVPATH0")
                .Prompt("Device path for eMMC")
                .Default("/dev/mtdblock0");

            MtdDevpath1 = this.Config<string>("MTD_DEVPATH1")
                .Prompt("Device path for SD")
                .Default("/dev/mtdblock1");

            MtdConfigDevpath = this.Config<string>("MTD_CONFIG_DEVPATH")
                .Prompt("Device path for config")
                .Default("/dev/mtdblock0p2");

            MtdRecoveryDevpath = this.Config<string>("MTD_RECOVERY_DEVPATH")
                .Prompt("Device path for recovery")
                .Default("/dev/mtdblock0p3");

            MtdKernelDevpath = this.Config<string>("MTD_KERNEL_DEVPATH")
                .Prompt("Device path for kernel")
                .Default("/dev/mtdblock0p4");

            MtdEtcDevpath = this.Config<string>("MTD_ETC_DEVPATH")
                .Prompt("Device path for etc")
                .Default("/dev/mtdblock0p5");

            MtdSystemDevpath = this.Config<string>("MTD_SYSTEM_DEVPATH")
                .Prompt("Device path for system")
                .Default("/dev/mtdblock0p6");

            MtdLogDevpath = this.Config<string>("MTD_LOG_DEVPATH")
                .Prompt("Device path for log")
                .Default("/dev/mtdblock0p7");

            MtdCacheDevpath = this.Config<string>("MTD_CACHE_DEVPATH")
                .Prompt("Device path for cache")
                .Default("/dev/mtdblock0p9");

            MtdCpDevpath = this.Config<string>("MTD_CP_DEVPATH")
                .Prompt("Device path for content on eMMC")
                .Default("/dev/mtdblock0p10");

            MtdCpStartblock = this.Config<int>("MTD_CP_STARTBLOCK")
                .Prompt("Start block for content on eMMC")
                .Default(602112);
        }

        if (Symbols.I2c.Value)
        {
            Lc823450I2cTimeosec = this.Config<int>("LC823450_I2C_TIMEOSEC")
                .Prompt("I2C timeout (sec)")
                .Default(1)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("2"));
        }

        if (Symbols.I2c.Value)
        {
            Lc823450I2cTimeoms = this.Config<int>("LC823450_I2C_TIMEOMS")
                .Prompt("I2C timeout (msec)")
                .Default(500)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("999"));
        }

        if (Symbols.I2c.Value)
        {
            Lc823450I2c0 = this.Config<bool>("LC823450_I2C0")
                .Prompt("I2C0")
                .Default(false);
        }

        if (Symbols.I2c.Value)
        {
            Lc823450I2c1 = this.Config<bool>("LC823450_I2C1")
                .Prompt("I2C1")
                .Default(false);
        }

        if (Symbols.I2s.Value)
        {
            Lc823450I2s0 = this.Config<bool>("LC823450_I2S0")
                .Prompt("I2S0")
                .Default(false);
        }

        Lc823450SpiDma = this.Config<bool>("LC823450_SPI_DMA")
            .Prompt("DMA for SPI")
            .Default(false);
        if (Symbols.Lc823450SpiDma.Value)
        {
            Symbols.ArchDma.Value = true;
        }

        if (Symbols.Pwm.Value)
        {
            Lc823450Pwm0Ch0 = this.Config<bool>("LC823450_PWM0_CH0")
                .Prompt("MTM0-Ch0 PWM device")
                .Default(false);

            Lc823450Pwm0Ch1 = this.Config<bool>("LC823450_PWM0_CH1")
                .Prompt("MTM0-Ch1 PWM device")
                .Default(false);

            Lc823450Pwm1Ch0 = this.Config<bool>("LC823450_PWM1_CH0")
                .Prompt("MTM1-Ch0 PWM device")
                .Default(true);

            Lc823450Pwm1Ch1 = this.Config<bool>("LC823450_PWM1_CH1")
                .Prompt("MTM1-Ch1 PWM device")
                .Default(false);
        }

        SelectedHsDriverCurrentBoost = this.Choice<HsDriverCurrentBoost>(choice =>
        {
            choice.Prompt("HS driver current boost");

            choice.Option(HsDriverCurrentBoost.Value0, "LC823450_USBDEV_CUSTOM_HSDSEL_0", "normal");

            choice.Option(HsDriverCurrentBoost.Value5, "LC823450_USBDEV_CUSTOM_HSDSEL_5", "5% boost");

            choice.Option(HsDriverCurrentBoost.Value10, "LC823450_USBDEV_CUSTOM_HSDSEL_10", "10% boost");
        });

        Lc823450Lsistby = this.Config<bool>("LC823450_LSISTBY")
            .Prompt("LSI Standby")
            .Default(false);

        Lc823450Mtm0Tick = this.Config<bool>("LC823450_MTM0_TICK")
            .Prompt("use MTM0 for tick")
            .Default(false);

        Lc823450SleepMode = this.Config<bool>("LC823450_SLEEP_MODE")
            .Prompt("sleep mode")
            .Default(false);

        HrtTimer = this.Config<bool>("HRT_TIMER")
            .Prompt("High resolution timer")
            .Default(false);

        Dvfs = this.Config<bool>("DVFS")
            .Prompt("Dynamic Voltage and Frequency Scaling")
            .Default(false);
    }
}
