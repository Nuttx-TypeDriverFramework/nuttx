using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Stm32.Stm32f4discovery;

internal sealed class Stm32f4discoveryMenu : Menu
{
    public Config<bool> Stm32f4disbb { get; private set; } = null!;
    public Config<bool> Stm32Romfs { get; private set; } = null!;
    public Config<int> Stm32RomfsDevMinor { get; private set; } = null!;
    public Config<string> Stm32RomfsMountpoint { get; private set; } = null!;
    public Config<string> Stm32RomfsImagefile { get; private set; } = null!;
    public Config<int> Stm32f4discoUsbhostStacksize { get; private set; } = null!;
    public Config<int> Stm32f4discoUsbhostPrio { get; private set; } = null!;
    public Config<int> Stm32f4discoQetimer { get; private set; } = null!;
    public Config<int> Stm32f4discoTimer { get; private set; } = null!;
    public Config<bool> Stm32f4discoLis3dsh { get; private set; } = null!;
    public Config<bool> PmButtons { get; private set; } = null!;
    public Config<int> PmButtonActivity { get; private set; } = null!;
    public Config<int> PmAlarmSec { get; private set; } = null!;
    public Config<int> PmAlarmNsec { get; private set; } = null!;
    public Config<bool> PmSleepWakeup { get; private set; } = null!;
    public Config<int> PmSleepWakeupSec { get; private set; } = null!;
    public Config<int> PmSleepWakeupNsec { get; private set; } = null!;
    public Config<int> Stm32KmatrixI2cBus { get; private set; } = null!;
    public Config<Hex> Stm32KmatrixI2cAddr { get; private set; } = null!;

    internal Stm32f4discoveryMenu()
    {
        if (Symbols.ArchBoardStm32f4Discovery.Value)
        {
            Stm32f4disbb = this.Config<bool>("STM32F4DISBB")
                .Prompt("STM32F4DIS-BB base board")
                .Default(false)
                .Help("Select if you are using the STM32F4DIS-BB base board with the\nSTM32F4Discovery.");

            if (Symbols.FsRomfs.Value)
            {
                Stm32Romfs = this.Config<bool>("STM32_ROMFS")
                    .Prompt("Automount baked-in ROMFS image")
                    .Default(false)
                    .Help("Select STM32_ROMFS_IMAGEFILE, STM32_ROMFS_DEV_MINOR, STM32_ROMFS_MOUNTPOINT");
            }

            if (Stm32Romfs.Value)
            {
                Stm32RomfsDevMinor = this.Config<int>("STM32_ROMFS_DEV_MINOR")
                    .Prompt("Minor for the block device backing the data")
                    .Default(64);
            }

            if (Stm32Romfs.Value)
            {
                Stm32RomfsMountpoint = this.Config<string>("STM32_ROMFS_MOUNTPOINT")
                    .Prompt("Mountpoint of the custom romfs image")
                    .Default("/rom");
            }

            if (Stm32Romfs.Value)
            {
                Stm32RomfsImagefile = this.Config<string>("STM32_ROMFS_IMAGEFILE")
                    .Prompt("ROMFS image file to include into build")
                    .Default("../../../../../rom.img");
            }

            if (Symbols.Usbhost.Value)
            {
                Stm32f4discoUsbhostStacksize = this.Config<int>("STM32F4DISCO_USBHOST_STACKSIZE")
                    .Prompt("USB host waiter stack size")
                    .Default(1024);
            }

            if (Symbols.Usbhost.Value)
            {
                Stm32f4discoUsbhostPrio = this.Config<int>("STM32F4DISCO_USBHOST_PRIO")
                    .Prompt("USB host waiter task priority")
                    .Default(100);
            }

            if (Symbols.SensorsQencoder.Value)
            {
                Stm32f4discoQetimer = this.Config<int>("STM32F4DISCO_QETIMER")
                    .Prompt("Timer to use with QE encoder")
                    .Default(2);
            }

            if (Symbols.Timer.Value)
            {
                Stm32f4discoTimer = this.Config<int>("STM32F4DISCO_TIMER")
                    .Prompt("Timer to use with timer driver")
                    .Default(4);
            }

            if (Symbols.Spi.Value)
            {
                if (Symbols.Lis3dsh.Value)
                {
                    Stm32f4discoLis3dsh = this.Config<bool>("STM32F4DISCO_LIS3DSH")
                        .Prompt("Enable LIS3DSH driver for the IMU on STM32F4Discovery (rev. MB997C)")
                        .Default(false)
                        .Default(false)
                        .Help("Select to create a LIS3DSH driver instance for the builtin accelerometer of\nSTM32F4Discovery. Provides /dev/acc0 device file.\nAlso see apps/examples/lis3dsh_reader.\nThe LIS3DSH is available on the STM32F4Discovery rev. MB997C (see the board manual).");
                    if (Symbols.Stm32f4discoLis3dsh.Value)
                    {
                        Symbols.SensorsLis3dsh.Raw = "y";
                    }
                }
            }

            if (Symbols.Pm.Value && Symbols.ArchIrqbuttons.Value)
            {
                PmButtons = this.Config<bool>("PM_BUTTONS")
                    .Prompt("PM button support")
                    .Default(false)
                    .Help("Enable PM button EXTI interrupts to support PM testing");
            }

            if (PmButtons.Value)
            {
                PmButtonActivity = this.Config<int>("PM_BUTTON_ACTIVITY")
                    .Prompt("Button PM activity weight")
                    .Default(10)
                    .Help("The activity weight to report to the power management subsystem when\na button is pressed.");
            }

            if (Symbols.Pm.Value && Symbols.RtcAlarm.Value)
            {
                PmAlarmSec = this.Config<int>("PM_ALARM_SEC")
                    .Prompt("PM_STANDBY delay (seconds)")
                    .Default(15)
                    .Help("Number of seconds to wait in PM_STANDBY before going to PM_STANDBY\nmode.");
            }

            if (Symbols.Pm.Value && Symbols.RtcAlarm.Value)
            {
                PmAlarmNsec = this.Config<int>("PM_ALARM_NSEC")
                    .Prompt("PM_STANDBY delay (nanoseconds)")
                    .Default(0)
                    .Help("Number of additional nanoseconds to wait in PM_STANDBY before going\nto PM_STANDBY mode.");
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
                    .Help("Number of additional nanoseconds to wait in PM_SLEEP before going to\nPM_STANDBY mode.");
            }

            if (Symbols.InputKmatrixI2c.Value)
            {
                Stm32KmatrixI2cBus = this.Config<int>("STM32_KMATRIX_I2C_BUS")
                    .Prompt("I2C Bus Number")
                    .Default(1)
                    .Help("I2C bus number to use for the keyboard matrix GPIO expander.\nCommon values: 1 or 2 (depends on available I2C interfaces).");

                Stm32KmatrixI2cAddr = this.Config<Hex>("STM32_KMATRIX_I2C_ADDR")
                    .Prompt("I2C Slave Address of GPIO Expander")
                    .Default(static () => RuleValue.From("0x20"))
                    .Help("I2C slave address of the GPIO expander (PCF8574 or MCP23017).\nPCF8574/MCP23017 default addresses (7-bit):\n  0x20-0x27: varies with A0-A2 pins (default is 0x20)");
            }
        }
    }
}
