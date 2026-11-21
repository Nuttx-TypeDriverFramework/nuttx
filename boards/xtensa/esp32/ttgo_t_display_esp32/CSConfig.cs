using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Boards.Xtensa.Esp32.TtgoTDisplayEsp32;

internal sealed class TtgoTDisplayEsp32Menu : Menu
{
    public Config<int> PmAlarmSec { get; private set; } = null!;
    public Config<int> PmAlarmNsec { get; private set; } = null!;
    public Config<int> PmSleepWakeupSec { get; private set; } = null!;
    public Config<int> PmSleepWakeupNsec { get; private set; } = null!;
    public TtgoTDisplayEsp32PsramClockAndCsIoForEsp32DowdMenu PsramClockAndCsIoForEsp32Dowd { get; private set; } = null!;
    public TtgoTDisplayEsp32PsramClockAndCsIoForEsp32D2wdMenu PsramClockAndCsIoForEsp32D2wd { get; private set; } = null!;
    public TtgoTDisplayEsp32PsramClockAndCsIoForEsp32PicoMenu PsramClockAndCsIoForEsp32Pico { get; private set; } = null!;
    public Config<int> Esp32SpiramSpiwpSd3Pin { get; private set; } = null!;

    internal TtgoTDisplayEsp32Menu()
    {
        if (Symbols.ArchBoardTtgoTDisplayEsp32.Value)
        {
            if (Symbols.Pm.Value)
            {
                PmAlarmSec = this.Config<int>("PM_ALARM_SEC")
                    .Prompt("PM_STANDBY delay (seconds)")
                    .Default(15)
                    .Help("Number of seconds to wait in PM_STANDBY before going to PM_STANDBY mode.");

                PmAlarmNsec = this.Config<int>("PM_ALARM_NSEC")
                    .Prompt("PM_STANDBY delay (nanoseconds)")
                    .Default(0)
                    .Help("Number of additional nanoseconds to wait in PM_STANDBY before going to PM_STANDBY mode.");

                PmSleepWakeupSec = this.Config<int>("PM_SLEEP_WAKEUP_SEC")
                    .Prompt("PM_SLEEP delay (seconds)")
                    .Default(20)
                    .Help("Number of seconds to wait in PM_SLEEP.");

                PmSleepWakeupNsec = this.Config<int>("PM_SLEEP_WAKEUP_NSEC")
                    .Prompt("PM_SLEEP delay (nanoseconds)")
                    .Default(0)
                    .Help("Number of additional nanoseconds to wait in PM_SLEEP.");
            }

            if (Symbols.Esp32Spiram.Value)
            {
                PsramClockAndCsIoForEsp32Dowd = this.Add(new TtgoTDisplayEsp32PsramClockAndCsIoForEsp32DowdMenu());

                PsramClockAndCsIoForEsp32D2wd = this.Add(new TtgoTDisplayEsp32PsramClockAndCsIoForEsp32D2wdMenu());

                PsramClockAndCsIoForEsp32Pico = this.Add(new TtgoTDisplayEsp32PsramClockAndCsIoForEsp32PicoMenu());

                Esp32SpiramSpiwpSd3Pin = this.Config<int>("ESP32_SPIRAM_SPIWP_SD3_PIN")
                    .Prompt("SPI PSRAM WP(SD3) Pin when customising pins via eFuse (read help)")
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("33"))
                    .Default(7)
                    .Help("This value is ignored unless flash mode is set to DIO or DOUT and\nthe SPI flash pins have been overridden by setting the eFuses\nSPI_PAD_CONFIG_xxx.\n\nWhen this is the case, the eFuse config only defines 3 of the 4\nQuad I/O data pins. The WP pin (aka ESP32 pin \"SD_DATA_3\" or SPI\nflash pin \"IO2\") is not specified in eFuse. And the psram only\nhas QPI mode, the WP pin is necessary, so we need to configure\nthis value here.\n\nWhen flash mode is set to QIO or QOUT, the PSRAM WP pin will be\nset as the value configured in bootloader.\n\nFor ESP32-PICO chip, the default value of this config should be 7.");
            }
        }
    }
}

