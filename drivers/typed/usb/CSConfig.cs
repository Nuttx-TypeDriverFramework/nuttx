using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Drivers.Typed.Usb;

internal sealed class UsbMenu : Menu
{
    public Config<bool> OsUsbDev { get; private set; } = null!;
    public Config<int> OsUsbDevMaxFunctions { get; private set; } = null!;
    public Config<int> OsUsbDevMaxWatchers { get; private set; } = null!;
    public Config<int> OsUsbDevMaxSerialLen { get; private set; } = null!;
    public Config<bool> OsUsbSerial { get; private set; } = null!;
    public Config<bool> OsUsbBulk { get; private set; } = null!;
    public Config<bool> OsUsbMsc { get; private set; } = null!;
    public Config<bool> OsUsbNet { get; private set; } = null!;
    public Config<int> OsUsbNetMaxRxDatagrams { get; private set; } = null!;

    internal UsbMenu()
    {
        OsUsbDev = this.Config<bool>("OS_USB_DEV")
            .Default(false);

        if (OsUsbDev.Value)
        {
            OsUsbDevMaxFunctions = this.Config<int>("OS_USB_DEV_MAX_FUNCTIONS")
                .Prompt("Maximum composite USB device functions")
                .Default(8)
                .Range(static () => RuleValue.From("1"), static () => RuleValue.From("16"))
                .Help("Maximum number of USB class functions bound to a single composite USB device controller.");

            OsUsbDevMaxWatchers = this.Config<int>("OS_USB_DEV_MAX_WATCHERS")
                .Prompt("Maximum concurrent USB device event watchers")
                .Default(8)
                .Range(static () => RuleValue.From("1"), static () => RuleValue.From("32"))
                .Help("Maximum number of event listeners or waiters registered concurrently per USB device controller.");

            OsUsbDevMaxSerialLen = this.Config<int>("OS_USB_DEV_MAX_SERIAL_LEN")
                .Prompt("Maximum USB serial number string length (characters)")
                .Default(32)
                .Range(static () => RuleValue.From("8"), static () => RuleValue.From("126"))
                .Help("Maximum ASCII character length for dynamic USB serial number string descriptor overrides.");

            OsUsbSerial = this.Config<bool>("OS_USB_SERIAL")
                .Default(false);

            OsUsbBulk = this.Config<bool>("OS_USB_BULK")
                .Default(false);

            if (Symbols.OsBlock.Value)
            {
                OsUsbMsc = this.Config<bool>("OS_USB_MSC")
                    .Default(false);
            }

            if (Symbols.Net.Value && Symbols.NetEthernet.Value &&
                Symbols.MmIob.Value && Symbols.SchedLpwork.Value)
            {
                OsUsbNet = this.Config<bool>("OS_USB_NET")
                    .Default(false);

                if (OsUsbNet.Value)
                {
                    OsUsbNetMaxRxDatagrams = this.Config<int>("OS_USB_NET_MAX_RX_DATAGRAMS")
                        .Prompt("Maximum RX datagrams per USB NCM NTB")
                        .Default(16)
                        .Range(static () => RuleValue.From("2"), static () => RuleValue.From("64"))
                        .Help("Maximum number of Ethernet datagrams parsed from a single received USB CDC-NCM NTB.");
                }
            }
        }
    }
}
