using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Drivers.Usbhost;

internal sealed class UsbhostMenu : Menu
{
    public enum CdcAcmProtocol { Compliant, Reduced, Bulkonly }
    public Config<bool> UsbhostHaveAsynch { get; private set; } = null!;
    public Config<bool> Usbhost { get; private set; } = null!;
    public Config<int> UsbhostNprealloc { get; private set; } = null!;
    public Config<bool> UsbhostBulkDisable { get; private set; } = null!;
    public Config<bool> UsbhostIntDisable { get; private set; } = null!;
    public Config<bool> UsbhostIsocDisable { get; private set; } = null!;
    public Config<bool> UsbhostAsynch { get; private set; } = null!;
    public Config<bool> UsbhostConfigurationSelection { get; private set; } = null!;
    public Config<bool> UsbhostWaiter { get; private set; } = null!;
    public Config<int> UsbhostWaiterPrio { get; private set; } = null!;
    public Config<int> UsbhostWaiterStacksize { get; private set; } = null!;
    public Config<bool> UsbhostHub { get; private set; } = null!;
    public Config<int> UsbhostHubPollmsec { get; private set; } = null!;
    public Config<bool> UsbhostComposite { get; private set; } = null!;
    public Config<bool> UsbhostCompositeStrict { get; private set; } = null!;
    public Config<bool> UsbhostMsc { get; private set; } = null!;
    public Config<bool> UsbhostMscNotifier { get; private set; } = null!;
    public Config<bool> UsbhostCdcacm { get; private set; } = null!;
    public Choice<CdcAcmProtocol> SelectedCdcAcmProtocol { get; private set; } = null!;
    public Config<int> UsbhostCdcacmNtdelay { get; private set; } = null!;
    public Config<int> UsbhostCdcacmRxdelay { get; private set; } = null!;
    public Config<int> UsbhostCdcacmTxdelay { get; private set; } = null!;
    public Config<int> UsbhostCdcacmNprealloc { get; private set; } = null!;
    public Config<int> UsbhostCdcacmBaud { get; private set; } = null!;
    public Config<int> UsbhostCdcacmParity { get; private set; } = null!;
    public Config<int> UsbhostCdcacmBits { get; private set; } = null!;
    public Config<int> UsbhostCdcacm2stop { get; private set; } = null!;
    public Config<int> UsbhostCdcacmRxbufsize { get; private set; } = null!;
    public Config<int> UsbhostCdcacmTxbufsize { get; private set; } = null!;
    public Config<bool> UsbhostCdcecm { get; private set; } = null!;
    public Config<bool> UsbhostCdcecmPacketPrint { get; private set; } = null!;
    public Config<bool> UsbhostCdcmbim { get; private set; } = null!;
    public Config<bool> UsbhostHid { get; private set; } = null!;
    public Config<bool> UsbhostHidkbd { get; private set; } = null!;
    public Config<int> HidkbdPollusec { get; private set; } = null!;
    public Config<int> HidkbdDefprio { get; private set; } = null!;
    public Config<int> HidkbdStacksize { get; private set; } = null!;
    public Config<int> HidkbdBufsize { get; private set; } = null!;
    public Config<int> HidkbdNpollwaiters { get; private set; } = null!;
    public Config<bool> HidkbdRawscancodes { get; private set; } = null!;
    public Config<bool> HidkbdEncoded { get; private set; } = null!;
    public Config<bool> HidkbdAllscancodes { get; private set; } = null!;
    public Config<bool> HidkbdNodebounce { get; private set; } = null!;
    public Config<bool> HidkbdNogetreport { get; private set; } = null!;
    public Config<bool> UsbhostHidmouse { get; private set; } = null!;
    public Config<bool> HidmouseTscif { get; private set; } = null!;
    public Config<int> HidmouseDefprio { get; private set; } = null!;
    public Config<int> HidmouseStacksize { get; private set; } = null!;
    public Config<int> HidmouseBufsize { get; private set; } = null!;
    public Config<int> HidmouseNpollwaiters { get; private set; } = null!;
    public Config<bool> HidmouseSwapxy { get; private set; } = null!;
    public Config<int> HidmouseXmax { get; private set; } = null!;
    public Config<int> HidmouseYmax { get; private set; } = null!;
    public Config<Hex> HidmouseXscale { get; private set; } = null!;
    public Config<Hex> HidmouseYscale { get; private set; } = null!;
    public Config<int> HidmouseXthresh { get; private set; } = null!;
    public Config<int> HidmouseThreshy { get; private set; } = null!;
    public Config<int> HidmouseWmax { get; private set; } = null!;
    public Config<Hex> HidmouseWscale { get; private set; } = null!;
    public Config<int> HidmouseWthresh { get; private set; } = null!;
    public Config<bool> UsbhostXboxcontroller { get; private set; } = null!;
    public Config<int> XboxcontrollerDefprio { get; private set; } = null!;
    public Config<int> XboxcontrollerStacksize { get; private set; } = null!;
    public Config<int> XboxcontrollerNpollwaiters { get; private set; } = null!;
    public Config<bool> UsbhostMax3421e { get; private set; } = null!;
    public Config<int> Max3421eDescsize { get; private set; } = null!;
    public Config<bool> Max3421eUsbhostRegdebug { get; private set; } = null!;
    public Config<bool> Max3421eUsbhostPktdump { get; private set; } = null!;
    public Config<bool> UsbhostTrace { get; private set; } = null!;
    public Config<int> UsbhostTraceNrecords { get; private set; } = null!;
    public Config<bool> UsbhostTraceVerbose { get; private set; } = null!;
    public Config<bool> UsbhostFt232r { get; private set; } = null!;
    public Config<int> UsbhostFt232rRxdelay { get; private set; } = null!;
    public Config<int> UsbhostFt232rTxdelay { get; private set; } = null!;
    public Config<int> UsbhostFt232rNprealloc { get; private set; } = null!;
    public Config<int> UsbhostFt232rBaud { get; private set; } = null!;
    public Config<int> UsbhostFt232rParity { get; private set; } = null!;
    public Config<int> UsbhostFt232rBits { get; private set; } = null!;
    public Config<bool> UsbhostFt232r2stop { get; private set; } = null!;
    public Config<bool> UsbhostFt232rHwflowctrl { get; private set; } = null!;
    public Config<int> UsbhostFt232rRxbufsize { get; private set; } = null!;
    public Config<int> UsbhostFt232rTxbufsize { get; private set; } = null!;
    public Config<int> UsbhostFt232rLatency { get; private set; } = null!;
    public Config<bool> UsbhostBthci { get; private set; } = null!;
    public Config<bool> UsbhostXhciPci { get; private set; } = null!;
    public Config<int> UsbhostXhciMaxDevs { get; private set; } = null!;

