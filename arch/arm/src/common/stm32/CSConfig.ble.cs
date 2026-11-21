using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Arch.Arm.Src.Common.Stm32;

internal sealed class Stm32BleMenu : Menu
{
    public enum SleepClockAccuracyInMasterMode { Value0, Value1, Value2, Value3, Value4, Value5, Value6, Value7 }
    public enum LowSpeedClockSource { Lse, Hse }
    public enum PowerClass { Value23, Value1 }
    public enum AgcRssiModel { Legacy, Improved }
    public Config<bool> Stm32BleC2host { get; private set; } = null!;
    public Config<int> Stm32BleMaxConn { get; private set; } = null!;
    public Config<int> Stm32BleGattMaxAttrNum { get; private set; } = null!;
    public Config<int> Stm32BleGattMaxSvcNum { get; private set; } = null!;
    public Config<int> Stm32BleGattAttrBufSize { get; private set; } = null!;
    public Config<bool> Stm32BleDle { get; private set; } = null!;
    public Config<int> Stm32BleMaxAttMtu { get; private set; } = null!;
    public Config<int> Stm32BleSlaveSca { get; private set; } = null!;
    public Choice<SleepClockAccuracyInMasterMode> SelectedSleepClockAccuracyInMasterMode { get; private set; } = null!;
    public Config<int> Stm32BleMasterSca { get; private set; } = null!;
    public Choice<LowSpeedClockSource> SelectedLowSpeedClockSource { get; private set; } = null!;
    public Config<int> Stm32BleLsClkSrc { get; private set; } = null!;
    public Config<Hex> Stm32BleMaxConnEvtLength { get; private set; } = null!;
    public Config<Hex> Stm32BleHseStartup { get; private set; } = null!;
    public Config<bool> Stm32BleViterbi { get; private set; } = null!;
    public Config<int> Stm32BleMaxInitorCocNum { get; private set; } = null!;
    public Config<bool> Stm32BleSvcChangedChar { get; private set; } = null!;
    public Config<bool> Stm32BleWritableDeviceName { get; private set; } = null!;
    public Config<bool> Stm32BleChanSelAlg2 { get; private set; } = null!;
    public Choice<PowerClass> SelectedPowerClass { get; private set; } = null!;
    public Config<int> Stm32BleMinTxPower { get; private set; } = null!;
    public Config<int> Stm32BleMaxTxPower { get; private set; } = null!;
    public Choice<AgcRssiModel> SelectedAgcRssiModel { get; private set; } = null!;
    public Config<bool> Stm32BleAdvertising { get; private set; } = null!;
    public Config<bool> Stm32BleScanning { get; private set; } = null!;
    public Config<bool> Stm32BleLe2mPhy { get; private set; } = null!;
    public Config<bool> Stm32BleLeCodedPhy { get; private set; } = null!;
    public Config<bool> Stm32BleFicrStaticAddr { get; private set; } = null!;
    public Config<Hex> Stm32BlePubAddr { get; private set; } = null!;
    public Config<int> Stm32MboxTxCmdQueueLen { get; private set; } = null!;
    public Config<int> Stm32MboxRxEvtQueueLen { get; private set; } = null!;

