using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Fs.Littlefs;

internal sealed class LittlefsMenu : Menu
{
    public Config<bool> FsLittlefs { get; private set; } = null!;
    public Config<int> FsLittlefsProgramSizeFactor { get; private set; } = null!;
    public Config<int> FsLittlefsReadSizeFactor { get; private set; } = null!;
    public Config<int> FsLittlefsBlockSizeFactor { get; private set; } = null!;
    public Config<int> FsLittlefsCacheSizeFactor { get; private set; } = null!;
    public Config<int> FsLittlefsLookaheadSize { get; private set; } = null!;
    public Config<int> FsLittlefsBlockCycle { get; private set; } = null!;
    public Config<int> FsLittlefsNameMax { get; private set; } = null!;
    public Config<int> FsLittlefsFileMax { get; private set; } = null!;
    public Config<int> FsLittlefsAttrMax { get; private set; } = null!;
    public Config<bool> FsLittlefsLocalPatches { get; private set; } = null!;
    public Config<bool> FsLittlefsHasLfsDefines { get; private set; } = null!;
    public Config<bool> FsLittlefsAttrUpdate { get; private set; } = null!;
    public Config<bool> FsLittlefsGetpath { get; private set; } = null!;
    public Config<string> FsLittlefsVersion { get; private set; } = null!;
    public Config<bool> FsLittlefsMultiVersion { get; private set; } = null!;
    public Config<Hex> FsLittlefsDiskVersion { get; private set; } = null!;
    public Config<bool> FsLittlefsDebug { get; private set; } = null!;

