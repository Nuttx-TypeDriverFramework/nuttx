using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Fs.Fat;

internal sealed class FatMenu : Menu
{
    public Config<bool> FsFat { get; private set; } = null!;
    public Config<bool> FatComputeFsinfo { get; private set; } = null!;
    public Config<bool> FatLcnames { get; private set; } = null!;
    public Config<bool> FatLfn { get; private set; } = null!;
    public Config<int> FatMaxfname { get; private set; } = null!;
    public Config<bool> FatLfnAliasHash { get; private set; } = null!;
    public Config<bool> FatLfnUtf8 { get; private set; } = null!;
    public Config<int> FatLfnAliasTrailchars { get; private set; } = null!;
    public Config<bool> FsFattime { get; private set; } = null!;
    public Config<bool> FatForceIndirect { get; private set; } = null!;
    public Config<bool> FatDmamemory { get; private set; } = null!;
    public Config<bool> FatDirectRetry { get; private set; } = null!;

    internal FatMenu()
    {
        if (!Symbols.DisableMountpoint.Value)
        {
            FsFat = this.Config<bool>("FS_FAT")
                .Prompt("FAT file system")
                .Default(false)
                .Help("Enable FAT filesystem support");
        }

        if (FsFat.Value)
        {
            FatComputeFsinfo = this.Config<bool>("FAT_COMPUTE_FSINFO")
                .Prompt("FAT compute free space in FSINFO at mount time")
                .Default(false)
                .Help("Enables the computation of free clusters at mount time as suggested by the\nwhite paper for FAT. The standard behavior of NuttX is to trust the stored\nvalue and only recompute it once required. This works if the file system\nis never mounted to another OS. SD-cards which are mounted to Windows to\nmodify the content might report wrong space after reinserting it to NuttX.\nIt is recommended to activate this setting if the \"SD-Card\" is swapped\nbetween systems.");

            FatLcnames = this.Config<bool>("FAT_LCNAMES")
                .Prompt("FAT upper/lower names")
                .Default(false)
                .Help("Enable use of the NT-style upper/lower case 8.3\nfile name support.");

            FatLfn = this.Config<bool>("FAT_LFN")
                .Prompt("FAT long file names")
                .Default(false)
                .Help("Enable FAT long file names.  NOTE:  Microsoft claims\npatents on FAT long file name technology.  Please read the\ndisclaimer in the top-level NOTICE file and only enable this\nfeature if you understand these issues.");

            if (FatLfn.Value)
            {
                FatMaxfname = this.Config<int>("FAT_MAXFNAME")
                    .Prompt("FAT maximum file name size")
                    .Default(static () => Symbols.NameMax.Raw)
                    .Range(static () => RuleValue.From("12"), static () => RuleValue.From("255"))
                    .Help("If FAT_LFN is defined, then the default, maximum long file\nname is 255 bytes.  This can eat up a lot of memory (especially stack\nspace).  If you are willing to live with some non-standard, short long\nfile names, then define this value to be something more reasonable.  A\ngood choice would be the same value as selected for NAME_MAX which will\nlimit the visibility of longer file names anyway.\n\nThis setting may not exceed NAME_MAX.  That will be verified at compile\ntime.  The minimum values is 12 due to assumptions in internal logic.");
            }

            if (FatLfn.Value)
            {
                FatLfnAliasHash = this.Config<bool>("FAT_LFN_ALIAS_HASH")
                    .Prompt("Use faster method for forming long filename 8.3 alias")
                    .Default(false)
                    .Help("Long filenames on FAT filesystems have associated 8.3 character alias\nshort filenames. The traditional form of these is FILENA~1.EXT with\na running count of the number of similar names. However creating this\nunique count can take several seconds if there are many similarly named\nfiles in the directory. Enabling FAT_LFN_ALIAS_HASH uses an alternative\nformat of FI0123~1.TXT where the four digits are a hash of the original\nfilename. This method is similar to what is used by Windows 2000 and\nlater.");
            }

            if (FatLfn.Value)
            {
                FatLfnUtf8 = this.Config<bool>("FAT_LFN_UTF8")
                    .Prompt("Allow UTF8 long filenames")
                    .Default(false)
                    .Help("UTF8 long filenames are accepted and converted to UCS2.");
            }

            if (FatLfn.Value)
            {
                FatLfnAliasTrailchars = this.Config<int>("FAT_LFN_ALIAS_TRAILCHARS")
                    .Prompt("Number of trailing characters to use for 8.3 alias")
                    .Default(0)
                    .Help("Traditional format for long filename 8.3 aliases takes first 6\ncharacters of long filename. If this option is set to N > 0,\nNuttX will instead take first 6-N and last N characters to form\nthe short name. This is useful for filenames like \"datafile12.txt\"\nwhere the first characters would always remain the same.");
            }

            FsFattime = this.Config<bool>("FS_FATTIME")
                .Prompt("FAT timestamps")
                .Default(false)
                .Help("Support FAT date and time. NOTE:  There is not\nmuch sense in supporting FAT date and time unless you have a\nhardware RTC or other way to get the time and date.");

            FatForceIndirect = this.Config<bool>("FAT_FORCE_INDIRECT")
                .Prompt("Force direct transfers")
                .Default(false)
                .Help("Normally, the default behavior for the FAT file system is to perform\ndata transfers indirectly though specially allocated sector buffers\nor, under certain circumstances, directly through user provided\nbuffers .  These circumstances are:  (1) The transfer is being\nperformed from the beginning of a sector (2) the user-provided\nbuffer will hold the full sector of data.\n\nSome hardware, however, may require special DMA-capable memory or\nspecially aligned memory in order to perform the transfers.  In this\ncase, there may be no circumstance where the user buffer can be used.\nSelecting this option will disable all attempts to use the user-\nprovided buffer:  All transfers will be force to be performed\nindirectly through the FAT file systems sector buffers.\n\nNote: This will have the negative impact of:  (1) An extra data\ncopy to transfer the data between the user buffer and the FAT file\nsystems internal sector buffers, and (2) A loss of performance\nbecause I/O will be limited to one sector at a time.\n\nThis would typically be used with CONFIG_FAT_DMAMEMORY so that\nspecial memory allocators are also used and transfers are also\nperformed using only that specially allocated memory.\nCONFIG_FAT_DMAMEMORY, on the other hand, is often used without\nCONFIG_FAT_FORCE_INDIRECT when the user memory buffers may come\nfrom mixed locations, some of which are DMA-able and some of\nwhich are not.  But CONFIG_FAT_FORCE_INDIRECT could be used\nwithout CONFIG_FAT_DMAMEMORY if there is, for example, only a\nmemory alignment constraints.\n\n        FORCE_   DMA    DIRECT EXAMPLE USAGE\n        INDIRECT MEMORY RETRY\n          Y        Y      *    Use specially allocated memory;\n                               Never use caller provided buffer\n          Y        N      *    Not recommended\n          N        Y     **    Special memory required; user memory\n                               has mixed capability; sometimes\n                               caller memory is not usable\n          N        N      Y    No special memory but there are\n                               alignment requirements; return is\n                               caller buffer is not properly aligned\n          N        N      N    User memory can always be used for\n                               transfer.\n\n        *  CONFIG_DIRECT_RETRY cannot be selected with CONFIG_FORCE_INDIRECT\n        ** CONFIG_DIRECT_RETRY is automatically selected with CONFIG_DMA_MEMORY");

            FatDmamemory = this.Config<bool>("FAT_DMAMEMORY")
                .Prompt("DMA memory allocator")
                .Default(false)
                .Help("The FAT file system allocates two I/O buffers for data transfer, each\nare the size of one device sector.  One of the buffers is allocated\nonce for each FAT volume that is mounted; the other buffers are\nallocated each time a FAT file is opened.\n\nSome hardware, however, may require special DMA-capable memory in\norder to perform the transfers.  If FAT_DMAMEMORY is defined\nthen the architecture-specific hardware must provide the functions\nfat_dma_alloc() and fat_dma_free():  fat_dmalloc() will allocate\nDMA-capable memory of the specified size; fat_dmafree() is the\ncorresponding function that will be called to free the DMA-capable\nmemory.\n\n        FORCE_   DMA    DIRECT EXAMPLE USAGE\n        INDIRECT MEMORY RETRY\n          Y        Y      *    Use specially allocated memory;\n                               Never use caller provided buffer\n          Y        N      *    Not recommended\n          N        Y     **    Special memory required; user memory\n                               has mixed capability; sometimes\n                               caller memory is not usable\n          N        N      Y    No special memory but there are\n                               alignment requirements; return is\n                               caller buffer is not properly aligned\n          N        N      N    User memory can always be used for\n                               transfer.\n\n        *  CONFIG_DIRECT_RETRY cannot be selected with CONFIG_FORCE_INDIRECT\n        ** CONFIG_DIRECT_RETRY is automatically selected with CONFIG_DMA_MEMORY");
            if (Symbols.FatDmamemory.Value)
            {
                if (!FatForceIndirect.Value)
                {
                    Symbols.FatDirectRetry.Value = true;
                }
            }

            if (!FatForceIndirect.Value)
            {
                FatDirectRetry = this.Config<bool>("FAT_DIRECT_RETRY")
                    .Prompt("Direct transfer retry")
                    .Default(() => FatDmamemory.Value)
                    .Help("The FAT file system contains internal, well aligned sector buffers\nfor indirect data transfer.  These transfers are indirect in the\nsense that that the actual transfer occurs into/out of the sector\nbuffers and an additional copy is necessary to/from the user-\nprovided I/O buffers.  But under certain conditions, the FAT file\nsystem will use the caller-provided I/O buffers directly to improve\nefficiency.  Those conditions are (1) CONFIG_FAT_FORCE_INDIRECT is\nnot defined, (2) The access is to/from the beginning of a sector,\nand (3) the user provided buffer is large enough to hold an entire\nsector.\n\nThe lower level SDIO driver may have, certain requirements on the\nmemory buffer in order to perform the transfer.  Perhaps special\nDMA memory should be used (with CONFIG_FAT_DMAMEMORY) or perhaps\nsome special memory alignment is required to interface with the\nhardware.\n\nIf this option is selected, then the FAT file system will first\ntry the user provided I/O buffer under above conditions.  If the\ntransfer fails with -EFAULT. then the FAT file system will try one\nmore time using the internal sector buffers.\n\n        FORCE_   DMA    DIRECT EXAMPLE USAGE\n        INDIRECT MEMORY RETRY\n          Y        Y      *    Use specially allocated memory;\n                               Never use caller provided buffer\n          Y        N      *    Not recommended\n          N        Y     **    Special memory required; user memory\n                               has mixed capability; sometimes\n                               caller memory is not usable\n          N        N      Y    No special memory but there are\n                               alignment requirements; return is\n                               caller buffer is not properly aligned\n          N        N      N    User memory can always be used for\n                               transfer.\n\n        *  CONFIG_DIRECT_RETRY cannot be selected with CONFIG_FORCE_INDIRECT\n        ** CONFIG_DIRECT_RETRY is automatically selected with CONFIG_DMA_MEMORY");
            }
        }
    }
}
