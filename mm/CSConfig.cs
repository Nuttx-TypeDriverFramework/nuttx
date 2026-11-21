using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Mm;

internal sealed class MmMenu : Menu
{
    public enum HeapManager { DefaultManager, TlsfManager, CustomizeManager }
    public Choice<HeapManager> SelectedHeapManager { get; private set; } = null!;
    public Config<bool> MmUmmCustomizeManager { get; private set; } = null!;
    public Config<bool> MmKernelHeap { get; private set; } = null!;
    public Config<int> MmKernelHeapsize { get; private set; } = null!;
    public Config<int> MmDefaultAlignment { get; private set; } = null!;
    public Config<int> MmNodeGuardsize { get; private set; } = null!;
    public Config<bool> MmSmall { get; private set; } = null!;
    public Config<int> MmRegions { get; private set; } = null!;
    public Config<int> MmMapCountMax { get; private set; } = null!;
    public Config<bool> MmFillAllocations { get; private set; } = null!;
    public Config<int> MmBacktrace { get; private set; } = null!;
    public Config<int> MmBacktraceSkip { get; private set; } = null!;
    public Config<bool> MmBacktraceDefault { get; private set; } = null!;
    public Config<bool> MmBacktraceSeqno { get; private set; } = null!;
    public Config<bool> MmDumpOnFailure { get; private set; } = null!;
    public Config<bool> MmDumpDetailsOnFailure { get; private set; } = null!;
    public Config<bool> MmPanicOnFailure { get; private set; } = null!;
    public Config<int> MmFreeDelaycountMax { get; private set; } = null!;
    public Config<int> MmHeapBiggestCount { get; private set; } = null!;
    public Config<int> MmHeapMempoolThreshold { get; private set; } = null!;
    public Config<bool> MmHeapMempoolWaitRelease { get; private set; } = null!;
    public Config<int> MmHeapMempoolExpandSize { get; private set; } = null!;
    public Config<int> MmHeapMempoolDictionaryExpandSize { get; private set; } = null!;
    public Config<int> MmHeapMempoolChunkSize { get; private set; } = null!;
    public Config<int> MmMinBlksize { get; private set; } = null!;
    public Config<bool> ArchHaveHeap2 { get; private set; } = null!;
    public Config<Hex> Heap2Base { get; private set; } = null!;
    public Config<int> Heap2Size { get; private set; } = null!;
    public Config<bool> Gran { get; private set; } = null!;
    public Config<bool> GranIntr { get; private set; } = null!;
    public Config<bool> DebugGran { get; private set; } = null!;
    public Config<bool> MmPgalloc { get; private set; } = null!;
    public Config<int> MmPgsize { get; private set; } = null!;
    public Config<bool> DebugPgalloc { get; private set; } = null!;
    public Config<bool> MmShm { get; private set; } = null!;
    public Config<bool> MmKmap { get; private set; } = null!;
    public Config<int> MmHeapMempoolBacktraceSkip { get; private set; } = null!;
    public Config<bool> FsProcfsExcludeMempool { get; private set; } = null!;
    public Config<bool> MmUbsan { get; private set; } = null!;
    public Config<bool> MmUbsanAll { get; private set; } = null!;
    public Config<string> MmUbsanOption { get; private set; } = null!;
    public Config<bool> MmUbsanTrapOnError { get; private set; } = null!;
    public Config<bool> MmUbsanDummy { get; private set; } = null!;

