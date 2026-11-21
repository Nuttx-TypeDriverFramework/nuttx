using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Fs.V9fs;

internal sealed class V9fsMenu : Menu
{
    public Config<bool> FsV9fs { get; private set; } = null!;
    public Config<int> V9fsDefaultMsize { get; private set; } = null!;
    public Config<bool> V9fsVirtio9p { get; private set; } = null!;
    public Config<bool> V9fsSocket9p { get; private set; } = null!;

    internal V9fsMenu()
    {
        if (!Symbols.DisableMountpoint.Value)
        {
            FsV9fs = this.Config<bool>("FS_V9FS")
                .Prompt("V9FS file system")
                .Default(false)
                .Help("Enable V9FS filesystem support");
        }

        if (FsV9fs.Value)
        {
            V9fsDefaultMsize = this.Config<int>("V9FS_DEFAULT_MSIZE")
                .Prompt("V9FS Default message max size")
                .Default(65536);

            if (Symbols.DriversVirtio.Value)
            {
                V9fsVirtio9p = this.Config<bool>("V9FS_VIRTIO_9P")
                    .Prompt("Virtio 9P support")
                    .Default(false);
            }

            if (Symbols.NetTcp.Value)
            {
                V9fsSocket9p = this.Config<bool>("V9FS_SOCKET_9P")
                    .Prompt("Socket 9P support")
                    .Default(false);
            }
        }
    }
}
