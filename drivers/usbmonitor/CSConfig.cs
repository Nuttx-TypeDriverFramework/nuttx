using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Drivers.Usbmonitor;

internal sealed class UsbmonitorMenu : Menu
{
    public Config<bool> HaveUsbtrace { get; private set; } = null!;
    public Config<bool> Usbmonitor { get; private set; } = null!;
    public Config<int> UsbmonitorStacksize { get; private set; } = null!;
    public Config<int> UsbmonitorPriority { get; private set; } = null!;
    public Config<int> UsbmonitorInterval { get; private set; } = null!;
    public Config<bool> UsbmonitorTraceinit { get; private set; } = null!;
    public Config<bool> UsbmonitorTraceclass { get; private set; } = null!;
    public Config<bool> UsbmonitorTracetransfers { get; private set; } = null!;
    public Config<bool> UsbmonitorTracecontroller { get; private set; } = null!;
    public Config<bool> UsbmonitorTraceinterrupts { get; private set; } = null!;

    internal UsbmonitorMenu()
    {
        HaveUsbtrace = this.Config<bool>("HAVE_USBTRACE")
            .Default(false);

        if (HaveUsbtrace.Value)
        {
            Usbmonitor = this.Config<bool>("USBMONITOR", isMenu: true)
                .Prompt("USB Monitor")
                .Default(false)
                .Help("If USB device tracing (USBDEV_TRACE) AND/OR USB host tracing\n(USBHOST_TRACE) are enabled then this option will select the USB\nmonitor.  The USB monitor is a daemon that will periodically collect\nthe buffered USB trace data and dump it to the SYSLOG device.");
        }

        if (Usbmonitor.Value)
        {
            UsbmonitorStacksize = this.Config<int>("USBMONITOR_STACKSIZE")
                .Prompt("USB Monitor daemon stack size")
                .Default(static () => Symbols.DefaultTaskStacksize.Raw)
                .Help("The stack size to use the USB monitor daemon.  Default: 2048");

            UsbmonitorPriority = this.Config<int>("USBMONITOR_PRIORITY")
                .Prompt("USB Monitor daemon priority")
                .Default(50)
                .Help("The priority to use the USB monitor daemon.  Default: 50");

            UsbmonitorInterval = this.Config<int>("USBMONITOR_INTERVAL")
                .Prompt("USB Monitor dump frequency")
                .Default(2)
                .Help("The rate in seconds that the USB monitor will wait before dumping\nthe next set of buffered USB trace data.  Default:  2 seconds.");

            if (Symbols.Usbdev.Value && Symbols.UsbdevTrace.Value)
            {
                UsbmonitorTraceinit = this.Config<bool>("USBMONITOR_TRACEINIT")
                    .Prompt("Show USB device initialization events")
                    .Default(false)
                    .Help("Show initialization events");

                UsbmonitorTraceclass = this.Config<bool>("USBMONITOR_TRACECLASS")
                    .Prompt("Show USB device class driver events")
                    .Default(false)
                    .Help("Show class driver events");

                UsbmonitorTracetransfers = this.Config<bool>("USBMONITOR_TRACETRANSFERS")
                    .Prompt("Show USB device data transfer events")
                    .Default(false)
                    .Help("Show data transfer events");

                UsbmonitorTracecontroller = this.Config<bool>("USBMONITOR_TRACECONTROLLER")
                    .Prompt("Show USB device controller events")
                    .Default(false)
                    .Help("Show controller events");

                UsbmonitorTraceinterrupts = this.Config<bool>("USBMONITOR_TRACEINTERRUPTS")
                    .Prompt("Show USB device interrupt-related events")
                    .Default(false)
                    .Help("Show interrupt-related events");
            }
        }
    }
}
