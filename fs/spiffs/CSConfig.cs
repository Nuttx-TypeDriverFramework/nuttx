using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Fs.Spiffs;

internal sealed class SpiffsMenu : Menu
{
    public Config<bool> FsSpiffs { get; private set; } = null!;
    public Config<int> SpiffsCacheSize { get; private set; } = null!;
    public Config<int> SpiffsCacheHitscore { get; private set; } = null!;
    public Config<bool> SpiffsCachedbg { get; private set; } = null!;
    public Config<int> SpiffsGcMaxruns { get; private set; } = null!;
    public Config<int> SpiffsGcDelwgt { get; private set; } = null!;
    public Config<int> SpiffsGcUsedwgt { get; private set; } = null!;
    public Config<int> SpiffsGcEraseagewgt { get; private set; } = null!;
    public Config<bool> SpiffsGcdbg { get; private set; } = null!;
    public Config<bool> SpiffsCheckOnmount { get; private set; } = null!;
    public Config<bool> SpiffsCheckOutput { get; private set; } = null!;
    public Config<bool> SpiffsDump { get; private set; } = null!;
    public Config<bool> SpiffsMtddbg { get; private set; } = null!;
    public Config<bool> SpiffsMtddump { get; private set; } = null!;
    public Config<bool> SpiffsNoBlindWrites { get; private set; } = null!;
    public Config<bool> SpiffsPageCheck { get; private set; } = null!;
    public Config<int> SpiffsNameMax { get; private set; } = null!;
    public Config<int> SpiffsCopybufStack { get; private set; } = null!;
    public Config<bool> SpiffsCompatOldNuttx { get; private set; } = null!;
    public Config<bool> SpiffsLeadingSlash { get; private set; } = null!;

