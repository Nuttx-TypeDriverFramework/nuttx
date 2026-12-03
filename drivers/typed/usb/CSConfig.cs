using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Drivers.Typed.Usb;

internal sealed class UsbMenu : Menu
{
    public Config<bool> OsUsbDev { get; private set; } = null!;
    public Config<bool> OsUsbSerial { get; private set; } = null!;
    public Config<bool> OsUsbBulk { get; private set; } = null!;
    public Config<bool> OsUsbMsc { get; private set; } = null!;
    public Config<bool> OsUsbNet { get; private set; } = null!;

    internal UsbMenu()
    {
        OsUsbDev = this.Config<bool>("OS_USB_DEV")
            .Default(false);

        if (OsUsbDev.Value)
        {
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
            }
        }
    }
}
