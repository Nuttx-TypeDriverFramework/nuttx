using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Drivers.Wireless.Bluetooth;

internal sealed class BluetoothMenu : Menu
{
    public enum BluetoothUartHciDevice { UartCc2564, Bcm4343x, UartOther }
    public Config<int> BluetoothDeviceId { get; private set; } = null!;
    public Config<bool> BluetoothUart { get; private set; } = null!;
    public Config<bool> BluetoothUartGeneric { get; private set; } = null!;
    public Config<bool> BluetoothUartShim { get; private set; } = null!;
    public Choice<BluetoothUartHciDevice> SelectedBluetoothUartHciDevice { get; private set; } = null!;
    public Config<bool> BluetoothUartDump { get; private set; } = null!;
    public Config<int> BluetoothUartRxbufsize { get; private set; } = null!;
    public Config<bool> BluetoothBridge { get; private set; } = null!;
    public Config<bool> BluetoothBridgeBtsnoop { get; private set; } = null!;
    public Config<bool> BluetoothNull { get; private set; } = null!;
    public Config<bool> BluetoothRpmsgServer { get; private set; } = null!;
    public Config<bool> BluetoothRpmsg { get; private set; } = null!;
    public Config<bool> BluetoothSlip { get; private set; } = null!;
    public Config<int> BluetoothSlipTxbufsize { get; private set; } = null!;
    public Config<int> BluetoothSlipTxwin { get; private set; } = null!;

    internal BluetoothMenu()
    {
        if (Symbols.DriversBluetooth.Value)
        {
            BluetoothDeviceId = this.Config<int>("BLUETOOTH_DEVICE_ID")
                .Prompt("Bluetooth Device ID, eg: /dev/ttyBT0")
                .Default(0)
                .Help("Bluetooth Device ID.");

            if (Symbols.AllowBsdComponents.Value)
            {
                BluetoothUart = this.Config<bool>("BLUETOOTH_UART")
                    .Prompt("Bluetooth UART driver")
                    .Default(false)
                    .Help("Enable Bluetooth UART driver.");
                if (Symbols.BluetoothUart.Value)
                {
                    Symbols.SchedHpwork.Value = true;
                }
            }

            BluetoothUartGeneric = this.Config<bool>("BLUETOOTH_UART_GENERIC")
                .Default(false);

            BluetoothUartShim = this.Config<bool>("BLUETOOTH_UART_SHIM")
                .Prompt("Bluetooth UART SHIM driver")
                .Default(false);

            if (BluetoothUart.Value)
            {
                SelectedBluetoothUartHciDevice = this.Choice<BluetoothUartHciDevice>(choice =>
                {
                    choice.Prompt("Bluetooth UART HCI device");
                    choice.Default(BluetoothUartHciDevice.UartOther);

                    if (Symbols.Experimental.Value)
                    {
                        choice.Option(BluetoothUartHciDevice.UartCc2564, "BLUETOOTH_UART_CC2564", "TI CC2564");
                    }

                    choice.Option(BluetoothUartHciDevice.Bcm4343x, "BLUETOOTH_BCM4343X", "Broadcom (Cypress) BCM4343X device support")
                        .Help("Enables download support for the bluetooth component of BCM4343X devices.\nNote that firmware needs to be provided for these devices to operate. In\ngeneral this firmware is available in the Cypress WICED SDK.");

                    choice.Option(BluetoothUartHciDevice.UartOther, "BLUETOOTH_UART_OTHER", "Other generic HCI UART device");
                    if (choice.Is(BluetoothUartHciDevice.UartOther))
                    {
                        Symbols.BluetoothUartGeneric.Value = true;
                    }
                });

                if (Symbols.DebugWirelessInfo.Value)
                {
                    BluetoothUartDump = this.Config<bool>("BLUETOOTH_UART_DUMP")
                        .Prompt("Dump HCI UART I/O buffers")
                        .Default(false)
                        .Help("Dump the full content of all outgoing and incoming messages.");
                }

                BluetoothUartRxbufsize = this.Config<int>("BLUETOOTH_UART_RXBUFSIZE")
                    .Prompt("Bluetooth UART RX Buffer size")
                    .Default(2048)
                    .Help("Bluetooth UART RX Buffer size.  Default: 2048");
            }

            BluetoothBridge = this.Config<bool>("BLUETOOTH_BRIDGE")
                .Prompt("Bluetooth BT/BLE Dual Mode Bridge Driver")
                .Default(false)
                .Help("Enable Bluetooth BT/BLE Dual Mode Bridge Driver.");

            if (BluetoothBridge.Value)
            {
                BluetoothBridgeBtsnoop = this.Config<bool>("BLUETOOTH_BRIDGE_BTSNOOP")
                    .Prompt("Bluetooth bridge btsnoop support")
                    .Default(false)
                    .Help("Enable Bluetooth hci btsnoop log");
            }

            BluetoothNull = this.Config<bool>("BLUETOOTH_NULL")
                .Prompt("NULL Bluetooth device")
                .Default(false)
                .Help("A do-nothing Bluetooth device driver to permit some basic testing of\nthe Bluetooth stack on the simulator.  This driver just \"closes the\nloop\" and nothing more:  It is a just a bit-bucket for outgoing\npackets; it generates no incoming packets.");

            if (Symbols.Experimental.Value && Symbols.Rptun.Value)
            {
                BluetoothRpmsgServer = this.Config<bool>("BLUETOOTH_RPMSG_SERVER")
                    .Prompt("RPMSG Bluetooth HCI server support")
                    .Default(false);
            }

            if (Symbols.Experimental.Value && Symbols.Rptun.Value)
            {
                BluetoothRpmsg = this.Config<bool>("BLUETOOTH_RPMSG")
                    .Prompt("RPMSG Bluetooth HCI client support")
                    .Default(false);
            }

            BluetoothSlip = this.Config<bool>("BLUETOOTH_SLIP")
                .Prompt("Bluetooth SLIP support")
                .Default(false);

            if (BluetoothSlip.Value)
            {
                BluetoothSlipTxbufsize = this.Config<int>("BLUETOOTH_SLIP_TXBUFSIZE")
                    .Prompt("BT H5 UART TX Buffer Size")
                    .Default(2048)
                    .Help("H5 UART TX Buffer Size.  Default: 2048");

                BluetoothSlipTxwin = this.Config<int>("BLUETOOTH_SLIP_TXWIN")
                    .Prompt("BT H5 Uart TX Window Size")
                    .Default(4)
                    .Help("H5 UART TX Window Size.  Default: 4");
            }
        }
    }
}
