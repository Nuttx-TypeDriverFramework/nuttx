using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Drivers.Ipcc;

internal sealed class IpccMenu : Menu
{
    public Config<bool> Ipcc { get; private set; } = null!;
    public Config<bool> IpccBuffered { get; private set; } = null!;
    public Config<int> IpccNpollwaiters { get; private set; } = null!;

    internal IpccMenu()
    {
        if (Symbols.Experimental.Value)
        {
            Ipcc = this.Config<bool>("IPCC", isMenu: true)
                .Prompt("IPCC (Inter Processor Communication Controller) driver")
                .Default(false)
                .Help("IPCC driver. Generic driver to communicate between two\nprocessors via character device.");
        }

        if (!Symbols.Experimental.Value)
        {
            this.Comment("IPCC driver requires CONFIG_EXPERIMENTAL");
        }

        if (Ipcc.Value)
        {
            IpccBuffered = this.Config<bool>("IPCC_BUFFERED")
                .Prompt("Enable buffering in driver")
                .Default(true)
                .Help("If enabled, data read and written to/from IPCC will be\nbuffered in driver. This will reduce thread waiting for\nread and write to complete during busy period, but it\nwill also increase RAM usage.\n\nBuffer size for tx and rx can be separately defined for\neach channel during driver registration.");

            IpccNpollwaiters = this.Config<int>("IPCC_NPOLLWAITERS")
                .Prompt("Number of poll threads")
                .Default(4)
                .Help("Maximum number of threads that can be waiting for POLL events.");
        }
    }
}
