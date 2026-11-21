using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Fs.Smartfs;

internal sealed class SmartfsMenu : Menu
{
    public Config<bool> FsSmartfs { get; private set; } = null!;
    public Config<Hex> SmartfsErasedstate { get; private set; } = null!;
    public Config<int> SmartfsMaxnamlen { get; private set; } = null!;
    public Config<bool> SmartfsMultiRootDirs { get; private set; } = null!;
    public Config<bool> SmartfsAlignedAccess { get; private set; } = null!;

    internal SmartfsMenu()
    {
        if (!Symbols.DisableMountpoint.Value)
        {
            FsSmartfs = this.Config<bool>("FS_SMARTFS")
                .Prompt("SMART file system")
                .Default(false)
                .Help("Enable NuttX SMART Flash file system (SMARTFS) support.");
        }

        if (FsSmartfs.Value)
        {
            SmartfsErasedstate = this.Config<Hex>("SMARTFS_ERASEDSTATE")
                .Prompt("FLASH erased state")
                .Default(static () => RuleValue.From("0xff"))
                .Range(static () => RuleValue.From("0x00"), static () => RuleValue.From("0xff"))
                .Help("The erased state of FLASH.\nThis must have one of the values of 0xff or 0x00.\nDefault: 0xff.");

            SmartfsMaxnamlen = this.Config<int>("SMARTFS_MAXNAMLEN")
                .Prompt("Maximum file name length")
                .Default(16)
                .Help("The maximum size of a SMARTFS file name at a given\ndirectory level.  Overall path name is not restricted\nby this value, only individual segments in a path,\nsuch as (assuming /usr is the mount point):\n\n        /usr/games/chess/player_stats/game1.xml\n\nDefault: 16.");

            SmartfsMultiRootDirs = this.Config<bool>("SMARTFS_MULTI_ROOT_DIRS")
                .Prompt("Support multiple Root Directories / Mount Points")
                .Default(false)
                .Help("Enables support for multiple root directory entries\non the SMART FLASH.  Multiple root directories means\nthe device can have multiple mount point in the VFS,\neach with it's own unique directory structure under it.\n\nWhen this option is enabled, instead of reporting the\nSMART block devices as \"/dev/mtdsmart0\", they will be\nreported as \"/dev/mtdsmart0d1\", \"/dev/mtdsmart0d2\", etc.\nThe number of root entries actually created is set\nduring the \"mksmartfs\" command when the device is\ninitialized.\n\nDefault: y.");

            SmartfsAlignedAccess = this.Config<bool>("SMARTFS_ALIGNED_ACCESS")
                .Prompt("Ensure 16 and 32 bit accesses are aligned")
                .Default(false)
                .Help("Performs little endian byte accesses to 16 and 32 values\nwithin the directory list to ensure processors that can't\nhandle un-aligned accesses don't bomb out.  Default should\nprobably by 'Y', but set to 'N' in case any existing Big\nEndian instances of SmartFS exist that already have\ndirectories with data stored in big endian mode.");
        }
    }
}