    internal UsbhostMenu()
    {
        UsbhostHaveAsynch = this.Config<bool>("USBHOST_HAVE_ASYNCH")
            .Default(false);

        Usbhost = this.Config<bool>("USBHOST", isMenu: true)
            .Prompt("USB Host Driver Support")
            .Default(false)
            .Help("USB host drivers.  See also include/nuttx/usb/usbhost.h");

        if (Usbhost.Value)
        {
            UsbhostNprealloc = this.Config<int>("USBHOST_NPREALLOC")
                .Prompt("Number of pre-allocated class instances")
                .Default(4)
                .Help("Number of pre-allocated class instances");

            UsbhostBulkDisable = this.Config<bool>("USBHOST_BULK_DISABLE")
                .Prompt("Disable bulk endpoint support")
                .Default(false)
                .Help("On some architectures, selecting this setting will reduce driver size\nby disabling bulk endpoint support");

            UsbhostIntDisable = this.Config<bool>("USBHOST_INT_DISABLE")
                .Prompt("Disable interrupt endpoint support")
                .Default(false)
                .Help("On some architectures, selecting this setting will reduce driver size\nby disabling interrupt endpoint support");

            UsbhostIsocDisable = this.Config<bool>("USBHOST_ISOC_DISABLE")
                .Prompt("Disable isochronous endpoint support")
                .Default(false)
                .Help("On some architectures, selecting this setting will reduce driver size\nby disabling isochronous endpoint support");

            if (UsbhostHaveAsynch.Value)
            {
                UsbhostAsynch = this.Config<bool>("USBHOST_ASYNCH")
                    .Prompt("Asynchronous transfer support")
                    .Default(false)
                    .Help("Select if the host controller driver needs to support asynchronous\nI/O transfer.  This may be required, for example, to receive\ninfrequent, asynchronous input from an interrupt pipe.");
            }

            UsbhostConfigurationSelection = this.Config<bool>("USBHOST_CONFIGURATION_SELECTION")
                .Prompt("Per device configuration selection")
                .Default(false)
                .Help("Some devices have multiple USB configuration. By default the enumeration\nselects the first configuration which may not be the desired configuration.\nThis features enables a board specific callback where it may choose which\nconfiguration to apply based on the USB device descriptor. The callback may\nchoose by VID/PID or any other info it can acquire from a USB descriptor.\nBoard file must supply board_usbhost_select_configuration().");

            UsbhostWaiter = this.Config<bool>("USBHOST_WAITER")
                .Prompt("USB Host Waiter Support")
                .Default(false)
                .Help("Select this option to build in support for common USB host waiter.");

            if (UsbhostWaiter.Value)
            {
                UsbhostWaiterPrio = this.Config<int>("USBHOST_WAITER_PRIO")
                    .Prompt("USB Host Waiter Thread Priority")
                    .Default(100)
                    .Help("USB Host Waiter thread priority.");

                UsbhostWaiterStacksize = this.Config<int>("USBHOST_WAITER_STACKSIZE")
                    .Prompt("USB Host Waiter Thread Stack Size")
                    .Default(static () => Symbols.DefaultTaskStacksize.Raw)
                    .Help("USB Host Waiter thread stack size");
            }

            if (UsbhostHaveAsynch.Value && !UsbhostIntDisable.Value)
            {
                UsbhostHub = this.Config<bool>("USBHOST_HUB")
                    .Prompt("USB Hub Support")
                    .Default(false)
                    .Help("Select this option to build in support for USB hubs.");
                if (Symbols.UsbhostHub.Value)
                {
                    Symbols.UsbhostAsynch.Value = true;
                }
            }

            if (UsbhostHub.Value)
            {
                UsbhostHubPollmsec = this.Config<int>("USBHOST_HUB_POLLMSEC")
                    .Prompt("USB Hub Polling Interval (MSec)")
                    .Default(400)
                    .Help("On higher end host controllers (OHCI and EHCI), the asynchronous,\ninterrupt IN transfers will pend until data is available from the\nhub.  On lower end host controllers (like STM32 and EFM32), the\ntransfer will fail immediately when the device NAKs the first\nattempted interrupt IN transfer (with result == EGAIN) and the hub\nclass driver will fall back to polling the hub.\n\nFor the case of the higher end controllers, this polling interval\nis not critical since it would really only be used in the event of\nfailures to communicate with the hub.\n\nBut for the lower end host controllers, the asynchronous transfers\nare ineffective and this polling interval becomes a critical\nparameter that must be tuned to tradeoff CPU usage with\nresponsiveness to hub-related events (It would, I suppose, be more\nefficient to use synchronous transfers with these lower end host\ncontrollers).");
            }

            UsbhostComposite = this.Config<bool>("USBHOST_COMPOSITE")
                .Prompt("Composite device support")
                .Default(false)
                .Help("Build in USB host support for connected composite devices");

            if (UsbhostComposite.Value)
            {
                UsbhostCompositeStrict = this.Config<bool>("USBHOST_COMPOSITE_STRICT")
                    .Prompt("Strict composite membership")
                    .Default(false)
                    .Help("If selected, then the composite device will not be enumerated unless\nevery member class in the composite is supported.  If not selected\nthen, for example, you could use the CDC/ACM interface of the device\nwith no support for the other interfaces.");
            }

            if (!Symbols.BulkDisable.Raw)
            {
                UsbhostMsc = this.Config<bool>("USBHOST_MSC")
                    .Prompt("Mass Storage Class Support")
                    .Default(false)
                    .Help("Enable support for the mass storage class driver.");
            }

            if (UsbhostMsc.Value)
            {
                UsbhostMscNotifier = this.Config<bool>("USBHOST_MSC_NOTIFIER")
                    .Prompt("Support USB Mass Storage notifications")
                    .Default(false)
                    .Help("Enable building of USB MSC notifier logic that will execute a worker\nfunction on the low priority work queue when a mass storage device is\nconnected or disconnected.");
                if (Symbols.UsbhostMscNotifier.Value)
                {
                    Symbols.WqueueNotifier.Value = true;
                }
            }

            if (UsbhostHaveAsynch.Value && !UsbhostBulkDisable.Value && !UsbhostIntDisable.Value)
            {
                UsbhostCdcacm = this.Config<bool>("USBHOST_CDCACM")
                    .Prompt("CDC/ACM support")
                    .Default(false)
                    .Help("Select this option to build in host support for CDC/ACM serial\ndevices.");
                if (Symbols.UsbhostCdcacm.Value)
                {
                    Symbols.UsbhostAsynch.Value = true;
                    Symbols.SerialRemovable.Value = true;
                }
            }

            if (UsbhostCdcacm.Value)
            {
                SelectedCdcAcmProtocol = this.Choice<CdcAcmProtocol>(choice =>
                {
                    choice.Prompt("CDC/ACM Protocol");
                    choice.Default(CdcAcmProtocol.Compliant, when: () => Symbols.SerialOflowcontrol.Value && !UsbhostIntDisable.Value);
                    choice.Default(CdcAcmProtocol.Reduced, when: () => !Symbols.SerialOflowcontrol.Value || UsbhostIntDisable.Value);

                    if (Symbols.SerialOflowcontrol.Value && !UsbhostIntDisable.Value)
                    {
                        choice.Option(CdcAcmProtocol.Compliant, "USBHOST_CDCACM_COMPLIANT", "CDC/ACM compliant")
                            .Help("The device needs to implement the Abstract Control Model (ACM)\nsubclass defined in the USB Communication Device Class (CDC)\nspecification. This protocol requires two USB interfaces, a data\ninterface which consists of two endpoints (bulk in + bulk out) and a\ncontrol interface which consists of one interrupt in endpoint.\nFurthermore, on EP0 the device must implement the class-specific\nrequests defined by the CDC specification. Because this USB protocol\nis compliant to the CDC/ACM standard on some other operating systems\n(e.g. Linux, MacOS) the device can work with in-box drivers.");
                    }

                    choice.Option(CdcAcmProtocol.Reduced, "USBHOST_CDCACM_REDUCED", "CDC/ACM reduced")
                        .Help("This mode uses the CDC data interface (bulk in + bulk out endpoint)\nonly. No control interface (interrupt in endpoint) is required. The\ndevice needs to implement the CDC class-specific requests, so that\nis still possible to support baud rate settings and serial control/\nstatus lines. This mode is useful if the number of available\nendpoints is limited by hardware restrictions.\n\nIf the CDC/ACM compliant protocol is selected, then the reduced\nprotocol is supported for devices that provide not interrupt IN\nendpoint.  This option is then most useful for testing purposes or\nif there are insufficient resources to support the compliant\nprotocol.  The interrupt IN control interface will not be used even\nif it is available in this case.");

                    choice.Option(CdcAcmProtocol.Bulkonly, "USBHOST_CDCACM_BULKONLY", "Bulk only protocol")
                        .Help("The device implements only the data interface (bulk in + bulk out\nendpoint). The device does not provide an additional control\ninterface and does not need to implement any class-specific requests\non EP0. Because bulk transfer mode provides flow control, there is\nno need to support serial control/status lines. The advantage of\nthe bulk-only protocol is that the implementation efforts on the\ndevice side are reduced to a minimum.\n\nBy default, both the CDC/ACM compliant protocol and the reduced\nprotocol are supported.  This option is then most useful for testing\npurposes.  The interrupt IN control interface will not be used even\nif it is available; nor will EP0 class requests.");
                });

                if (SelectedCdcAcmProtocol.Is(CdcAcmProtocol.Compliant))
                {
                    UsbhostCdcacmNtdelay = this.Config<int>("USBHOST_CDCACM_NTDELAY")
                        .Prompt("CDC/ACM notification polling interval (MSec)")
                        .Default(400)
                        .Help("On higher end host controllers (OHCI and EHCI), the asynchronous,\ninterrupt IN transfers will pend until data is available from the\nhub.  On lower end host controllers (like STM32 and EFM32), the\ntransfer will fail immediately when the device NAKs the first\nattempted interrupt IN transfer (with result == EGAIN) and the hub\nclass driver will fall back to polling the hub.\n\nFor the case of the higher end controllers, this polling interval\nis not critical since it would really only be used in the event of\nfailures to communicate with the hub.\n\nBut for the lower end host controllers, the asynchronous transfers\nare ineffective and this polling interval becomes a critical\nparameter that must be tuned to tradeoff CPU usage with\nresponsiveness to hub-related events (It would, I suppose, be more\nefficient to use synchronous transfers with these lower end host\ncontrollers).");
                }

                UsbhostCdcacmRxdelay = this.Config<int>("USBHOST_CDCACM_RXDELAY")
                    .Prompt("RX poll delay (MSec)")
                    .Default(200)
                    .Help("When the CDC/ACM device is inactive, the host must poll it at this\nrate in order to discover if it has serial data to send to us.");

                UsbhostCdcacmTxdelay = this.Config<int>("USBHOST_CDCACM_TXDELAY")
                    .Prompt("TX poll delay (MSec)")
                    .Default(200)
                    .Help("When the appellation is inactive, the host must poll it at this\nrate in order to discover if it has serial data to send to the\ndevice.");

                UsbhostCdcacmNprealloc = this.Config<int>("USBHOST_CDCACM_NPREALLOC")
                    .Prompt("Preallocated state")
                    .Default(0)
                    .Help("If this setting is zero, the CDC/ACM class driver will allocate\nmemory as needed for CDC/ACM device state.  If this value is non-\nzero, then it provides a number of preallocated CDC/ACM state\nstructures.  This increases the static size of the code image, but\neliminates all, direct, run-time allocations by the driver.");

                UsbhostCdcacmBaud = this.Config<int>("USBHOST_CDCACM_BAUD")
                    .Prompt("Initialize CDC/ACM BAUD")
                    .Default(115200);

                UsbhostCdcacmParity = this.Config<int>("USBHOST_CDCACM_PARITY")
                    .Prompt("Initialize CDC/ACM parity")
                    .Default(0)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("2"))
                    .Help("Initialize CDC/ACM parity.  0=None, 1=Odd, 2=Even.  Default: None");

                UsbhostCdcacmBits = this.Config<int>("USBHOST_CDCACM_BITS")
                    .Prompt("Initialize CDC/ACM number of bits")
                    .Default(8)
                    .Help("Initialize CDC/ACM number of bits.  Default: 8");

                UsbhostCdcacm2stop = this.Config<int>("USBHOST_CDCACM_2STOP")
                    .Prompt("Initialize CDC/ACM two stop bits")
                    .Default(0)
                    .Help("0=1 stop bit, 1=Two stop bits.  Default: 1 stop bit");

                UsbhostCdcacmRxbufsize = this.Config<int>("USBHOST_CDCACM_RXBUFSIZE")
                    .Prompt("Serial RX buffer size")
                    .Default(128)
                    .Help("This is the size of the serial buffer that will be used to hold\nreceived data.");

                UsbhostCdcacmTxbufsize = this.Config<int>("USBHOST_CDCACM_TXBUFSIZE")
                    .Prompt("Serial TX buffer size")
                    .Default(128)
                    .Help("This is the size of the serial buffer that will be used to hold\ndata waiting for transmission.");
            }

            if (UsbhostHaveAsynch.Value && !UsbhostBulkDisable.Value && !UsbhostIntDisable.Value)
            {
                UsbhostCdcecm = this.Config<bool>("USBHOST_CDCECM")
                    .Prompt("CDC/ECM support")
                    .Default(false)
                    .Help("Select this option to build in host support for CDC/ECM serial\ndevices.");
                if (Symbols.UsbhostCdcecm.Value)
                {
                    Symbols.UsbhostAsynch.Value = true;
                    Symbols.NetEthernet.Value = true;
                }
            }

            if (Symbols.DebugUsbInfo.Value)
            {
                UsbhostCdcecmPacketPrint = this.Config<bool>("USBHOST_CDCECM_PACKET_PRINT")
                    .Prompt("Print raw CDC/ECM packets")
                    .Default(false)
                    .Help("Print all raw RX and TX packets send and received in the CDC/ECM driver.\nThis can be useful for analysing with programs such as wireshark.");
            }

            if (UsbhostHaveAsynch.Value && !UsbhostBulkDisable.Value && !UsbhostIntDisable.Value && Symbols.Experimental.Value)
            {
                UsbhostCdcmbim = this.Config<bool>("USBHOST_CDCMBIM")
                    .Prompt("CDC/MBIM support")
                    .Default(false)
                    .Help("Select this option to build in host support for CDC/MBIM network\ndevices.");
                if (Symbols.UsbhostCdcmbim.Value)
                {
                    Symbols.UsbhostAsynch.Value = true;
                    Symbols.NetMbim.Value = true;
                }
            }

            if (Symbols.AllowBsdComponents.Value)
            {
                UsbhostHid = this.Config<bool>("USBHOST_HID", isMenu: true)
                    .Prompt("USB Host HID Driver Support")
                    .Default(false)
                    .Help("USB host HID drivers.  See also include/nuttx/usb/usbhost.h");
            }

            if (!Symbols.IntDisable.Raw)
            {
                UsbhostHidkbd = this.Config<bool>("USBHOST_HIDKBD")
                    .Prompt("HID Keyboard Class Support")
                    .Default(false)
                    .Help("Enable support for the keyboard class driver.");
            }

            if (UsbhostHidkbd.Value)
            {
                HidkbdPollusec = this.Config<int>("HIDKBD_POLLUSEC")
                    .Prompt("Keyboard Poll Rate (MSEC)")
                    .Default(40000)
                    .Help("Device poll rate in microseconds. Default: 40,000 microseconds.");

                HidkbdDefprio = this.Config<int>("HIDKBD_DEFPRIO")
                    .Prompt("Polling Thread Priority")
                    .Default(50)
                    .Help("Priority of the polling thread.  Default: 50.");

                HidkbdStacksize = this.Config<int>("HIDKBD_STACKSIZE")
                    .Prompt("Polling thread stack size")
                    .Default(1024)
                    .Help("Stack size for polling thread.  Default: 1024");

                HidkbdBufsize = this.Config<int>("HIDKBD_BUFSIZE")
                    .Prompt("Scancode Buffer Size")
                    .Default(64)
                    .Help("Scancode buffer size.  Default: 64.");

                HidkbdNpollwaiters = this.Config<int>("HIDKBD_NPOLLWAITERS")
                    .Prompt("Max Number of Waiters for Poll Event")
                    .Default(2)
                    .Help("If the poll() method is enabled, this defines the maximum number\nof threads that can be waiting for keyboard events.  Default: 2.");

                HidkbdRawscancodes = this.Config<bool>("HIDKBD_RAWSCANCODES")
                    .Prompt("Use Raw Scan Codes")
                    .Default(false)
                    .Help("If set to y no conversions will be made on the raw keyboard scan\ncodes.  This option is useful during testing. Default: ASCII conversion.");

                if (!HidkbdRawscancodes.Value && Symbols.LibcKbdcodec.Value)
                {
                    HidkbdEncoded = this.Config<bool>("HIDKBD_ENCODED")
                        .Prompt("Encode Special Keys")
                        .Default(false)
                        .Help("Encode special key press events in the user buffer.  In this case,\nthe user end must decode the encoded special key values using the\ninterfaces defined in include/nuttx/input/kbd_codec.h.  These\nspecial keys include such things as up/down arrows, home and end\nkeys, etc.  If this not defined, only 7-bit print-able and control\nASCII characters will be provided to the user.");
                }

                HidkbdAllscancodes = this.Config<bool>("HIDKBD_ALLSCANCODES")
                    .Prompt("Use All Scancodes")
                    .Default(false)
                    .Help("If set to y all 231 possible scancodes will be converted to\nsomething.  Default:  104 key US keyboard.");

                HidkbdNodebounce = this.Config<bool>("HIDKBD_NODEBOUNCE")
                    .Prompt("Disable Debounce")
                    .Default(false)
                    .Help("If set to y normal debouncing is disabled.  Default:\nDebounce enabled (No repeat keys).");

                HidkbdNogetreport = this.Config<bool>("HIDKBD_NOGETREPORT")
                    .Prompt("Use Interrupt pipe to get keys")
                    .Default(false)
                    .Help("Use the INTERRUPT IN pipe to get keyboard input reports.");
            }

            if (!Symbols.IntDisable.Raw)
            {
                UsbhostHidmouse = this.Config<bool>("USBHOST_HIDMOUSE")
                    .Prompt("HID Mouse Class Support")
                    .Default(false)
                    .Help("Enable support for the mouse class driver.\n\nNOTE:  This driver checks out on a Labtec and an AOpen mouse, but\ndoes not work correctly on a Microsoft mouse.  A little more work\nwould be needed to support the Microsoft mouse.");
                if (Symbols.UsbhostHidmouse.Value)
                {
                    Symbols.Input.Value = true;
                    Symbols.InputMouse.Value = true;
                }
            }

            if (UsbhostHidmouse.Value)
            {
                HidmouseTscif = this.Config<bool>("HIDMOUSE_TSCIF")
                    .Prompt("Touchscreen Emulation")
                    .Default(false)
                    .Help("Normally, the HID mouse driver uses the mouse report structure\ndefined in include/nuttx/input/mouse.h.  The mouse driver can,\nhowever, be configured to use the touchscreen interface defined in\ninclude/nuttx/input/touchcreen.h.  If the touch screen interface is\nused, only support for the left button will be provided.\n\nNOTE:  Unlike touchscreen drivers, mouse drivers will report\nposition data even when the \"pen is up\", i.e., when no buttons are\npressed.  This behavior is necessary to provide the positional data\nwould would be needed to drive a cursor.  Without a cursor of some\nkind, the mouse is not very useful.  So this option may not be useful.");

                HidmouseDefprio = this.Config<int>("HIDMOUSE_DEFPRIO")
                    .Prompt("Polling Thread Priority")
                    .Default(50)
                    .Help("Priority of the polling thread.  Default: 50.");

                HidmouseStacksize = this.Config<int>("HIDMOUSE_STACKSIZE")
                    .Prompt("Polling thread stack size")
                    .Default(1024)
                    .Help("Stack size for polling thread.  Default: 1024");

                HidmouseBufsize = this.Config<int>("HIDMOUSE_BUFSIZE")
                    .Prompt("Scancode Buffer Size")
                    .Default(64)
                    .Help("Scancode buffer size.  Default: 64.");

                HidmouseNpollwaiters = this.Config<int>("HIDMOUSE_NPOLLWAITERS")
                    .Prompt("Max Number of Waiters for Poll Event")
                    .Default(2)
                    .Help("If the poll() method is enabled, this defines the maximum number\nof threads that can be waiting for mouse events.  Default: 2.");

                HidmouseSwapxy = this.Config<bool>("HIDMOUSE_SWAPXY")
                    .Prompt("Swap X/Y")
                    .Default(false)
                    .Help("Reverse the meaning of X and Y to handle different display orientations.\nNOTE:  All of the following settings apply AFTER X and Y have been swapped.");

                HidmouseXmax = this.Config<int>("HIDMOUSE_XMAX")
                    .Prompt("Maximum X position")
                    .Default(320)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("32767"))
                    .Help("This is the maximum value of the X position that will be reported.\nDefault: 320");

                HidmouseYmax = this.Config<int>("HIDMOUSE_YMAX")
                    .Prompt("Maximum Y position")
                    .Default(240)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("32767"))
                    .Help("This is the maximum value of the Y position that will be reported.\nDefault: 240");

