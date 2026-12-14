using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Drivers.Typed.Usb;

internal sealed class UsbMenu : Menu
{
    public Config<bool> OsUsbDev { get; private set; } = null!;
    public Config<int> OsUsbDevMaxFunctions { get; private set; } = null!;
    public Config<int> OsUsbDevMaxSerialLen { get; private set; } = null!;
    public Config<bool> OsUsbSerial { get; private set; } = null!;
    public Config<bool> OsUsbBulk { get; private set; } = null!;
    public Config<bool> OsUsbMsc { get; private set; } = null!;
    public Config<int> OsUsbMscDefaultSvcPrio { get; private set; } = null!;
    public Config<int> OsUsbMscDefaultSvcStack { get; private set; } = null!;
    public Config<int> OsUsbMscIoTimeoutMs { get; private set; } = null!;
    public Config<int> OsUsbMscOpenHandoffTimeoutMs { get; private set; } = null!;
    public Config<int> OsUsbMscSvcIdleWaitMs { get; private set; } = null!;
    public Config<int> OsUsbMscMediaCloseTimeoutMs { get; private set; } = null!;
    public Config<int> OsUsbMscWriteTailGraceMs { get; private set; } = null!;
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

                if (OsUsbMsc.Value)
                {
                    OsUsbMscDefaultSvcPrio = this.Config<int>("OS_USB_MSC_DEFAULT_SVC_PRIO")
                        .Prompt("Default USB MSC service thread priority")
                        .Default(120)
                        .Range(static () => RuleValue.From("1"), static () => RuleValue.From("255"))
                        .Help("Default scheduling priority for the managed USB Mass Storage service thread when os_usb_msc_service_config.priority is 0.");

                    OsUsbMscDefaultSvcStack = this.Config<int>("OS_USB_MSC_DEFAULT_SVC_STACK")
                        .Prompt("Default USB MSC service thread stack size (bytes)")
                        .Default(4096)
                        .Range(static () => RuleValue.From("1024"), static () => RuleValue.From("16384"))
                        .Help("Default stack size in bytes for the managed USB Mass Storage service thread when os_usb_msc_service_config.stack_bytes is 0.");

                    OsUsbMscIoTimeoutMs = this.Config<int>("OS_USB_MSC_IO_TIMEOUT_MS")
                        .Prompt("USB MSC block and bulk I/O timeout (ms)")
                        .Default(5000)
                        .Range(static () => RuleValue.From("1"), static () => RuleValue.From("60000"))
                        .Help("Timeout in milliseconds applied to USB MSC block media and bulk transfer operations.");

                    OsUsbMscOpenHandoffTimeoutMs = this.Config<int>("OS_USB_MSC_OPEN_HANDOFF_TIMEOUT_MS")
                        .Prompt("USB MSC open idle-CBW handoff timeout (ms)")
                        .Default(50)
                        .Range(static () => RuleValue.From("1"), static () => RuleValue.From("60000"))
                        .Help("Timeout in milliseconds waiting for an idle-responder CBW to finish handing off when opening a USB MSC device handle.");

                    OsUsbMscSvcIdleWaitMs = this.Config<int>("OS_USB_MSC_SVC_IDLE_WAIT_MS")
                        .Prompt("USB MSC service loop idle poll wait (ms)")
                        .Default(50)
                        .Range(static () => RuleValue.From("1"), static () => RuleValue.From("60000"))
                        .Help("Idle wait slice in milliseconds inside the managed USB MSC service thread loop.");

                    OsUsbMscMediaCloseTimeoutMs = this.Config<int>("OS_USB_MSC_MEDIA_CLOSE_TIMEOUT_MS")
                        .Prompt("USB MSC media-lost block close timeout (ms)")
                        .Default(200)
                        .Range(static () => RuleValue.From("1"), static () => RuleValue.From("60000"))
                        .Help("Timeout in milliseconds for closing the backing block handle after asynchronous USB MSC media removal.");

                    OsUsbMscWriteTailGraceMs = this.Config<int>("OS_USB_MSC_WRITE_TAIL_GRACE_MS")
                        .Prompt("USB MSC WRITE(10) short tail drain grace timeout (ms)")
                        .Default(25)
                        .Range(static () => RuleValue.From("1"), static () => RuleValue.From("60000"))
                        .Help("Grace timeout in milliseconds to wait for an in-flight Bulk OUT chunk during WRITE(10) error tail draining before aborting.");
                }
            }

            if (Symbols.Net.Value && Symbols.NetEthernet.Value &&
                !Symbols.NetVlan.Value && Symbols.MmIob.Value && Symbols.SchedHpwork.Value)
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
