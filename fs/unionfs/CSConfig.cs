using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Fs.Unionfs;

internal sealed class UnionfsMenu : Menu
{
    public Config<bool> FsUnionfs { get; private set; } = null!;

    internal UnionfsMenu()
    {
        FsUnionfs = this.Config<bool>("FS_UNIONFS")
            .Prompt("Union File System")
            .Default(false)
            .Help("The Union file system is provides a mechanism to overlay two\ndifferent, mounted file systems so that they appear as one.  In\ngeneral this works like this:\n\n        1) Mount file system 1 at some location, say /mnt/file1\n        2) Mount file system 2 at some location, say /mnt/file2\n        3) Call mount() to combine and overly /mnt/file1 and\n        mnt/file2 as a new mount point, say /mnt/unionfs.\n\n/mnt/file1 and /mnt/file2 will disappear and be replaced by the\nsingle mountpoint /mnut/unionfs.  The previous contents under\n/mnt/file1 and /mnt/file2 will appear merged under /mnt/unionfs.\nFiles at the same relative path in file system1 will take presence.\nIf another file of the same name and same relative location exists\nin file system 2, it will not be visible because it will be occluded\nby the file in file system1.\n\nSee include/nutts/unionfs.h for additional information.");
    }
}