internal sealed class TtgoTDisplayEsp32PsramClockAndCsIoForEsp32DowdMenu : Menu
{
    public Config<int> D0wdPsramClkIo { get; private set; } = null!;
    public Config<int> D0wdPsramCsIo { get; private set; } = null!;

    internal TtgoTDisplayEsp32PsramClockAndCsIoForEsp32DowdMenu() : base("PSRAM clock and cs IO for ESP32-DOWD")
    {
        D0wdPsramClkIo = this.Config<int>("D0WD_PSRAM_CLK_IO")
            .Prompt("PSRAM CLK IO number")
            .Range(static () => RuleValue.From("0"), static () => RuleValue.From("33"))
            .Default(17)
            .Help("The PSRAM CLOCK IO can be any unused GPIO, user can config it\nbased on hardware design. If user use 1.8V flash and 1.8V psram,\nthis value can only be one of 6, 7, 8, 9, 10, 11, 16, 17.");

        D0wdPsramCsIo = this.Config<int>("D0WD_PSRAM_CS_IO")
            .Prompt("PSRAM CS IO number")
            .Range(static () => RuleValue.From("0"), static () => RuleValue.From("33"))
            .Default(16)
            .Help("The PSRAM CS IO can be any unused GPIO, user can config it based\non hardware design. If user use 1.8V flash and 1.8V psram, this\nvalue can only be one of 6, 7, 8, 9, 10, 11, 16, 17.");
    }
}

internal sealed class TtgoTDisplayEsp32PsramClockAndCsIoForEsp32D2wdMenu : Menu
{
    public Config<int> D2wdPsramClkIo { get; private set; } = null!;
    public Config<int> D2wdPsramCsIo { get; private set; } = null!;

    internal TtgoTDisplayEsp32PsramClockAndCsIoForEsp32D2wdMenu() : base("PSRAM clock and cs IO for ESP32-D2WD")
    {
        D2wdPsramClkIo = this.Config<int>("D2WD_PSRAM_CLK_IO")
            .Prompt("PSRAM CLK IO number")
            .Range(static () => RuleValue.From("0"), static () => RuleValue.From("33"))
            .Default(9)
            .Help("User can config it based on hardware design. For ESP32-D2WD chip,\nthe psram can only be 1.8V psram, so this value can only be one\nof 6, 7, 8, 9, 10, 11, 16, 17.");

        D2wdPsramCsIo = this.Config<int>("D2WD_PSRAM_CS_IO")
            .Prompt("PSRAM CS IO number")
            .Range(static () => RuleValue.From("0"), static () => RuleValue.From("33"))
            .Default(10)
            .Help("User can config it based on hardware design. For ESP32-D2WD chip,\nthe psram can only be 1.8V psram, so this value can only be one\nof 6, 7, 8, 9, 10, 11, 16, 17.");
    }
}

internal sealed class TtgoTDisplayEsp32PsramClockAndCsIoForEsp32PicoMenu : Menu
{
    public Config<int> PicoPsramCsIo { get; private set; } = null!;

    internal TtgoTDisplayEsp32PsramClockAndCsIoForEsp32PicoMenu() : base("PSRAM clock and cs IO for ESP32-PICO")
    {
        PicoPsramCsIo = this.Config<int>("PICO_PSRAM_CS_IO")
            .Prompt("PSRAM CS IO number")
            .Range(static () => RuleValue.From("0"), static () => RuleValue.From("33"))
            .Default(10)
            .Help("The PSRAM CS IO can be any unused GPIO, user can config it based on\nhardware design.\nFor ESP32-PICO chip, the psram share clock with flash, so user do\nnot need to configure the clock IO.\nFor the reference hardware design, please refer to\nhttps://www.espressif.com/sites/default/files/documentation/esp32-pico-d4_datasheet_en.pdf");
    }
}