    internal Stm32BleMenu()
    {
        if (Symbols.Stm32Ble.Value)
        {
            Stm32BleC2host = this.Config<bool>("STM32_BLE_C2HOST")
                .Prompt("Enable CPU2 HOST stack")
                .Default(false)
                .Help("The full stack version of CPU2 firmware allows to enable CPU2 HOST stack and\ncontrol it using vendor ACL protocol. However, it is not expected to enable\nthis option in the current implementation.");

            Stm32BleMaxConn = this.Config<int>("STM32_BLE_MAX_CONN")
                .Prompt("Maximum BLE simultaneous connections")
                .Range(static () => RuleValue.From("1"), static () => RuleValue.From("8"))
                .Default(2);

            Stm32BleGattMaxAttrNum = this.Config<int>("STM32_BLE_GATT_MAX_ATTR_NUM")
                .Prompt("GATT attributes max count")
                .Range(static () => RuleValue.From("9"), static () => RuleValue.From("255"))
                .Default(64);

            Stm32BleGattMaxSvcNum = this.Config<int>("STM32_BLE_GATT_MAX_SVC_NUM")
                .Prompt("GATT services max count")
                .Range(static () => RuleValue.From("2"), static () => RuleValue.From("64"))
                .Default(8);

            Stm32BleGattAttrBufSize = this.Config<int>("STM32_BLE_GATT_ATTR_BUF_SIZE")
                .Prompt("GATT attributes storage buf size")
                .Default(1344)
                .Help("Size of the storage area for attribute values. Hardcoded in CPU2 firmware.");

            Stm32BleDle = this.Config<bool>("STM32_BLE_DLE")
                .Prompt("Support Data Length Extension (DLE)")
                .Default(true);

            Stm32BleMaxAttMtu = this.Config<int>("STM32_BLE_MAX_ATT_MTU")
                .Prompt("Maximum supported attribute MTU")
                .Range(static () => RuleValue.From("23"), static () => RuleValue.From("512"))
                .Default(156);

            Stm32BleSlaveSca = this.Config<int>("STM32_BLE_SLAVE_SCA")
                .Prompt("Sleep clock accuracy in slave mode [PPM]")
                .Default(500)
                .Help("Sleep clock accuracy (ppm value) in slave mode.");

            SelectedSleepClockAccuracyInMasterMode = this.Choice<SleepClockAccuracyInMasterMode>(choice =>
            {
                choice.Prompt("Sleep clock accuracy in master mode");
                choice.Default(SleepClockAccuracyInMasterMode.Value0);
                choice.Help("Sleep clock accuracy in master mode.");

                choice.Option(SleepClockAccuracyInMasterMode.Value0, "STM32_BLE_MASTER_SCA_0", "251-500 ppm");

                choice.Option(SleepClockAccuracyInMasterMode.Value1, "STM32_BLE_MASTER_SCA_1", "151-250 ppm");

                choice.Option(SleepClockAccuracyInMasterMode.Value2, "STM32_BLE_MASTER_SCA_2", "101-150 ppm");

                choice.Option(SleepClockAccuracyInMasterMode.Value3, "STM32_BLE_MASTER_SCA_3", "76-100 ppm");

                choice.Option(SleepClockAccuracyInMasterMode.Value4, "STM32_BLE_MASTER_SCA_4", "51-75 ppm");

                choice.Option(SleepClockAccuracyInMasterMode.Value5, "STM32_BLE_MASTER_SCA_5", "31-50 ppm");

                choice.Option(SleepClockAccuracyInMasterMode.Value6, "STM32_BLE_MASTER_SCA_6", "21-30 ppm");

                choice.Option(SleepClockAccuracyInMasterMode.Value7, "STM32_BLE_MASTER_SCA_7", "0-20 ppm");
            });

            Stm32BleMasterSca = this.Config<int>("STM32_BLE_MASTER_SCA")
                .Default(7, when: () => SelectedSleepClockAccuracyInMasterMode.Is(SleepClockAccuracyInMasterMode.Value7))
                .Default(6, when: () => SelectedSleepClockAccuracyInMasterMode.Is(SleepClockAccuracyInMasterMode.Value6))
                .Default(5, when: () => SelectedSleepClockAccuracyInMasterMode.Is(SleepClockAccuracyInMasterMode.Value5))
                .Default(4, when: () => SelectedSleepClockAccuracyInMasterMode.Is(SleepClockAccuracyInMasterMode.Value4))
                .Default(3, when: () => SelectedSleepClockAccuracyInMasterMode.Is(SleepClockAccuracyInMasterMode.Value3))
                .Default(2, when: () => SelectedSleepClockAccuracyInMasterMode.Is(SleepClockAccuracyInMasterMode.Value2))
                .Default(1, when: () => SelectedSleepClockAccuracyInMasterMode.Is(SleepClockAccuracyInMasterMode.Value1))
                .Default(0);

            SelectedLowSpeedClockSource = this.Choice<LowSpeedClockSource>(choice =>
            {
                choice.Prompt("Low speed clock source");
                choice.Default(LowSpeedClockSource.Lse);
                choice.Help("Low speed 32 kHz clock source.");

                choice.Option(LowSpeedClockSource.Lse, "STM32_BLE_LS_CLK_SRC_LSE", "LSE");

                choice.Option(LowSpeedClockSource.Hse, "STM32_BLE_LS_CLK_SRC_HSE", "HSE");
            });

            Stm32BleLsClkSrc = this.Config<int>("STM32_BLE_LS_CLK_SRC")
                .Default(1, when: static () => Symbols.Stm32BleLsClksrcHse.Raw)
                .Default(0);

            Stm32BleMaxConnEvtLength = this.Config<Hex>("STM32_BLE_MAX_CONN_EVT_LENGTH")
                .Prompt("Max connection event length")
                .Default(static () => RuleValue.From("0xffffffff"))
                .Help("Maximum duration of a slave connection event in units of 625/256us (~2.44us).");

            Stm32BleHseStartup = this.Config<Hex>("STM32_BLE_HSE_STARTUP")
                .Prompt("HSE startup time")
                .Default(static () => RuleValue.From("0x148"))
                .Help("HSE startup time in units of 625/256us (~2.44us).");

            Stm32BleViterbi = this.Config<bool>("STM32_BLE_VITERBI")
                .Prompt("Enable Viterbi algorithm")
                .Default(true)
                .Help("Enable Viterbi algorithm implementation");

            Stm32BleMaxInitorCocNum = this.Config<int>("STM32_BLE_MAX_INITOR_COC_NUM")
                .Prompt("Max number of connection-oriented channels")
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("64"))
                .Default(32)
                .Help("Maximum number of connection-oriented channels in initiator mode.");

            Stm32BleSvcChangedChar = this.Config<bool>("STM32_BLE_SVC_CHANGED_CHAR")
                .Prompt("Enable service changed characteristic")
                .Default(false);

            Stm32BleWritableDeviceName = this.Config<bool>("STM32_BLE_WRITABLE_DEVICE_NAME")
                .Prompt("Writable device name")
                .Default(true);

            Stm32BleChanSelAlg2 = this.Config<bool>("STM32_BLE_CHAN_SEL_ALG2")
                .Prompt("Enable channel selection algorithm 2")
                .Default(false);

            SelectedPowerClass = this.Choice<PowerClass>(choice =>
            {
                choice.Prompt("Power class");
                choice.Default(PowerClass.Value23);

                choice.Option(PowerClass.Value23, "STM32_BLE_POWER_CLASS_2_3", "Power Class 2-3");

                choice.Option(PowerClass.Value1, "STM32_BLE_POWER_CLASS_1", "Power Class 1");
            });

            Stm32BleMinTxPower = this.Config<int>("STM32_BLE_MIN_TX_POWER")
                .Prompt("Minimum transmit power [dBm]")
                .Range(static () => RuleValue.From("-127"), static () => RuleValue.From("20"))
                .Default(0);

            Stm32BleMaxTxPower = this.Config<int>("STM32_BLE_MAX_TX_POWER")
                .Prompt("Maximum transmit power [dBm]")
                .Range(static () => RuleValue.From("-127"), static () => RuleValue.From("20"))
                .Default(0);

            SelectedAgcRssiModel = this.Choice<AgcRssiModel>(choice =>
            {
                choice.Prompt("AGC RSSI model");
                choice.Default(AgcRssiModel.Legacy);

                choice.Option(AgcRssiModel.Legacy, "STM32_BLE_AGC_RSSI_LEGACY", "AGC RSSI Legacy");

                choice.Option(AgcRssiModel.Improved, "STM32_BLE_AGC_RSSI_IMPROVED", "AGC RSSI Improved");
            });

            Stm32BleAdvertising = this.Config<bool>("STM32_BLE_ADVERTISING")
                .Prompt("Support advertising")
                .Default(true);

            Stm32BleScanning = this.Config<bool>("STM32_BLE_SCANNING")
                .Prompt("Support scanning")
                .Default(true);

            Stm32BleLe2mPhy = this.Config<bool>("STM32_BLE_LE_2M_PHY")
                .Prompt("Support LE 2M PHY")
                .Default(true);

            if (Symbols.Stm32Stm32wb15.Value || Symbols.Stm32Stm32wb35.Value || Symbols.Stm32Stm32wb55.Value)
            {
                Stm32BleLeCodedPhy = this.Config<bool>("STM32_BLE_LE_CODED_PHY")
                    .Prompt("Support LE Coded PHY")
                    .Default(static () => Symbols.Stm32Stm32wb15.Value || Symbols.Stm32Stm32wb35.Value || Symbols.Stm32Stm32wb55.Value);
            }

            Stm32BleFicrStaticAddr = this.Config<bool>("STM32_BLE_FICR_STATIC_ADDR")
                .Prompt("Configure factory generated static random address")
                .Default(false);

            Stm32BlePubAddr = this.Config<Hex>("STM32_BLE_PUB_ADDR")
                .Prompt("Configure BT public address")
                .Default(static () => RuleValue.From("0x0000000000"));
        }

        if (Symbols.Stm32Mbox.Value)
        {
            Stm32MboxTxCmdQueueLen = this.Config<int>("STM32_MBOX_TX_CMD_QUEUE_LEN")
                .Prompt("Mailbox TX command queue length")
                .Default(2);

            Stm32MboxRxEvtQueueLen = this.Config<int>("STM32_MBOX_RX_EVT_QUEUE_LEN")
                .Prompt("Mailbox RX event queue length")
                .Default(5);
        }
    }
}
