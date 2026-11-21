using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Arch.Arm.Src.Common.Stm32;

internal sealed class Stm32MemoryMenu : Menu
{
    public Config<bool> Stm32Sram5Heap { get; private set; } = null!;
    public Config<bool> Stm32ExternalRam { get; private set; } = null!;
    public Config<int> Stm32BbsramFiles { get; private set; } = null!;
    public Config<bool> Stm32SaveCrashdump { get; private set; } = null!;
    public Config<bool> Stm32Dtcmexclude { get; private set; } = null!;
    public Config<bool> Stm32DtcmProcfs { get; private set; } = null!;
    public Config<bool> Stm32Sram2Heap { get; private set; } = null!;
    public Config<bool> Stm32Sram2Init { get; private set; } = null!;
    public Config<bool> Stm32Sram3Heap { get; private set; } = null!;
    public Config<bool> Stm32Ccmexclude { get; private set; } = null!;
    public Config<bool> Stm32CcmProcfs { get; private set; } = null!;
    public Config<bool> Stm32Sram2aHeap { get; private set; } = null!;
    public Config<int> Stm32Sram2aUserBaseOffset { get; private set; } = null!;
    public Config<int> Stm32Sram2aUserSize { get; private set; } = null!;
    public Config<bool> Stm32Sram2aInit { get; private set; } = null!;
    public Config<bool> Stm32Sram2bHeap { get; private set; } = null!;
    public Config<int> Stm32Sram2bUserSize { get; private set; } = null!;
    public Config<bool> Stm32Sram2bInit { get; private set; } = null!;

    internal Stm32MemoryMenu()
    {
        if (Symbols.Stm32Sram5.Value)
        {
            Stm32Sram5Heap = this.Config<bool>("STM32_SRAM5_HEAP")
                .Prompt("SRAM5 is used for heap")
                .Default(false);
        }

        if (Symbols.Stm32Fsmc.Value || Symbols.Stm32Fmc.Value)
        {
            Stm32ExternalRam = this.Config<bool>("STM32_EXTERNAL_RAM")
                .Prompt("External RAM on FSMC/FMC")
                .Help("In addition to internal SRAM, external RAM may be available through the FSMC/FMC.");
            if (Symbols.Stm32ExternalRam.Value)
            {
                Symbols.ArchHaveHeap2.Value = true;
            }
        }

        if (Symbols.Stm32Bbsram.Value)
        {
            Stm32BbsramFiles = this.Config<int>("STM32_BBSRAM_FILES")
                .Prompt("Max Files to support in BBSRAM")
                .Default(4);
        }

        if (Symbols.Stm32Bbsram.Value)
        {
            Stm32SaveCrashdump = this.Config<bool>("STM32_SAVE_CRASHDUMP")
                .Prompt("Enable Saving Panic to BBSRAM");
        }

        if (Symbols.Armv7mHaveDtcm.Value)
        {
            Stm32Dtcmexclude = this.Config<bool>("STM32_DTCMEXCLUDE")
                .Prompt("Exclude DTCM SRAM from the heap")
                .Default(static () => Symbols.LibcArchElf.Value)
                .Help("Exclude DTCM SRAM from the HEAP because it appears to be impossible\nto execute ELF modules from DTCM RAM (REVISIT!).");
        }

        if (Symbols.Armv7mDtcm.Value && Symbols.FsProcfs.Value)
        {
            Stm32DtcmProcfs = this.Config<bool>("STM32_DTCM_PROCFS")
                .Prompt("DTCM SRAM PROCFS support")
                .Help("Select to build in support for /proc/dtcm.  Reading from /proc/dtcm\nwill provide statistics about DTCM memory use similar to what you\nwould get from mallinfo() for the user heap.");
        }

        if (Symbols.Stm32CommonSram2Options.Value)
        {
            Stm32Sram2Heap = this.Config<bool>("STM32_SRAM2_HEAP")
                .Prompt("SRAM2 is used for heap")
                .Help("The STM32L4 SRAM2 region has special properties (power, protection, parity)\nwhich may be used by the application for special purposes.  But if these\nspecial properties are not needed, it may be instead added to the heap for\nuse by malloc().\nNOTE: you must also select an appropriate number of memory regions in the\n'Memory Management' section.");
            if (Symbols.Stm32Sram2Heap.Value)
            {
                if (!Symbols.ArchChipStm32u5.Value || Symbols.Stm32Sram2.Value)
                {
                    Symbols.Stm32Sram2Init.Value = true;
                }
            }
        }

        if (Symbols.Stm32CommonSram2Options.Value)
        {
            Stm32Sram2Init = this.Config<bool>("STM32_SRAM2_INIT")
                .Prompt("SRAM2 is initialized to zero")
                .Help("The STM32L4 SRAM2 region has parity checking.  However, when the system\npowers on, the memory is in an unknown state, and reads from uninitialized\nmemory can trigger parity faults from the random data.  This can be\navoided by first writing to all locations to force the parity into a valid\nstate.\nHowever, if the SRAM2 is being used for it's battery-backed capability,\nthis may be undesirable (because it will destroy the contents).  In that\ncase, the board should handle the initialization itself at the appropriate\ntime.");
        }

        if (Symbols.Stm32Sram3.Value)
        {
            Stm32Sram3Heap = this.Config<bool>("STM32_SRAM3_HEAP")
                .Prompt("SRAM3 is used for heap")
                .Default(true, when: static () => Symbols.ArchChipStm32l4.Value && Symbols.Stm32Stm32l4xr.Value)
                .Help("Add the STM32L4 SRAM3 to the heap for use by malloc().\nNOTE: you must also select an appropriate number of memory regions in the\n'Memory Management' section.");
        }

        if (Symbols.Stm32HaveCcm.Value)
        {
            Stm32Ccmexclude = this.Config<bool>("STM32_CCMEXCLUDE")
                .Prompt("Exclude CCM SRAM from the heap")
                .Default(static () => Symbols.ArchDma.Value || Symbols.LibcArchElf.Value)
                .Help("Exclude CCM SRAM from the HEAP because (1) it cannot be used for DMA\nand (2) it appears to be impossible to execute ELF modules from CCM\nRAM.");
        }

        if (!Symbols.DisableMountpoint.Value && Symbols.FsProcfs.Value && Symbols.FsProcfsRegister.Value)
        {
            Stm32CcmProcfs = this.Config<bool>("STM32_CCM_PROCFS")
                .Prompt("CCM PROCFS support")
                .Default(false)
                .Help("Select to build in support for /proc/ccm.  Reading from /proc/ccm\nwill provide statistics about CCM memory use similar to what you\nwould get from mallinfo() for the user heap.");
        }

        if (Symbols.Stm32HaveSram2a.Value || Symbols.Stm32HaveSram2b.Value)
        {
            this.Comment("STM32WB SRAM2a and SRAM2b Options");
        }

        if (Symbols.Stm32HaveSram2a.Value)
        {
            Stm32Sram2aHeap = this.Config<bool>("STM32_SRAM2A_HEAP")
                .Prompt("SRAM2a is used for heap")
                .Default(false);
        }

        if (Stm32Sram2aHeap.Value)
        {
            Stm32Sram2aUserBaseOffset = this.Config<int>("STM32_SRAM2A_USER_BASE_OFFSET")
                .Prompt("SRAM2a user application base offset")
                .Default(2048)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("32768"))
                .Help("The beginning part of the SRAM2a memory can be used by RF stack.  The\navailable space for the user application can be obtained from the\nrelease notes for STM32WB coprocessor wireless binaries.");
        }

