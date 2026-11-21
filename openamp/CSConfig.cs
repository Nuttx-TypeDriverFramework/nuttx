using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Openamp;

internal sealed class OpenampMenu : Menu
{
    public Config<bool> Openamp { get; private set; } = null!;
    public Config<bool> OpenampCache { get; private set; } = null!;
    public Config<bool> OpenampDebug { get; private set; } = null!;
    public Config<bool> OpenampVirtioDeviceSupport { get; private set; } = null!;
    public Config<bool> OpenampVirtioDriverSupport { get; private set; } = null!;

    internal OpenampMenu()
    {
        Openamp = this.Config<bool>("OPENAMP")
            .Default(false)
            .Help("Enable or disable Open Asymmetric Multi Processing features");

        if (Openamp.Value)
        {
            OpenampCache = this.Config<bool>("OPENAMP_CACHE")
                .Prompt("Enable OpenAMP Cache support")
                .Default(false)
                .Help("Enable or disable OpenAMP Cache support (VIRTIO_CACHED_BUFFERS and\nVIRTIO_CACHED_VRINGS)");

            OpenampDebug = this.Config<bool>("OPENAMP_DEBUG")
                .Prompt("Enable OpenAMP Debug")
                .Default(false);

            OpenampVirtioDeviceSupport = this.Config<bool>("OPENAMP_VIRTIO_DEVICE_SUPPORT")
                .Prompt("Enable VIRTIO_DEVICE_SUPPORT")
                .Default(true);

            OpenampVirtioDriverSupport = this.Config<bool>("OPENAMP_VIRTIO_DRIVER_SUPPORT")
                .Prompt("Enable VIRTIO_DRIVER_SUPPORT")
                .Default(true);
        }
    }
}
