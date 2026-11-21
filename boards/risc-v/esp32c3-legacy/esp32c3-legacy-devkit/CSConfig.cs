using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Boards.RiscV.Esp32c3Legacy.Esp32c3LegacyDevkit;

internal sealed class Esp32c3LegacyDevkitMenu : Menu
{
    public Config<int> PmAlarmSec { get; private set; } = null!;
    public Config<int> PmAlarmNsec { get; private set; } = null!;
    public Config<int> PmSleepWakeupSec { get; private set; } = null!;
    public Config<int> PmSleepWakeupNsec { get; private set; } = null!;
    public Config<bool> Esp32c3DevkitRunIram { get; private set; } = null!;
    public Config<bool> Esp32c3StorageMtdEncrypt { get; private set; } = null!;
    public Config<Hex> Esp32c3StorageMtdOffset { get; private set; } = null!;
    public Config<Hex> Esp32c3StorageMtdSize { get; private set; } = null!;

    internal Esp32c3LegacyDevkitMenu()
    {
        if (Symbols.ArchBoardEsp32c3LegacyDevkit.Value)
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

            Esp32c3DevkitRunIram = this.Config<bool>("ESP32C3_DEVKIT_RUN_IRAM")
                .Prompt("Run from IRAM")
                .Default(false);

            if (Symbols.Esp32c3SecureFlashEncEnabled.Value)
            {
                Esp32c3StorageMtdEncrypt = this.Config<bool>("ESP32C3_STORAGE_MTD_ENCRYPT")
                    .Prompt("Encrypt Storage MTD partition")
                    .Default(true);
            }

            if (Symbols.Esp32c3Mtd.Value)
            {
                Esp32c3StorageMtdOffset = this.Config<Hex>("ESP32C3_STORAGE_MTD_OFFSET")
                    .Prompt("Storage MTD base address in SPI Flash")
                    .Default(static () => RuleValue.From("0x180000"), when: static () => !Symbols.Esp32c3HaveOtaPartition.Value)
                    .Default(static () => RuleValue.From("0x250000"), when: static () => Symbols.Esp32c3HaveOtaPartition.Value)
                    .Help("MTD base address in SPI Flash.");
            }

            if (Symbols.Esp32c3Mtd.Value)
            {
                Esp32c3StorageMtdSize = this.Config<Hex>("ESP32C3_STORAGE_MTD_SIZE")
                    .Prompt("Storage MTD size in SPI Flash")
                    .Default(static () => RuleValue.From("0x100000"))
                    .Help("MTD size in SPI Flash.");
            }
        }
    }
}