        if (Stm32Sram2aHeap.Value)
        {
            Stm32Sram2aUserSize = this.Config<int>("STM32_SRAM2A_USER_SIZE")
                .Prompt("SRAM2a user application size")
                .Default(8192)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("32768"))
                .Help("The ending part of the SRAM2a memory contains a secure section, which\ncannot be read nor written by CPU1.  The secure start address for the\nSRAM2a memory can be read from the SBRSA option byte.  When CPU2 update\nsupport required, there must be some free sectors just below the secure\nmemory to support CPU2 firmware updates requiring more sectors to be\nsecure.");
        }

        if (Stm32Sram2aHeap.Value)
        {
            Stm32Sram2aInit = this.Config<bool>("STM32_SRAM2A_INIT")
                .Prompt("SRAM2a is initialized to zero")
                .Default(true)
                .Help("The STM32WB SRAM2a region has parity checking.  However, when the system\npowers on, the memory is in an unknown state, and reads from uninitialized\nmemory can trigger parity faults from the random data.  This can be\navoided by first writing to all locations to force the parity into a valid\nstate.\nHowever, if the SRAM2a is being retained in Standby mode, this may be\nundesirable (because it will destroy the contents).  In that case, the board\nshould handle the initialization itself at the appropriate time.");
        }

        if (Symbols.Stm32HaveSram2b.Value)
        {
            Stm32Sram2bHeap = this.Config<bool>("STM32_SRAM2B_HEAP")
                .Prompt("SRAM2b is used for heap")
                .Default(false);
        }

        if (Stm32Sram2bHeap.Value)
        {
            Stm32Sram2bUserSize = this.Config<int>("STM32_SRAM2B_USER_SIZE")
                .Prompt("SRAM2b user application size")
                .Default(32768)
                .Range(static () => RuleValue.From("0"), static () => RuleValue.From("32768"))
                .Help("For any CPU2 firmware supporting the BLE protocol the ending part of\nthe SRAM2b memory contains a secure section, which cannot be read nor\nwritten by CPU1.  The secure start address for the SRAM2b memory can be\nread from the SNBRSA option byte. When CPU2 update support required,\nthere must be some free sectors just below the secure memory to support\nCPU2 firmware updates requiring more sectors to be secure.  The SRAM2b\nmemory is all secure for any CPU2 firmware supporting the Thread protocol.");
        }

        if (Stm32Sram2bHeap.Value)
        {
            Stm32Sram2bInit = this.Config<bool>("STM32_SRAM2B_INIT")
                .Prompt("SRAM2b is initialized to zero")
                .Default(true)
                .Help("The STM32WB SRAM2b region has parity checking.  However, when the system\npowers on, the memory is in an unknown state, and reads from uninitialized\nmemory can trigger parity faults from the random data.  This can be\navoided by first writing to all locations to force the parity into a valid\nstate.");
        }
    }
}