    internal SpiffsMenu()
    {
        if (!Symbols.DisableMountpoint.Value && Symbols.AllowBsdComponents.Value)
        {
            FsSpiffs = this.Config<bool>("FS_SPIFFS")
                .Prompt("SPIFFS File System")
                .Default(false)
                .Help("Build the SPIFFS file system.  This is a port of version 0.3.7 of\nthe SPIFFS file system by  Peter Andersson.  It was originally\nreleased under the MIT license.");
            if (Symbols.FsSpiffs.Value)
            {
                Symbols.FsLargefile.Value = true;
            }
        }

        if (FsSpiffs.Value)
        {
            this.Comment("In-memory Cache Options");

            SpiffsCacheSize = this.Config<int>("SPIFFS_CACHE_SIZE")
                .Prompt("Size of the cache")
                .Default(8192);

            SpiffsCacheHitscore = this.Config<int>("SPIFFS_CACHE_HITSCORE")
                .Prompt("Cache Hit Score")
                .Default(4)
                .Range(static () => RuleValue.From("1"), static () => RuleValue.From("255"))
                .Help("Temporal file cache hit score. Each time a file is opened, all\ncached files will lose one point. If the opened file is found in\ncache, that entry will gain CONFIG_SPIFFS_CACHE_HITSCORE points.\nOne can experiment with this value for the specific access patterns\nof the application. However, it must be between 1 (no gain for\nhitting a cached entry often) and 255.");

            if (Symbols.DebugFsInfo.Value)
            {
                SpiffsCachedbg = this.Config<bool>("SPIFFS_CACHEDBG")
                    .Prompt("Enable cache debug output")
                    .Default(false)
                    .Help("Dumps cache debug output.  Depends on CONFIG_DEBUG_FS_INFO");
            }

            this.Comment("Garbage Collection (GC) Options");

            SpiffsGcMaxruns = this.Config<int>("SPIFFS_GC_MAXRUNS")
                .Prompt("Max GC runs")
                .Default(5)
                .Help("Define maximum number of gc runs to perform to reach desired free\npages.");

            SpiffsGcDelwgt = this.Config<int>("SPIFFS_GC_DELWGT")
                .Prompt("Deleted pages weight")
                .Default(5)
                .Help("Garbage collecting examines all pages in a block which and sums up\nto a block score. Deleted pages normally gives positive score and\nused pages normally gives a negative score (as these must be moved).\nTo have a fair wear-leveling, the erase age is also included in\nscore, whose factor normally is the most positive.  The larger the\nscore, the more likely it is that the block will picked for garbage\ncollection.\n\nThis option provides the weight used for deleted pages.");

            SpiffsGcUsedwgt = this.Config<int>("SPIFFS_GC_USEDWGT")
                .Prompt("Used pages weight")
                .Default(-1)
                .Help("Garbage collecting examines all pages in a block which and sums up\nto a block score. Deleted pages normally gives positive score and\nused pages normally gives a negative score (as these must be moved).\nTo have a fair wear-leveling, the erase age is also included in\nscore, whose factor normally is the most positive.  The larger the\nscore, the more likely it is that the block will picked for garbage\ncollection.\n\nThis option provides the weight used for used pages.");

            SpiffsGcEraseagewgt = this.Config<int>("SPIFFS_GC_ERASEAGEWGT")
                .Prompt("Used pages weight")
                .Default(50)
                .Help("Garbage collecting examines all pages in a block which and sums up\nto a block score. Deleted pages normally gives positive score and\nused pages normally gives a negative score (as these must be moved).\nTo have a fair wear-leveling, the erase age is also included in\nscore, whose factor normally is the most positive.  The larger the\nscore, the more likely it is that the block will picked for garbage\ncollection.\n\nThis option provides the weight used weight used for time between\nlast erased and erase of this block.");

            if (Symbols.DebugFsInfo.Value)
            {
                SpiffsGcdbg = this.Config<bool>("SPIFFS_GCDBG")
                    .Prompt("Enable garbage collection debug output")
                    .Default(false)
                    .Help("Dumps garbage collection debug output.  Depends on CONFIG_DEBUG_FS_INFO");
            }

            this.Comment("Consistency Check Options");

            SpiffsCheckOnmount = this.Config<bool>("SPIFFS_CHECK_ONMOUNT")
                .Prompt("Consistency check on mount")
                .Default(false)
                .Help("Perhaps a full, extended consistency check on mount.  By default, a\nsimple scan of the file system only is performed.");
            if (Symbols.SpiffsCheckOnmount.Value)
            {
                Symbols.SpiffsCheckOutput.Value = true;
            }

            SpiffsCheckOutput = this.Config<bool>("SPIFFS_CHECK_OUTPUT")
                .Prompt("Enable consistency check SYSLOG output")
                .Default(false);

            if (SpiffsCheckOutput.Value)
            {
                SpiffsDump = this.Config<bool>("SPIFFS_DUMP")
                    .Prompt("Dump Logical FLASH Content")
                    .Default(false)
                    .Help("Enables support for the FIOC_DUMP IOCTL command which will dump a\nterse summary of the state of each FLASH page.");
            }

            this.Comment("MTD Interface Options");

            if (Symbols.DebugFsInfo.Value)
            {
                SpiffsMtddbg = this.Config<bool>("SPIFFS_MTDDBG")
                    .Prompt("Enable MTD Interface DEBUG")
                    .Default(false)
                    .Help("Dumps MTD debug output.  Depends on CONFIG_DEBUG_FS_INFO");
            }

            if (SpiffsMtddbg.Value)
            {
                SpiffsMtddump = this.Config<bool>("SPIFFS_MTDDUMP")
                    .Prompt("Enable MTD Data Dump")
                    .Default(false)
                    .Help("Dumps every byte of data going to and coming from FLASH.  You\nprobably do not want this unless you are debugging a particular\nMTD interfacing issue.");
            }

            this.Comment("SPIFFS Core Options");

            SpiffsNoBlindWrites = this.Config<bool>("SPIFFS_NO_BLIND_WRITES")
                .Prompt("No blind writes")
                .Default(false)
                .Help("By default SPIFFS in some cases relies on the property of NOR flash\nthat bits cannot be set from 0 to 1 by writing and that controllers\nwill ignore such bit changes. This results in fewer reads as SPIFFS\ncan in some cases perform blind writes, with all bits set to 1 and\nonly those it needs reset set to 0.  Most of the chips and\ncontrollers allow this behavior, so the default is to use this\ntechnique. If your controller is one of the rare ones that don't,\nturn this option on and SPIFFS will perform a read-modify-write\ninstead.");

            SpiffsPageCheck = this.Config<bool>("SPIFFS_PAGE_CHECK")
                .Prompt("Check Page Headers")
                .Default(true)
                .Help("Always check header of each accessed page to ensure consistent state.\nIf enabled it will increase number of reads, will increase flash.");

            SpiffsNameMax = this.Config<int>("SPIFFS_NAME_MAX")
                .Prompt("Maximum Name Length")
                .Default(32)
                .Help("Object name maximum length. Note that this length include the zero\ntermination character, meaning maximum string of characters.\n\nNote: This config affects the on-flash structure.");

            SpiffsCopybufStack = this.Config<int>("SPIFFS_COPYBUF_STACK")
                .Prompt("Max Stack Allocation")
                .Default(64)
                .Help("Size of buffer allocated on stack used when copying data.  Lower\nvalue generates more read/writes.  No meaning having it bigger\nthan logical page size.");

            SpiffsCompatOldNuttx = this.Config<bool>("SPIFFS_COMPAT_OLD_NUTTX")
                .Prompt("Compatibility with older NuttX SPIFFS")
                .Default(false)
                .Help("Enable the compatibility with older NuttX versions.\n(Older than NuttX 11.0.0, where this option was introduced.)\n\nNote: For better compatibility, you may want to disable\nCONFIG_SPIFFS_LEADING_SLASH because those versions of NuttX\ndidn't have the option.\n\nNote: This config affects the on-flash structure.");

            SpiffsLeadingSlash = this.Config<bool>("SPIFFS_LEADING_SLASH")
                .Prompt("Prefix every filename with a slash")
                .Default(true)
                .Help("Assume and ensure that on-flash filenames are always prefixed\nwith a slash.\nThis enables the compatibility with images generated by\nthe following tools:\n\n        * mkspiffs\n        * ESP-IDF spiffsgen.py\n\nNote: SPIFFS_NAME_MAX doesn't include the leading slash appended\nby this option.\n\nNote: This config affects the on-flash structure.");
        }
    }
}