    internal LittlefsMenu()
    {
        if (!Symbols.DisableMountpoint.Value)
        {
            FsLittlefs = this.Config<bool>("FS_LITTLEFS")
                .Prompt("LITTLEFS File System")
                .Default(false)
                .Help("Build the LITTLEFS file system. https://github.com/littlefs-project/littlefs.");
        }

        if (FsLittlefs.Value)
        {
            FsLittlefsProgramSizeFactor = this.Config<int>("FS_LITTLEFS_PROGRAM_SIZE_FACTOR")
                .Prompt("LITTLEFS Program size multiplication factor")
                .Default(4)
                .Help("A factor used for multiplying program size.\n\nThe result is used as the minimum size of a block program in bytes.\nAll program operations will be a multiple of the result.");

            FsLittlefsReadSizeFactor = this.Config<int>("FS_LITTLEFS_READ_SIZE_FACTOR")
                .Prompt("LITTLEFS Read size multiplication factor")
                .Default(static () => Symbols.FsLittlefsProgramSizeFactor.Raw)
                .Help("A factor used for multiplying read size.\n\nThe result is used as the minimum size of a block read in bytes.\nAll read operations will be a multiple of the result.");

            FsLittlefsBlockSizeFactor = this.Config<int>("FS_LITTLEFS_BLOCK_SIZE_FACTOR")
                .Prompt("LITTLEFS Block size multiplication factor")
                .Default(1)
                .Help("A factor used for multiplying block size and dividing block count.\n\nThe result is size of an erasable block in bytes. This does not impact ram consumption\nand may be larger than the physical erase size. However, non-inlined\nfiles take up at minimum one block. Must be a multiple of the read and\nprogram sizes.");

            FsLittlefsCacheSizeFactor = this.Config<int>("FS_LITTLEFS_CACHE_SIZE_FACTOR")
                .Prompt("LITTLEFS Cache size multiplication factor")
                .Default(static () => Symbols.FsLittlefsReadSizeFactor.Raw)
                .Help("A factor used for multiplying cache size.\n\nThe result is size of block caches in bytes.\nEach cache buffers a portion of a block in RAM.\nThe littlefs needs a read cache, a program cache, and one additional\ncache per file. A larger cache can improve performance by storing more\ndata and reducing the number of disk accesses. It must be a multiple of the\nread and program sizes, and a factor of the block size.");

            FsLittlefsLookaheadSize = this.Config<int>("FS_LITTLEFS_LOOKAHEAD_SIZE")
                .Prompt("LITTLEFS Lookahead size")
                .Default(0)
                .Help("Size of the lookahead buffer in bytes. A larger lookahead buffer\nincreases the number of blocks found during an allocation pass. The\nlookahead buffer is stored as a compact bitmap, so each byte of RAM\ncan track 8 blocks. Must be a multiple of 8.\n\nSet value 0 for enabling internal calculation.");

            FsLittlefsBlockCycle = this.Config<int>("FS_LITTLEFS_BLOCK_CYCLE")
                .Prompt("LITTLEFS Block cycle")
                .Default(200)
                .Help("Number of erase cycles before littlefs evicts metadata logs and moves\nthe metadata to another block. Suggested values are in the\nrange 100-1000, with large values having better performance at the cost\nof less consistent wear distribution.\n\nSet to -1 to disable block-level wear-leveling.");

            FsLittlefsNameMax = this.Config<int>("FS_LITTLEFS_NAME_MAX")
                .Prompt("LITTLEFS LFS_NAME_MAX")
                .Default(static () => Symbols.NameMax.Raw)
                .Help("Configure LFS_NAME_MAX value for LITTLEFS file systems.\n\nNote: Using a larger value for this configuration makes the lfs_info\nstructure larger and thus increases the stack usage.\n\nNote: To mount a LITTLEFS filesystem, this configuration should\nequal to or larger than the corresponding on-disk parameter.\n\nNote: Many of tools to generate LITTLEFS images use 255 for\nthis by default.\n\nNote: NuttX releases prior to 10.4.0 (exclusive) uses 255\nfor this. If you need to mount LITTLEFS filesystems used by\nprevious versions of NuttX, it's safer to use 255.");

            FsLittlefsFileMax = this.Config<int>("FS_LITTLEFS_FILE_MAX")
                .Prompt("LITTLEFS LFS_FILE_MAX")
                .Default(2147483647)
                .Help("Configure LFS_FILE_MAX value for LITTLEFS file systems.\n\nNote: To mount a LITTLEFS filesystem, this configuration should\nequal to or larger than the corresponding on-disk parameter.\n\nNote: Many of tools to generate LITTLEFS images use 2147483647\nfor this by default.");

            FsLittlefsAttrMax = this.Config<int>("FS_LITTLEFS_ATTR_MAX")
                .Prompt("LITTLEFS LFS_ATTR_MAX")
                .Default(1022)
                .Help("Configure LFS_ATTR_MAX value for LITTLEFS file systems.\n\nNote: To mount a LITTLEFS filesystem, this configuration should\nequal to or larger than the corresponding on-disk parameter.\n\nNote: because NuttX's LITTLEFS driver does never use custom attributes,\nthe value of this configuration doesn't matter much. The default value\nhere is chosen to be compatible with filesystems created by external\ntools. Unlike LFS_NAME_MAX, a large LFS_ATTR_MAX value doesn't\nhave any runtime overhead, at least with the implementation as of\nwriting this.\n\nNote: Many of tools to generate LITTLEFS images use 1022\nfor this by default.");

            if (Symbols.FsLittlefsVersion.Raw == RuleValue.From("v2.5.1"))
            {
                FsLittlefsLocalPatches = this.Config<bool>("FS_LITTLEFS_LOCAL_PATCHES")
                    .Default(true)
                    .Help("For the internal use to control the application of NuttX local\npatches for LITTLEFS.\nThis is NOT expected to be tweaked directly by users.");
            }

            if (!FsLittlefsLocalPatches.Value)
            {
                FsLittlefsHasLfsDefines = this.Config<bool>("FS_LITTLEFS_HAS_LFS_DEFINES")
                    .Prompt("Use LFS_DEFINES (available for littlefs >=2.10.0)")
                    .Default(true)
                    .Help("Set this y if you are using littlefs versions which supports\nLFS_DEFINES. (that is, 2.10.0 and later)\nOtherwise, set this n.\n\nSee the littlefs 2.10.0 release notes about what LFS_DEFINES is.\nhttps://github.com/littlefs-project/littlefs/releases/tag/v2.10.0");
            }

            if (Symbols.FsLittlefsAttrMax.Raw > RuleValue.From("0"))
            {
                if (FsLittlefsLocalPatches.Value)
                {
                    FsLittlefsAttrUpdate = this.Config<bool>("FS_LITTLEFS_ATTR_UPDATE")
                        .Prompt("LITTLEFS update attributes")
                        .Default(true)
                        .Help("Enable support for attributes when create a file.\n\nCAVEAT: This feature is implemented with NuttX specific\nmodifications to LITTLEFS v2.5.1. The modifications might\nnot be compatible with other versions of LITTLEFS.");
                }
            }

            if (FsLittlefsLocalPatches.Value)
            {
                FsLittlefsGetpath = this.Config<bool>("FS_LITTLEFS_GETPATH")
                    .Prompt("LITTLEFS FIOC_FILEPATH ioctl support")
                    .Default(true)
                    .Help("FIOC_FILEPATH ioctl support for LITTLEFS file system.\n\nCAVEAT: This feature is implemented with NuttX specific\nmodifications to LITTLEFS v2.5.1. The modifications might\nnot be compatible with other versions of LITTLEFS.");
            }

            FsLittlefsVersion = this.Config<string>("FS_LITTLEFS_VERSION")
                .Prompt("LITTLEFS version to use")
                .Default("v2.5.1")
                .Help("The LITTLEFS version to use.");

            FsLittlefsMultiVersion = this.Config<bool>("FS_LITTLEFS_MULTI_VERSION")
                .Prompt("Support multiple on-disk versions")
                .Default(false)
                .Help("Enable LFS_MULTIVERSION for LITTLEFS file system");

            if (FsLittlefsMultiVersion.Value)
            {
                FsLittlefsDiskVersion = this.Config<Hex>("FS_LITTLEFS_DISK_VERSION")
                    .Prompt("LITTLEFS on-disk version")
                    .Default(static () => RuleValue.From("0x0"))
                    .Help("The LITTLEFS disk version to use.\n\n0 means to leave it to the default from the LITTLEFS.\n0x00020000 means 2.0.\n0x00020001 means 2.1.");
            }

            if (Symbols.DebugFsError.Value)
            {
                FsLittlefsDebug = this.Config<bool>("FS_LITTLEFS_DEBUG")
                    .Prompt("LITTLEFS file system read/write double check")
                    .Help("Enable LITTLEFS file system read/write double check.");
            }
        }
    }
}