                HidmouseXscale = this.Config<Hex>("HIDMOUSE_XSCALE")
                    .Prompt("X scaling factor")
                    .Default(static () => RuleValue.From("0x00010000"))
                    .Help("Mouse positions are accumulated from X/Y displacements reported by\nthe mouse device. This setting provides a scaling value for the X\ndisplacement.  This is a fixed precision floating point number with\n16 bits of fraction.  So a value of 0x00010000 is 1.0, 0x00018000\nis 1.5, 0x00024000 is 2.25, etc.\n\nNOTE that a negative value of HIDMOUSE_XSCALE such as 0xffff0000\n(-1.0) can be used to change the direction of movement.\n\nDefault: 0x00010000 (1.0)");

                HidmouseYscale = this.Config<Hex>("HIDMOUSE_YSCALE")
                    .Prompt("Y scaling factor")
                    .Default(static () => RuleValue.From("0x00010000"))
                    .Help("Mouse positions are accumulated from X/Y displacements reported by\nthe mouse device. This setting provides a scaling value for the Y\ndisplacement.  This is a fixed precision floating point number with\n16 bits of fraction.  So a value of 0x00010000 is 1.0, 0x00018000\nis 1.5, 0x00024000 is 2.25, etc.\n\nNOTE that a negative value of HIDMOUSE_YSCALE such as 0xffff0000\n(-1.0) can be used to change the direction of movement.\n\nDefault: 0x00010000 (1.0)");

