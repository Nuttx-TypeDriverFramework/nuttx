using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Fs.Nxffs;

internal sealed class NxffsMenu : Menu
{
    public Config<bool> FsNxffs { get; private set; } = null!;
    public Config<bool> NxffsScanVolume { get; private set; } = null!;
    public Config<bool> NxffsNand { get; private set; } = null!;
    public Config<int> NxffsReformatThresh { get; private set; } = null!;
    public Config<bool> NxffsPreallocated { get; private set; } = null!;
    public Config<Hex> NxffsErasedstate { get; private set; } = null!;
    public Config<int> NxffsPackthreshold { get; private set; } = null!;
    public Config<int> NxffsMaxnamlen { get; private set; } = null!;
    public Config<int> NxffsTailthreshold { get; private set; } = null!;

    internal NxffsMenu()
    {
        if (!Symbols.DisableMountpoint.Value)
        {
            FsNxffs = this.Config<bool>("FS_NXFFS")
                .Prompt("NXFFS file system")
                .Default(false)
                .Help("Enable NuttX FLASH file system (NXFF) support.");
        }

        if (FsNxffs.Value)
        {
            NxffsScanVolume = this.Config<bool>("NXFFS_SCAN_VOLUME")
                .Prompt("Scan volume")
                .Default(false)
                .Help("Scan the media for bad blocks on start-up.  If too many bad or\nunformatted blocks are found, then re-format the volume.  Otherwise,\nthe volume will be reformatted only if no NXFFS file system is\nfound.\n\nWhy might you want to do this?  If too many bad blocks accumulate\nover time, then attempting to reformat my be the only way to\nrecover.  And what if you power down the device while formatting\nthe FLASH so that you have only a partially formatted device?\nScanning the volume can get you out of these situations.\n\nThe down side is that scanning the volume can adversely affect\nyour start-up time.  An option is to just erase the FLASH and\nreboot in these cases.  That can be done with MDIOC_BULKERASE\nIOCTL command.");

            if (Symbols.Experimental.Value)
            {
                NxffsNand = this.Config<bool>("NXFFS_NAND")
                    .Prompt("Enable NAND support")
                    .Default(false)
                    .Help("NAND differs from other other FLASH types several ways.  For one\nthing, NAND requires error correction (ECC) bytes that must be set\nin order to work around bit failures.  This affects NXFFS in two\nways:\n\nFirst, write failures are not fatal. Rather, they should be tried by\nbad blocks and simply ignored.  This is because unrecoverable bit\nfailures will cause read failures when reading from NAND.  Setting\nthis option will enable this behavior.\n\nSecondly, NXFFS will write a block many times.  It tries to keep\nbits in the erased state and assumes that it can overwrite those\nbits to change them from the erased to the non-erased state.  This\nworks will with NOR-like FLASH.  NAND behaves this way too.  But the\nproblem with NAND is that the ECC bits cannot be re-written in this\nway.  So once a block has been written, it cannot be modified.  This\nbehavior has NOT been fixed in NXFFS.  Currently, NXFFS will attempt\nto re-write the ECC bits causing the ECC to become corrupted because\nthe ECC bits cannot be overwritten without erasing the entire block.\n\nThis may prohibit NXFFS from ever being used with NAND.");
            }

            if (NxffsScanVolume.Value)
            {
                NxffsReformatThresh = this.Config<int>("NXFFS_REFORMAT_THRESH")
                    .Prompt("Reformat percentage")
                    .Default(20)
                    .Range(static () => RuleValue.From("0"), static () => RuleValue.From("100"))
                    .Help("This defines the threshold for re-formatting.  Is less than this\npercentage of good blocks are found, then the volume is re-\nformatted.");
            }

            NxffsPreallocated = this.Config<bool>("NXFFS_PREALLOCATED")
                .Prompt("Single, preallocated volume")
                .Default(true)
                .Help("If CONFIG_NXFSS_PREALLOCATED is defined, then this is the single, pre-\nallocated NXFFS volume instance.  Currently required because full,\ndynamic allocation of NXFFS volumes in not yet supported.");

            NxffsErasedstate = this.Config<Hex>("NXFFS_ERASEDSTATE")
                .Prompt("FLASH erased state")
                .Default(static () => RuleValue.From("0xff"))
                .Help("The erased state of FLASH.\nThis must have one of the values of 0xff or 0x00.\nDefault: 0xff.");

            NxffsPackthreshold = this.Config<int>("NXFFS_PACKTHRESHOLD")
                .Prompt("Re-packing threshold")
                .Default(32)
                .Help("When packing flash file data,\ndon't both with file chunks smaller than this number of data bytes.\nDefault: 32.");

            NxffsMaxnamlen = this.Config<int>("NXFFS_MAXNAMLEN")
                .Prompt("Maximum file name length")
                .Default(255)
                .Help("The maximum size of an NXFFS file name.\nDefault: 255.");

            NxffsTailthreshold = this.Config<int>("NXFFS_TAILTHRESHOLD")
                .Prompt("Tail threshold")
                .Default(8192)
                .Help("Clean-up can either mean packing files together toward the end of\nthe file or, if files are deleted at the end of the file, clean up\ncan simply mean erasing the end of FLASH memory so that it can be\nreused again.  However, doing this can also harm the life of the\nFLASH part because it can mean that the tail end of the FLASH is\nreused too often. This threshold determines if/when it is worth\nerased the tail end of FLASH and making it available for reuse\n(and possible over-wear). Default: 8192.");
        }
    }
}
