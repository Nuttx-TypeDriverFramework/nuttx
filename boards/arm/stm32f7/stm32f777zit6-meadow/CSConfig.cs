using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Stm32f7.Stm32f777zit6Meadow;

internal sealed class Stm32f777zit6MeadowMenu : Menu
{
    public enum SelectMainBoardModel { F7microDefault, Projectlab, F7CoreCompute }
    public Config<bool> HcomFilesystemInit { get; private set; } = null!;
    public Config<bool> HcomMtdStressTest { get; private set; } = null!;
    public Config<bool> HcomMonoStderrStdout { get; private set; } = null!;
    public Config<bool> HcomMonoRemoteDebugging { get; private set; } = null!;
    public Config<string> HcomCommsDeviceName { get; private set; } = null!;
    public Config<string> MeadowCloud { get; private set; } = null!;
    public Config<bool> MeadowEthnetIncludeInBuild { get; private set; } = null!;
    public Config<bool> HcomEsp32Comms { get; private set; } = null!;
    public Stm32f777zit6MeadowEsp32CoprocessorConfigurationMenu Esp32CoprocessorConfiguration { get; private set; } = null!;
    public Config<bool> ArchBoardMeadow { get; private set; } = null!;
    public Config<bool> MeadowAdc { get; private set; } = null!;
    public Config<bool> MeadowHcom { get; private set; } = null!;
    public Config<bool> MeadowTimerSupport { get; private set; } = null!;
    public Config<bool> MeadowPwrMgmtSupport { get; private set; } = null!;
    public Config<bool> BoardDualCdcacm { get; private set; } = null!;
    public Choice<SelectMainBoardModel> SelectedSelectMainBoardModel { get; private set; } = null!;

    internal Stm32f777zit6MeadowMenu()
    {
        if (Symbols.ArchBoardMeadowF7micro.Value)
        {
            HcomFilesystemInit = this.Config<bool>("HCOM_FILESYSTEM_INIT")
                .Prompt("Enables HCOM FS initialization support")
                .Default(true);

            HcomMtdStressTest = this.Config<bool>("HCOM_MTD_STRESS_TEST")
                .Prompt("Enables HCOM MTD stress testing support")
                .Default(false);

            HcomMonoStderrStdout = this.Config<bool>("HCOM_MONO_STDERR_STDOUT")
                .Prompt("Enables HCOM routing of Mono stdout and stderr to PC/Mac")
                .Default(true);

            HcomMonoRemoteDebugging = this.Config<bool>("HCOM_MONO_REMOTE_DEBUGGING")
                .Prompt("Enables HCOM Mono remote debugging support")
                .Default(true);

            HcomCommsDeviceName = this.Config<string>("HCOM_COMMS_DEVICE_NAME")
                .Prompt("Specifies the device name for HCOM communications")
                .Default("/dev/ttyACM0");

            MeadowCloud = this.Config<string>("MEADOW_CLOUD")
                .Prompt("Enables Meadow Cloud support")
                .Default(static () => true);

            MeadowEthnetIncludeInBuild = this.Config<bool>("MEADOW_ETHNET_INCLUDE_IN_BUILD")
                .Prompt("Build Meadow and include Ethernet for compute module")
                .Default(false)
                .Help("This must be used with a 'defconfig' file that includes the correct Ethernet configuration.");

            HcomEsp32Comms = this.Config<bool>("HCOM_ESP32_COMMS")
                .Prompt("Enables HCOM file download to the ESP32")
                .Default(true);

            Esp32CoprocessorConfiguration = this.Add(new Stm32f777zit6MeadowEsp32CoprocessorConfigurationMenu());

            ArchBoardMeadow = this.Config<bool>("ARCH_BOARD_MEADOW")
                .Prompt("Enables Meadow board features")
                .Default(true);

            MeadowAdc = this.Config<bool>("MEADOW_ADC")
                .Prompt("Enables Meadow ADC support");

            MeadowHcom = this.Config<bool>("MEADOW_HCOM")
                .Prompt("Enables Meadow HCOM support")
                .Default(false);

            MeadowTimerSupport = this.Config<bool>("MEADOW_TIMER_SUPPORT")
                .Prompt("Enables Meadow timer support")
                .Default(false);

            MeadowPwrMgmtSupport = this.Config<bool>("MEADOW_PWR_MGMT_SUPPORT")
                .Prompt("Enables Meadow power management support")
                .Default(false);

            BoardDualCdcacm = this.Config<bool>("BOARD_DUAL_CDCACM")
                .Prompt("Enable ttyACM0 and ttyACM1")
                .Help("When this option is enabled the board will register two\nUSB CDC/ACM interfaces.");
            if (Symbols.BoardDualCdcacm.Value)
            {
                Symbols.ArchBoardCommon.Value = true;
            }

            SelectedSelectMainBoardModel = this.Choice<SelectMainBoardModel>(choice =>
            {
                choice.Prompt("Select Main Board Model");
                choice.Default(SelectMainBoardModel.F7microDefault);
                choice.Help("Select the mainboard model");

                choice.Option(SelectMainBoardModel.F7microDefault, "BOARD_MEADOW_F7MICRO_DEFAULT", "Meadow F7 Micro Default")
                    .Help("The default Meadow F7 Micro board with STM32F777,\nESP32 for WiFi/Bluetooth, External Flash and RAM.");
                if (choice.Is(SelectMainBoardModel.F7microDefault))
                {
                    Symbols.ArchBoardCommon.Value = true;
                }

                choice.Option(SelectMainBoardModel.Projectlab, "BOARD_MEADOW_PROJECTLAB", "ProjectLab Mainboard")
                    .Help("ProjectLab is a main board with a Meadow F7Micro\nmodule soldered on it. The projectLab has a lot of\nsensors, RS485, a 3.2\" TFT Display, and Grove, Qwiic\nand mikroBUS connectors for expansion.");
                if (choice.Is(SelectMainBoardModel.Projectlab))
                {
                    Symbols.ArchBoardCommon.Value = true;
                }

                choice.Option(SelectMainBoardModel.F7CoreCompute, "BOARD_MEADOW_F7_CORE_COMPUTE", "F7 Core Compute Mainboard")
                    .Help("The F7 Core Compute is a modular mainboard with basic\nfeatures of F7-Micro, but with SDCard and Dual Ethernet.");
                if (choice.Is(SelectMainBoardModel.F7CoreCompute))
                {
                    Symbols.ArchBoardCommon.Value = true;
                }
            });
        }
    }
}

internal sealed class Stm32f777zit6MeadowEsp32CoprocessorConfigurationMenu : Menu
{

    internal Stm32f777zit6MeadowEsp32CoprocessorConfigurationMenu() : base("ESP32 Coprocessor Configuration")
    {
        this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Boards.Arm.Stm32f7.Stm32f777zit6Meadow.Stm32f777zit6MeadowESP32Menu>();
    }
}
