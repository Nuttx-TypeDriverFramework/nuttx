using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Mm.Kasan;

internal sealed class KasanMenu : Menu
{
    public enum KAsanMode { None, Generic, SwTags, HwTags }
    public Config<bool> MmKasan { get; private set; } = null!;
    public Config<bool> MmKasanInstrument { get; private set; } = null!;
    public Choice<KAsanMode> SelectedKAsanMode { get; private set; } = null!;
    public Config<bool> MmKasanInstrumentAll { get; private set; } = null!;
    public Config<string> MmKasanMarkLocation { get; private set; } = null!;
    public Config<int> MmKasanRegions { get; private set; } = null!;
    public Config<int> MmKasanWatchpoint { get; private set; } = null!;
    public Config<bool> MmKasanDisableNullPointerCheck { get; private set; } = null!;
    public Config<bool> MmKasanDisableReadsCheck { get; private set; } = null!;
    public Config<bool> MmKasanDisableWritesCheck { get; private set; } = null!;
    public Config<bool> MmKasanDisableReadPanic { get; private set; } = null!;
    public Config<bool> MmKasanDisableWritePanic { get; private set; } = null!;
    public Config<bool> MmKasanSkipZeroTags { get; private set; } = null!;
    public Config<bool> MmKasanGlobal { get; private set; } = null!;
    public Config<int> MmKasanGlobalAlign { get; private set; } = null!;

    internal KasanMenu()
    {
        MmKasan = this.Config<bool>("MM_KASAN")
            .Prompt("Kernel Address Sanitizer")
            .Default(false)
            .Help("KASan is a fast compiler-based tool for detecting memory\nbugs in native code. After turn on this option, Please\nadd -fsanitize=kernel-address to CFLAGS/CXXFLAGS too.");

        MmKasanInstrument = this.Config<bool>("MM_KASAN_INSTRUMENT");

        if (MmKasan.Value)
        {
            SelectedKAsanMode = this.Choice<KAsanMode>(choice =>
            {
                choice.Prompt("KAsan Mode");
                choice.Default(KAsanMode.Generic);

                choice.Option(KAsanMode.None, "MM_KASAN_NONE", "KAsan disable")
                    .Help("Disable KASan check");

                choice.Option(KAsanMode.Generic, "MM_KASAN_GENERIC", "KAsan generic mode")
                    .Help("KASan generic mode that does not require hardware support at all");
                if (choice.Is(KAsanMode.Generic))
                {
                    Symbols.MmKasanInstrument.Value = true;
                }

                choice.Option(KAsanMode.SwTags, "MM_KASAN_SW_TAGS", "KAsan softtags tags")
                    .Help("KAsan based on software tags");
                if (choice.Is(KAsanMode.SwTags))
                {
                    if (Symbols.ArchArm64.Value)
                    {
                        Symbols.Arm64Tbi.Value = true;
                    }
                    Symbols.MmKasanInstrument.Value = true;
                }

                choice.Option(KAsanMode.HwTags, "MM_KASAN_HW_TAGS", "KAsan hardware tags")
                    .Help("KAsan based on hardware tags");
                if (choice.Is(KAsanMode.HwTags))
                {
                    if (Symbols.ArchArm64.Value)
                    {
                        Symbols.Arm64Mte.Value = true;
                    }
                }
            });

            if (MmKasanInstrument.Value)
            {
                MmKasanInstrumentAll = this.Config<bool>("MM_KASAN_INSTRUMENT_ALL")
                    .Prompt("Enable KASan for the entire image")
                    .Default(true)
                    .Help("This option activates address sanitizer for the entire image.\nIf you don't enable this option, you have to explicitly specify\n\"-fsanitize=kernel-address\" for the files/directories you want\nto check. Enabling this option will get image size increased\nand performance decreased significantly.");
            }

            MmKasanMarkLocation = this.Config<string>("MM_KASAN_MARK_LOCATION")
                .Prompt("Kasan's mark storage location")
                .Help("The section where KASan mark is located. It can prevent\nvariables located in non-chip memory, and crashes\ncaused by instrumentation access");

            if (MmKasanInstrument.Value)
            {
                MmKasanRegions = this.Config<int>("MM_KASAN_REGIONS")
                    .Prompt("Kasan region count")
                    .Default(8);

                MmKasanWatchpoint = this.Config<int>("MM_KASAN_WATCHPOINT")
                    .Prompt("Kasan watchpoint maximum number")
                    .Default(0)
                    .Help("The maximum number of watchpoints that can be set by KASan.");

                MmKasanDisableNullPointerCheck = this.Config<bool>("MM_KASAN_DISABLE_NULL_POINTER_CHECK")
                    .Prompt("Disable null pointer access check")
                    .Default(false)
                    .Help("This option enables KASan check null pointer access.");

                MmKasanDisableReadsCheck = this.Config<bool>("MM_KASAN_DISABLE_READS_CHECK")
                    .Prompt("Disable reads check")
                    .Default(false)
                    .Help("This option disables kasan reads check. It speeds up performance\ncompared with default read/write check. Only disable it when you are\nsure there's no need to do so. Or performance is too bad and only focus\non writes check.");

                MmKasanDisableWritesCheck = this.Config<bool>("MM_KASAN_DISABLE_WRITES_CHECK")
                    .Prompt("Disable writes check")
                    .Default(false)
                    .Help("This option disables kasan writes check.");

                MmKasanDisableReadPanic = this.Config<bool>("MM_KASAN_DISABLE_READ_PANIC")
                    .Prompt("Disable panic on kasan read error")
                    .Default(false)
                    .Help("This option disables panic on kasan read error. It will print error info\nand continue to run.");

                MmKasanDisableWritePanic = this.Config<bool>("MM_KASAN_DISABLE_WRITE_PANIC")
                    .Prompt("Disable panic on kasan write error")
                    .Default(false)
                    .Help("This option disables panic on kasan write error. It will print error info\nand continue to run.");

                MmKasanSkipZeroTags = this.Config<bool>("MM_KASAN_SKIP_ZERO_TAGS")
                    .Prompt("Enable skip check zero tags")
                    .Default(static () => Symbols.LibcElf.Value)
                    .Help("This option disables checking for zero tags.");

                if (MmKasanInstrumentAll.Value)
                {
                    MmKasanGlobal = this.Config<bool>("MM_KASAN_GLOBAL")
                        .Prompt("Enable global data check")
                        .Default(false)
                        .Help("This option enables KASan global data check.\nIt's used to extract segments in the linker script.\nTwo new segments need to be created, one being\n\".kasan.unused: { *(.data..LASANLOC*) }\",\nused to eliminate excess data generated.\nOne is \".kasan.global:{\nKEEP ( *(. data.. LASAN0))\nKEEP ( *(. data. rel. local.. LASAN0))\n}\", used to extract data generated by the compiler");
                }

                if (MmKasanGlobal.Value)
                {
                    MmKasanGlobalAlign = this.Config<int>("MM_KASAN_GLOBAL_ALIGN")
                        .Prompt("KASan global alignment")
                        .Default(1)
                        .Help("It is recommended to use 1, 2, 4, 8, 16, 32.\nThe maximum value is 32.");
                }
            }
        }
    }
}
