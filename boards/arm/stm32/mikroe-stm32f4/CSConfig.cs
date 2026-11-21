using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Stm32.MikroeStm32f4;

internal sealed class MikroeStm32f4Menu : Menu
{
    public Config<bool> MikroeFlash { get; private set; } = null!;
    public Config<int> MikroeFlashMinor { get; private set; } = null!;
    public Config<bool> MikroeFlashPart { get; private set; } = null!;
    public Config<bool> MikroeFlashConfigPart { get; private set; } = null!;
    public Config<int> MikroeFlashConfigPartNumber { get; private set; } = null!;
    public Config<string> MikroeFlashPartList { get; private set; } = null!;
    public Config<bool> MikroeRammtd { get; private set; } = null!;
    public Config<int> MikroeRammtdMinor { get; private set; } = null!;
    public Config<int> MikroeRammtdSize { get; private set; } = null!;
    public Config<int> MikroeQetimer { get; private set; } = null!;
    public Config<int> PmAlarmSec { get; private set; } = null!;
    public Config<int> PmAlarmNsec { get; private set; } = null!;
    public Config<bool> PmSleepWakeup { get; private set; } = null!;
    public Config<int> PmSleepWakeupSec { get; private set; } = null!;
    public Config<int> PmSleepWakeupNsec { get; private set; } = null!;

    internal MikroeStm32f4Menu()
    {
        if (Symbols.ArchBoardMikroeStm32f4.Value)
        {
            MikroeFlash = this.Config<bool>("MIKROE_FLASH")
                .Prompt("MTD driver for onboard 1M FLASH")
                .Default(false)
                .Help("Configures an MTD device for use with the onboard flash");
            if (Symbols.MikroeFlash.Value)
            {
                Symbols.Mtd.Value = true;
                Symbols.MtdM25p.Value = true;
                Symbols.MtdSmart.Value = true;
                Symbols.FsSmartfs.Value = true;
                Symbols.Stm32Spi3.Value = true;
                Symbols.MtdByteWrite.Value = true;
            }

            if (MikroeFlash.Value)
            {
                MikroeFlashMinor = this.Config<int>("MIKROE_FLASH_MINOR")
                    .Prompt("Minor number for the FLASH /dev/smart entry")
                    .Default(0)
                    .Help("Sets the minor number for the FLASH MTD /dev entry");
            }

            if (MikroeFlash.Value)
            {
                MikroeFlashPart = this.Config<bool>("MIKROE_FLASH_PART")
                    .Prompt("Enable partition support on FLASH")
                    .Default(false)
                    .Help("Enables creation of partitions on the FLASH");
            }

            if (MikroeFlashPart.Value)
            {
                if (Symbols.PlatformConfigdata.Value)
                {
                    MikroeFlashConfigPart = this.Config<bool>("MIKROE_FLASH_CONFIG_PART")
                        .Prompt("Create application config data partition on FLASH")
                        .Default(true)
                        .Help("Enables creation of a /dev/config partition on the FLASH");
                }
            }

            if (MikroeFlashConfigPart.Value)
            {
                MikroeFlashConfigPartNumber = this.Config<int>("MIKROE_FLASH_CONFIG_PART_NUMBER")
                    .Prompt("Index number of config partition (in list below)")
                    .Default(0)
                    .Help("Specifies the index number of the config data partition\nfrom the partition list.");
            }

            if (MikroeFlashPart.Value)
            {
                MikroeFlashPartList = this.Config<string>("MIKROE_FLASH_PART_LIST")
                    .Prompt("Flash partition size list")
                    .Default("8,248,768")
                    .Help("Comma separated list of partition sizes in KB.");
            }

            MikroeRammtd = this.Config<bool>("MIKROE_RAMMTD")
                .Prompt("MTD driver for SMARTFS RAM disk")
                .Default(false)
                .Help("Configures an MTD based RAM device for use with SMARTFS.");
            if (Symbols.MikroeRammtd.Value)
            {
                Symbols.Mtd.Value = true;
                Symbols.Rammtd.Value = true;
            }

            if (MikroeRammtd.Value)
            {
                MikroeRammtdMinor = this.Config<int>("MIKROE_RAMMTD_MINOR")
                    .Prompt("Minor number for RAM /dev/smart entry")
                    .Default(1)
                    .Help("Sets the minor number for the RAM MTD /dev entry");
            }

            if (MikroeRammtd.Value)
            {
                MikroeRammtdSize = this.Config<int>("MIKROE_RAMMTD_SIZE")
                    .Prompt("Size in KB of the RAM device to create")
                    .Default(32)
                    .Help("Sets the size of static RAM allocation for the SMART RAM device");
            }

            if (Symbols.SensorsQencoder.Value)
            {
                MikroeQetimer = this.Config<int>("MIKROE_QETIMER")
                    .Prompt("Timer to use with QE encoder")
                    .Default(3);
            }

            if (Symbols.Pm.Value && Symbols.RtcAlarm.Value)
            {
                PmAlarmSec = this.Config<int>("PM_ALARM_SEC")
                    .Prompt("PM_STANDBY delay (seconds)")
                    .Default(15)
                    .Help("Number of seconds to wait in PM_STANDBY before going to PM_STANDBY mode.");
            }

            if (Symbols.Pm.Value && Symbols.RtcAlarm.Value)
            {
                PmAlarmNsec = this.Config<int>("PM_ALARM_NSEC")
                    .Prompt("PM_STANDBY delay (nanoseconds)")
                    .Default(0)
                    .Help("Number of additional nanoseconds to wait in PM_STANDBY before going to PM_STANDBY mode.");
            }

            if (Symbols.Pm.Value && Symbols.RtcAlarm.Value)
            {
                PmSleepWakeup = this.Config<bool>("PM_SLEEP_WAKEUP")
                    .Prompt("PM_SLEEP wake-up alarm")
                    .Default(false)
                    .Help("Wake-up of PM_SLEEP mode after a delay and resume normal operation.");
            }

            if (Symbols.Pm.Value && Symbols.RtcAlarm.Value)
            {
                PmSleepWakeupSec = this.Config<int>("PM_SLEEP_WAKEUP_SEC")
                    .Prompt("PM_SLEEP delay (seconds)")
                    .Default(10)
                    .Help("Number of seconds to wait in PM_SLEEP before going to PM_STANDBY mode.");
            }

            if (Symbols.Pm.Value && Symbols.RtcAlarm.Value)
            {
                PmSleepWakeupNsec = this.Config<int>("PM_SLEEP_WAKEUP_NSEC")
                    .Prompt("PM_SLEEP delay (nanoseconds)")
                    .Default(0)
                    .Help("Number of additional nanoseconds to wait in PM_SLEEP before going to PM_STANDBY mode.");
            }
        }
    }
}
