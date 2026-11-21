using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Fs.Zipfs;

internal sealed class ZipfsMenu : Menu
{
    public Config<bool> FsZipfs { get; private set; } = null!;
    public Config<int> ZipfsSeekBufsize { get; private set; } = null!;

    internal ZipfsMenu()
    {
        FsZipfs = this.Config<bool>("FS_ZIPFS")
            .Prompt("ZIPFS File System")
            .Default(false);

        if (FsZipfs.Value)
        {
            ZipfsSeekBufsize = this.Config<int>("ZIPFS_SEEK_BUFSIZE")
                .Prompt("zipfs seek buffer size")
                .Default(256)
                .Help("this option will influences seek speed");
        }
    }
}