                HidmouseXthresh = this.Config<int>("HIDMOUSE_XTHRESH")
                    .Prompt("X threshold")
                    .Default(12)
                    .Help("New mouse positions will only be reported when the X or Y data changes by these\nthresholds. This tradeoff reduces data rate for some loss in dragging accuracy.\nBoth X and Y axis thresholding can be disabled by setting this value to zero.\n\nDefault: 12");

                HidmouseThreshy = this.Config<int>("HIDMOUSE_THRESHY")
                    .Prompt("Y threshold")
                    .Default(12)
                    .Help("New touch positions will only be reported when the X or Y data changes by these\nthresholds. This tradeoff reduces data rate for some loss in dragging accuracy.\nBoth X and Y axis thresholding can be disabled by setting this value to zero.\n\nDefault: 12");

                if (Symbols.InputMouseWheel.Value)
                {
                    HidmouseWmax = this.Config<int>("HIDMOUSE_WMAX")
                        .Prompt("Maximum wheel position")
                        .Default(320)
                        .Range(static () => RuleValue.From("0"), static () => RuleValue.From("32767"))
                        .Help("This is the maximum value of the wheel position that will be\nreported. Default: 320");

                    HidmouseWscale = this.Config<Hex>("HIDMOUSE_WSCALE")
                        .Prompt("Wheel scaling factor")
                        .Default(static () => RuleValue.From("0x00010000"))
                        .Help("Mouse wheel position are accumulated from wheel displacements\nreported by the mouse device. This setting provides a scaling\nvalue for the wheel displacement.  This is a fixed precision\nfloating point number with 16 bits of fraction.  So a value of\n0x00010000 is 1.0, 0x00018000 is 1.5, 0x00024000 is 2.25, etc.\n\nNOTE that a negative value of HIDMOUSE_XSCALE such as 0xffff0000\n(-1.0) can be used to change the direction of wheel output.\n\nDefault: 0x00010000 (1.0)");

                    HidmouseWthresh = this.Config<int>("HIDMOUSE_WTHRESH")
                        .Prompt("Wheel threshold")
                        .Default(1)
                        .Help("New wheel positions will only be reported when the wheel position\nchanges by these thresholds. This tradeoff reduces data rate for some\nloss in wheel responsiveness.\n\nDefault: 1");
                }
            }

            if (!Symbols.IntDisable.Raw)
            {
                UsbhostXboxcontroller = this.Config<bool>("USBHOST_XBOXCONTROLLER")
                    .Prompt("Xbox Controller Support")
                    .Default(false)
                    .Help("Enable support for the Xbox Controller driver.");
                if (Symbols.UsbhostXboxcontroller.Value)
                {
                    Symbols.Input.Value = true;
                }
            }

            if (UsbhostXboxcontroller.Value)
            {
                XboxcontrollerDefprio = this.Config<int>("XBOXCONTROLLER_DEFPRIO")
                    .Prompt("Polling Thread Priority")
                    .Default(50)
                    .Help("Priority of the polling thread.  Default: 50.");

                XboxcontrollerStacksize = this.Config<int>("XBOXCONTROLLER_STACKSIZE")
                    .Prompt("Polling thread stack size")
                    .Default(1024)
                    .Help("Stack size for polling thread.  Default: 1024");

                XboxcontrollerNpollwaiters = this.Config<int>("XBOXCONTROLLER_NPOLLWAITERS")
                    .Prompt("Max Number of Waiters for Poll Event")
                    .Default(2)
                    .Help("If the poll() method is enabled, this defines the maximum number\nof threads that can be waiting for mouse events.  Default: 2.");
            }

            if (Symbols.Experimental.Value)
            {
                UsbhostMax3421e = this.Config<bool>("USBHOST_MAX3421E")
                    .Prompt("Maxim MAX3421E FS host controller")
                    .Default(false)
                    .Help("Enable support for the Maxim MAX3421E FS host controller");
                if (Symbols.UsbhostMax3421e.Value)
                {
                    Symbols.Spi.Value = true;
                    Symbols.SchedLpwork.Value = true;
                }
            }

            if (UsbhostMax3421e.Value)
            {
                Max3421eDescsize = this.Config<int>("MAX3421E_DESCSIZE")
                    .Prompt("Max descriptor size")
                    .Default(128)
                    .Help("Maximum size of a descriptor.  Default: 128");

                if (Symbols.DebugUsbInfo.Value)
                {
                    Max3421eUsbhostRegdebug = this.Config<bool>("MAX3421E_USBHOST_REGDEBUG")
                        .Prompt("MAX3421 register debug")
                        .Default(false)
                        .Help("Enable very low-level register access debug.  Depends on\nCONFIG_DEBUG_USB_INFO.");
                }

                if (Symbols.DebugUsbInfo.Value)
                {
                    Max3421eUsbhostPktdump = this.Config<bool>("MAX3421E_USBHOST_PKTDUMP")
                        .Prompt("MAX3421 packet dump")
                        .Default(false)
                        .Help("Dump all incoming and outgoing USB packets. Depends on\nCONFIG_DEBUG_USB_INFO.");
                }
            }

            UsbhostTrace = this.Config<bool>("USBHOST_TRACE")
                .Prompt("Enable USB HCD tracing for debug")
                .Default(false)
                .Help("Enables USB tracing for debug.  Only supported for the HCD and,\nfurther, no supported by all HCD implementations.");
            if (Symbols.UsbhostTrace.Value)
            {
                Symbols.HaveUsbtrace.Value = true;
            }

            if (UsbhostTrace.Value)
            {
                UsbhostTraceNrecords = this.Config<int>("USBHOST_TRACE_NRECORDS")
                    .Prompt("Number of trace entries to remember")
                    .Default(128)
                    .Help("Number of trace entries to remember.");

                UsbhostTraceVerbose = this.Config<bool>("USBHOST_TRACE_VERBOSE")
                    .Prompt("Enable verbose debug trace")
                    .Default(false)
                    .Help("Enable verbose trace output if supported by the platform.  The\nintent is that if USBHOST_TRACE_VERBOSE is not defined, then only\nerrors, warnings, and critical messages would be logged.  If\nUSBHOST_TRACE_VERBOSE is defined, then general informative trace\ninformation would also be included.");
            }

            if (!UsbhostBulkDisable.Value && !UsbhostIntDisable.Value)
            {
                UsbhostFt232r = this.Config<bool>("USBHOST_FT232R")
                    .Prompt("FTDI FT232R support")
                    .Default(false)
                    .Help("Select this option to build in host support for FTDI FT232R\nserial devices.");
                if (Symbols.UsbhostFt232r.Value)
                {
                    Symbols.SerialRemovable.Value = true;
                }
            }

            if (UsbhostFt232r.Value)
            {
                UsbhostFt232rRxdelay = this.Config<int>("USBHOST_FT232R_RXDELAY")
                    .Prompt("RX poll delay (MSec)")
                    .Default(200)
                    .Help("When the CDC/ACM device is inactive, the host must poll it at this\nrate in order to discover if it has serial data to send to us.");

                UsbhostFt232rTxdelay = this.Config<int>("USBHOST_FT232R_TXDELAY")
                    .Prompt("TX poll delay (MSec)")
                    .Default(200)
                    .Help("When the appellation is inactive, the host must poll it at this\nrate in order to discover if it has serial data to send to the\ndevice.");

                UsbhostFt232rNprealloc = this.Config<int>("USBHOST_FT232R_NPREALLOC")
                    .Prompt("Preallocated state")
                    .Default(0)
                    .Help("If this setting is zero, the FT232R driver will allocate\nmemory as needed for FT232R device state.  If this value is non-\nzero, then it provides a number of preallocated FT232R state\nstructures.  This increases the static size of the code image, but\neliminates all, direct, run-time allocations by the driver.");

                UsbhostFt232rBaud = this.Config<int>("USBHOST_FT232R_BAUD")
                    .Prompt("Initialize FT232R BAUD")
                    .Default(115200);

                UsbhostFt232rParity = this.Config<int>("USBHOST_FT232R_PARITY")
                    .Prompt("Initialize FT232R parity")
                    .Default(0)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("2"))
                    .Help("Initialize FT232R parity.  0=None, 1=Odd, 2=Even.  Default: None");

                UsbhostFt232rBits = this.Config<int>("USBHOST_FT232R_BITS")
                    .Prompt("Initialize FT232R transfer size")
                    .Default(8)
                    .Range(static () => RuleValue.From("7"), static () => RuleValue.From("8"))
                    .Help("Initialize FT232R number of bits.  Default: 8");

                UsbhostFt232r2stop = this.Config<bool>("USBHOST_FT232R_2STOP")
                    .Prompt("FT232R use two stop bits")
                    .Default(false)
                    .Help("False = 1 stop bit, True = Two stop bits.  Default: 1 stop bit");

                UsbhostFt232rHwflowctrl = this.Config<bool>("USBHOST_FT232R_HWFLOWCTRL")
                    .Prompt("Use FT232R RTS/CTS")
                    .Default(false)
                    .Help("Enables the FT232R to use its flow control signals");

                UsbhostFt232rRxbufsize = this.Config<int>("USBHOST_FT232R_RXBUFSIZE")
                    .Prompt("Serial RX buffer size")
                    .Default(128)
                    .Help("This is the size of the serial buffer that will be used to hold\nreceived data.");

                UsbhostFt232rTxbufsize = this.Config<int>("USBHOST_FT232R_TXBUFSIZE")
                    .Prompt("Serial TX buffer size")
                    .Default(128)
                    .Help("This is the size of the serial buffer that will be used to hold\ndata waiting for transmission.");

                UsbhostFt232rLatency = this.Config<int>("USBHOST_FT232R_LATENCY")
                    .Prompt("Latency Timer")
                    .Default(16)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("255"))
                    .Help("A timeout for UART to USB packet reception. The FT232R will\nrelease its buffer for sending to the USB host once this timeout\noccurs or the buffer is full. Measured in ms.");
            }

            if (Symbols.WirelessBluetooth.Value && UsbhostHaveAsynch.Value && !UsbhostBulkDisable.Value && !UsbhostIntDisable.Value)
            {
                UsbhostBthci = this.Config<bool>("USBHOST_BTHCI")
                    .Prompt("Bluetooth HCI Driver")
                    .Default(false)
                    .Help("Select this option to build in support for USB Bluetooth HCI devices.");
                if (Symbols.UsbhostBthci.Value)
                {
                    Symbols.UsbhostAsynch.Value = true;
                    Symbols.SerialRemovable.Value = true;
                }
            }

            if (Symbols.Pci.Value && Symbols.PciMsix.Value && UsbhostWaiter.Value && Symbols.SchedHpwork.Value && Symbols.SchedLpwork.Value)
            {
                UsbhostXhciPci = this.Config<bool>("USBHOST_XHCI_PCI", isMenu: true)
                    .Prompt("USB xHCI PCI Host Driver Support")
                    .Default(false)
                    .Help("USB xHCI PCI host driver support.");
                if (Symbols.UsbhostXhciPci.Value)
                {
                    Symbols.UsbhostHaveAsynch.Value = true;
                }
            }

            if (UsbhostXhciPci.Value)
            {
                UsbhostXhciMaxDevs = this.Config<int>("USBHOST_XHCI_MAX_DEVS")
                    .Prompt("xHCI maximum supported devices")
                    .Default(8)
                    .Range(static () => RuleValue.From("1"), static () => RuleValue.From("256"))
                    .Help("How many USB devices will be supported by xHCI driver.");
            }
        }
    }
}