    internal MmMenu()
    {
        SelectedHeapManager = this.Choice<HeapManager>(choice =>
        {
            choice.Prompt("Build heap manager");
            choice.Default(HeapManager.DefaultManager);

            choice.Option(HeapManager.DefaultManager, "MM_DEFAULT_MANAGER", "Default heap manager")
                .Help("NuttX original memory manager strategy.");

            choice.Option(HeapManager.TlsfManager, "MM_TLSF_MANAGER", "TLSF heap manager")
                .Help("TLSF memory manager strategy.");

            choice.Option(HeapManager.CustomizeManager, "MM_CUSTOMIZE_MANAGER", "Customized heap manager")
                .Help("Customized memory manager policy. The build will fail\nif the MM heap module not defined by customer.");
        });

        MmUmmCustomizeManager = this.Config<bool>("MM_UMM_CUSTOMIZE_MANAGER")
            .Prompt("Customized heap manager")
            .Default(false)
            .Help("Customized memory manager policy. The build will fail\nif the umm heap module not defined by customer.");

        MmKernelHeap = this.Config<bool>("MM_KERNEL_HEAP")
            .Prompt("Kernel dedicated heap")
            .Default(static () => Symbols.BuildProtected.Value || Symbols.BuildKernel.Value)
            .Help("Under Flat build, this option will enable a separate heap for the kernel.\nBy separating the kernel and userspace heaps, the user is granted more\ncontrol over the heaps placement within the memory hierarchy, which is\nspecially useful for microcontrollers that provide External RAM.\nBesides segregating the kernel and userspace allocations, this feature\ndoes not prevent the userspace from accessing the kernel heap.\n\nAs for Protected and Kernel builds, this feature partitions heap memory\ninto two parts:\n(1) a protected, kernel-mode heap accessible only by the NuttX kernel,\nand (2) an unprotected user-mode heap for use by applications.\nIf you are only interested in protecting the kernel from read access,\nthen this option is not necessary. If you wish to secure the kernel data\nas well, then this option should be selected.\n\nThe kernel heap size that is used is provided a a platform-specific\nup_allocate_kheap() interface.  This configuration setting is made\navailable to that platform specific code.  However, the\nup_allocate_kheap() interface may chose to ignore this setting if it\nhas a more appropriate heap allocation strategy.");

        if (MmKernelHeap.Value)
        {
            MmKernelHeapsize = this.Config<int>("MM_KERNEL_HEAPSIZE")
                .Prompt("Kernel heap size")
                .Default(8192)
                .Help("This is the size of the a protected, kernel-mode heap (in bytes).\nThe remaining of available memory is given to the unprotected\nuser-mode heap.  This value may need to be aligned to units of the\nsize of the smallest memory protection region.");
        }

        MmDefaultAlignment = this.Config<int>("MM_DEFAULT_ALIGNMENT")
            .Prompt("Memory default alignment in bytes")
            .Default(8)
            .Range(static () => RuleValue.From("0"), static () => RuleValue.From("64"))
            .Help("The memory default alignment in bytes, if this value is 0, the real\nmemory default alignment is equal to sizoef(uintptr), if this value\nis not 0, this value must be 2^n and at least sizeof(uintptr).");

        MmNodeGuardsize = this.Config<int>("MM_NODE_GUARDSIZE")
            .Prompt("Memory node guard size")
            .Default(0)
            .Help("After it is enabled, the front and rear nodes will maintain a safety\ndistance of at least CONFIG_MM_NODE_GUARDSIZE.");

        if (SelectedHeapManager.Is(HeapManager.DefaultManager))
        {
            MmSmall = this.Config<bool>("MM_SMALL")
                .Prompt("Small memory model")
                .Default(false)
                .Help("Each memory allocation has a small allocation overhead.  The size\nof that overhead is normally determined by the \"width\" of the\naddress support by the MCU.  MCUs that support 16-bit addressability\nhave smaller overhead than devices that support 32-bit addressability.\nHowever, there are many MCUs that support 32-bit addressability *but*\nhave internal SRAM of size less than or equal to 64Kb.  In this case,\nMM_SMALL can be defined so that those MCUs will also benefit\nfrom the smaller, 16-bit-based allocation overhead.\n\nWARNING:  This selection will also change the alignment of allocated\nmemory.  For example, on ARM memory will have 8-byte alignment by\ndefault.  If MM_SMALL is selected, then allocated memory will have\nonly 4-byte alignment.  This may be important on some platforms where\n64-bit data is in allocated structures and 8-byte alignment is required.");
        }

        MmRegions = this.Config<int>("MM_REGIONS")
            .Prompt("Number of memory regions")
            .Default(1)
            .Help("If the architecture includes multiple, non-contiguous regions of\nmemory to allocate from, this specifies the number of memory regions\nthat the memory manager must handle and enables the API\nmm_addregion(heap, start, end);");

        MmMapCountMax = this.Config<int>("MM_MAP_COUNT_MAX")
            .Prompt("The maximum number of memory map areas for each task")
            .Default(1024)
            .Help("The maximum number of memory map areas for each task.");

        MmFillAllocations = this.Config<bool>("MM_FILL_ALLOCATIONS")
            .Prompt("Fill allocations with debug value")
            .Default(false)
            .Help("Fill all malloc() allocations with MM_ALLOC_MAGIC.\nFill all add_addregion() with MM_INIT_MAGIC.\nFill all free() with MM_FREE_MAGIC.\nThis helps detecting uninitialized variable errors.");

        MmBacktrace = this.Config<int>("MM_BACKTRACE")
            .Prompt("The depth of backtrace")
            .Default(-1)
            .Help("Config the depth of backtrace in memory block by specified this\nconfig: disable backtrace by -1, only record pid info by zero and\nenable record backtrace info by 8(fixed depth).");

        if (Symbols.MmBacktrace.Raw > RuleValue.From("0"))
        {
            MmBacktraceSkip = this.Config<int>("MM_BACKTRACE_SKIP")
                .Prompt("The skip depth of backtrace")
                .Default(3);
        }

        if (Symbols.MmBacktrace.Raw > RuleValue.From("0"))
        {
            MmBacktraceDefault = this.Config<bool>("MM_BACKTRACE_DEFAULT")
                .Prompt("Enable the backtrace record by default")
                .Default(false);
        }

        if (Symbols.MmBacktrace.Raw >= RuleValue.From("0"))
        {
            MmBacktraceSeqno = this.Config<bool>("MM_BACKTRACE_SEQNO")
                .Prompt("Record sequence number in memory block")
                .Default(true);
        }

        if (Symbols.DebugMm.Value)
        {
            MmDumpOnFailure = this.Config<bool>("MM_DUMP_ON_FAILURE")
                .Prompt("Dump heap info on allocation failure")
                .Default(false);
        }

        if (MmDumpOnFailure.Value)
        {
            MmDumpDetailsOnFailure = this.Config<bool>("MM_DUMP_DETAILS_ON_FAILURE")
                .Prompt("Dump all used memory blocks on allocation failure")
                .Default(false);
        }

        if (Symbols.DebugMm.Value)
        {
            MmPanicOnFailure = this.Config<bool>("MM_PANIC_ON_FAILURE")
                .Prompt("Panic on allocation failure")
                .Default(false);
        }

        MmFreeDelaycountMax = this.Config<int>("MM_FREE_DELAYCOUNT_MAX")
            .Prompt("Maximum memory nodes can be delayed to free")
            .Default(0)
            .Help("Set to 0 to disable the delayed free mechanism. Otherwise,\nthe value decides the maximum number of memory nodes that\nwill be delayed to free.");

        MmHeapBiggestCount = this.Config<int>("MM_HEAP_BIGGEST_COUNT")
            .Prompt("The largest malloc element dump count")
            .Default(30)
            .Help("The dump support for largest allocated memory.\nIf too big, should take care of stack usage.\nDefine 0 to disable largest allocated element dump feature.");

        MmHeapMempoolThreshold = this.Config<int>("MM_HEAP_MEMPOOL_THRESHOLD")
            .Prompt("Threshold for malloc size to use multi-level mempool")
            .Default(-1)
            .Help("If the size of the memory requested by the user is less\nthan the threshold, the memory will be requested from the\nmultiple mempool by default.\n > 0 Enable pool feature, and set umm/kmm pool threshold size.\n== 0 Enable pool feature, but disable the umm/kmm pool function.\n < 0 Disable pool feature.");

        if (Symbols.MmHeapMempoolThreshold.Raw > RuleValue.From("0"))
        {
            MmHeapMempoolWaitRelease = this.Config<bool>("MM_HEAP_MEMPOOL_WAIT_RELEASE")
                .Prompt("If wait for other tasks to release memory")
                .Default(false)
                .Help("If the macro is set to true, when the memory pool fails to allocate\navailable memory, the current task will block and wait for other tasks\nto release memory. Once memory is released by other tasks, the blocked\ntask will be awakened and re-attempt to allocate memory from\nthe memory pool.");

            MmHeapMempoolExpandSize = this.Config<int>("MM_HEAP_MEMPOOL_EXPAND_SIZE")
                .Prompt("The expand size for each mempool in multiple mempool")
                .Default(4096)
                .Help("This size describes the size of each expansion of each memory\npool with insufficient memory in the multi-level memory pool.");

            MmHeapMempoolDictionaryExpandSize = this.Config<int>("MM_HEAP_MEMPOOL_DICTIONARY_EXPAND_SIZE")
                .Prompt("The expand size for multiple mempool's dictionary")
                .Default(static () => Symbols.MmHeapMempoolExpandSize.Raw)
                .Help("This size describes the multiple mempool dictionary expand.");

            MmHeapMempoolChunkSize = this.Config<int>("MM_HEAP_MEMPOOL_CHUNK_SIZE")
                .Prompt("The multiples pool chunk size")
                .Default(0)
                .Help("This size describes the multiple mempool chunk size.");

            MmMinBlksize = this.Config<int>("MM_MIN_BLKSIZE")
                .Prompt("Minimum memory block size")
                .Default(0)
                .Help("Users can configure the minimum memory block size as needed");
        }

        ArchHaveHeap2 = this.Config<bool>("ARCH_HAVE_HEAP2")
            .Default(false);

        if (ArchHaveHeap2.Value)
        {
            Heap2Base = this.Config<Hex>("HEAP2_BASE")
                .Prompt("Start address of second user heap region")
                .Default(static () => RuleValue.From("0x00000000"))
                .Help("The base address of the second heap region.");

            Heap2Size = this.Config<int>("HEAP2_SIZE")
                .Prompt("Size of the second user heap region")
                .Default(0)
                .Help("The size of the second heap region.");
        }

        Gran = this.Config<bool>("GRAN")
            .Prompt("Enable Granule Allocator")
            .Default(false)
            .Help("Enable granule allocator support.  Allocations will be aligned to the\ngranule size; allocations will be in units of the granule size.\nLarger granules will give better performance and less overhead but\nmore losses of memory due to alignment and quantization waste.\n\nNOTE: The current implementation also restricts the maximum\nallocation size to 32 granules.  That restriction could be\neliminated with some additional coding effort.");

        if (Gran.Value)
        {
            GranIntr = this.Config<bool>("GRAN_INTR")
                .Prompt("Interrupt level support")
                .Default(false)
                .Help("Normally mutual exclusive access to granule allocator data is assured\nusing a semaphore.  If this option is set then, instead, mutual\nexclusion logic will disable interrupts.  While this options is more\ninvasive to system performance, it will also support use of the granule\nallocator from interrupt level logic.");

            if (Symbols.DebugFeatures.Value)
            {
                DebugGran = this.Config<bool>("DEBUG_GRAN")
                    .Prompt("Granule Allocator Debug")
                    .Default(false)
                    .Help("Just like DEBUG_MM, but only generates output from the gran\nallocation logic.");
            }
        }

        if (Symbols.ArchUseMmu.Value)
        {
            MmPgalloc = this.Config<bool>("MM_PGALLOC")
                .Prompt("Enable Page Allocator")
                .Default(false)
                .Help("Enable support for a MMU physical page allocator based on the\ngranule allocator.");
            if (Symbols.MmPgalloc.Value)
            {
                Symbols.Gran.Value = true;
            }
        }

        MmPgsize = this.Config<int>("MM_PGSIZE")
            .Prompt("Page Size")
            .Default(4096)
            .Help("The MMU page size.  Must be one of {1024, 2048, 4096, 8192, or\n16384}.  This is easily extensible, but only those values are\ncurrently support.");

        if (Symbols.DebugFeatures.Value)
        {
            DebugPgalloc = this.Config<bool>("DEBUG_PGALLOC")
                .Prompt("Page Allocator Debug")
                .Default(false)
                .Help("Just like DEBUG_MM, but only generates output from the page\nallocation logic.");
        }

        if (MmPgalloc.Value && Symbols.BuildKernel.Value)
        {
            MmShm = this.Config<bool>("MM_SHM")
                .Prompt("Shared memory support")
                .Default(false)
                .Help("Build support for mapping physical memory to user-space via\nshared memory interfaces like shmget(), shmat(), shmctl(),\netc, or device mapping interfaces like vm_map_region() etc.");
            if (Symbols.MmShm.Value)
            {
                Symbols.ArchVmaMapping.Value = true;
            }
        }

        if (MmPgalloc.Value && Symbols.BuildKernel.Value)
        {
            MmKmap = this.Config<bool>("MM_KMAP")
                .Prompt("Support for dynamic kernel virtual mappings")
                .Default(false)
                .Help("Build support for dynamically mapping pages from the page pool into\nkernel virtual memory. This includes pages that are already mapped\nfor user.");
            if (Symbols.MmKmap.Value)
            {
                Symbols.ArchKvmaMapping.Value = true;
            }
        }

        if (Symbols.MmBacktrace.Raw > RuleValue.From("0"))
        {
            MmHeapMempoolBacktraceSkip = this.Config<int>("MM_HEAP_MEMPOOL_BACKTRACE_SKIP")
                .Prompt("The skip depth of backtrace for mempool")
                .Default(6)
                .Help("This number is the skipped backtrace depth for mempool.");
        }

        if (Symbols.FsProcfs.Raw & Symbols.MmHeapMempoolThreshold.Raw > RuleValue.From("0"))
        {
            FsProcfsExcludeMempool = this.Config<bool>("FS_PROCFS_EXCLUDE_MEMPOOL")
                .Prompt("Exclude mempool from procfs")
                .Default(static () => Symbols.DefaultSmall.Value);
        }

        this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Mm.Kasan.KasanMenu>();

        MmUbsan = this.Config<bool>("MM_UBSAN")
            .Prompt("Undefined Behavior Sanitizer")
            .Default(false)
            .Help("UBSan is a fast undefined behavior detector. UBSan modifies\nthe program at compile-time to catch various kinds of\nundefined behavior during program execution");

        if (MmUbsan.Value)
        {
            MmUbsanAll = this.Config<bool>("MM_UBSAN_ALL")
                .Prompt("Enable UBSan for the entire image")
                .Default(true)
                .Help("This option activates UBSan instrumentation for the\nentire image. If you don't enable this option, you have to\nexplicitly specify \"-fsanitize=undefined\" for\nthe files/directories you want to check. Enabling this option\nwill get image size increased and performance decreased\nsignificantly.");

            MmUbsanOption = this.Config<string>("MM_UBSAN_OPTION")
                .Prompt("UBSan options")
                .Default("-fsanitize=undefined")
                .Help("This option activates specified UBSan instrumentation. Please\nrefer to https://clang.llvm.org/docs/UndefinedBehaviorSanitizer.html\nfor available options.");

            MmUbsanTrapOnError = this.Config<bool>("MM_UBSAN_TRAP_ON_ERROR")
                .Prompt("Enable UBSan trap on error to crash immediately")
                .Default(false)
                .Help("The undefined instruction trap should cause your program to crash,\nsave the code space significantly.");

            MmUbsanDummy = this.Config<bool>("MM_UBSAN_DUMMY")
                .Prompt("Bypass Undefined Behaviour Sanitizer Runtime Actions")
                .Default(false)
                .Help("Allow to compile with UBSAN enabled but disables runtime actions.");
        }

        this.Include<global::Nuttx.ConfigDescriptions.Nuttx.Mm.Iob.IobMenu>();
    }
}
