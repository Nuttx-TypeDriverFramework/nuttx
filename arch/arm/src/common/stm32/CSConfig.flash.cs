using CSConfig.Runtime;

namespace Nuttx.ConfigDescriptions.Nuttx.Arch.Arm.Src.Common.Stm32;

internal sealed class Stm32FlashMenu : Menu
{
    public enum OverrideFlashSizeDesignator { Default, Value6, Value8, B, C, C320, E, G, I, Y }
    public Config<bool> Stm32FlashConfigDefault { get; private set; } = null!;
    public Config<bool> Stm32FlashConfig4 { get; private set; } = null!;
    public Config<bool> Stm32FlashConfig6 { get; private set; } = null!;
    public Config<bool> Stm32FlashConfig8 { get; private set; } = null!;
    public Config<bool> Stm32FlashConfigB { get; private set; } = null!;
    public Config<bool> Stm32FlashConfigC { get; private set; } = null!;
    public Config<bool> Stm32FlashConfigC320 { get; private set; } = null!;
    public Config<bool> Stm32FlashConfigD { get; private set; } = null!;
    public Config<bool> Stm32FlashConfigE { get; private set; } = null!;
    public Config<bool> Stm32FlashConfigF { get; private set; } = null!;
    public Config<bool> Stm32FlashConfigG { get; private set; } = null!;
    public Config<bool> Stm32FlashConfigI { get; private set; } = null!;
    public Config<bool> Stm32FlashConfigY { get; private set; } = null!;
    public Config<bool> Stm32FlashConfigZ { get; private set; } = null!;
    public Config<bool> Stm32FlashOverride { get; private set; } = null!;
    public Choice<OverrideFlashSizeDesignator> SelectedOverrideFlashSizeDesignator { get; private set; } = null!;
    public Config<bool> Stm32FlashArtAccelerator { get; private set; } = null!;
    public Config<bool> Stm32FlashPrefetch { get; private set; } = null!;
    public Config<bool> Stm32FlashWorkaroundDataCacheCorruptionOnRww { get; private set; } = null!;
    public Config<bool> Stm32Progmem { get; private set; } = null!;
    public Config<bool> Stm32FlashIcache { get; private set; } = null!;
    public Config<bool> Stm32FlashDcache { get; private set; } = null!;

    internal Stm32FlashMenu()
    {
        Stm32FlashConfigDefault = this.Config<bool>("STM32_FLASH_CONFIG_DEFAULT")
            .Prompt("Default or device-derived flash size")
            .Default(false);

        Stm32FlashConfig4 = this.Config<bool>("STM32_FLASH_CONFIG_4")
            .Prompt("Flash size designator 4, 16 KiB")
            .Default(false);

        Stm32FlashConfig6 = this.Config<bool>("STM32_FLASH_CONFIG_6")
            .Prompt("Flash size designator 6, 32 KiB")
            .Default(false);

        Stm32FlashConfig8 = this.Config<bool>("STM32_FLASH_CONFIG_8")
            .Prompt("Flash size designator 8, 64 KiB")
            .Default(false);

        Stm32FlashConfigB = this.Config<bool>("STM32_FLASH_CONFIG_B")
            .Prompt("Flash size designator B, 128 KiB")
            .Default(false);

        Stm32FlashConfigC = this.Config<bool>("STM32_FLASH_CONFIG_C")
            .Prompt("Flash size designator C, 256 KiB")
            .Default(false);

        Stm32FlashConfigC320 = this.Config<bool>("STM32_FLASH_CONFIG_C_320")
            .Prompt("STM32WB flash size designator C, 320 KiB variant")
            .Default(false);

        Stm32FlashConfigD = this.Config<bool>("STM32_FLASH_CONFIG_D")
            .Prompt("Flash size designator D, 384 KiB")
            .Default(false);

        Stm32FlashConfigE = this.Config<bool>("STM32_FLASH_CONFIG_E")
            .Prompt("Flash size designator E, 512 KiB")
            .Default(false);

        Stm32FlashConfigF = this.Config<bool>("STM32_FLASH_CONFIG_F")
            .Prompt("Flash size designator F, 768 KiB")
            .Default(false);

        Stm32FlashConfigG = this.Config<bool>("STM32_FLASH_CONFIG_G")
            .Prompt("Flash size designator G, 1024 KiB")
            .Default(false);

        Stm32FlashConfigI = this.Config<bool>("STM32_FLASH_CONFIG_I")
            .Prompt("Flash size designator I, 2048 KiB")
            .Default(false);

        Stm32FlashConfigY = this.Config<bool>("STM32_FLASH_CONFIG_Y")
            .Prompt("Flash size designator Y, 640 KiB")
            .Default(false);

        Stm32FlashConfigZ = this.Config<bool>("STM32_FLASH_CONFIG_Z")
            .Prompt("Legacy STM32 flash size designator Z")
            .Default(false);

        Stm32FlashOverride = this.Config<bool>("STM32_FLASH_OVERRIDE")
            .Prompt("Override Flash Designator", when: static () => Symbols.ArchChipStm32g0.Value || Symbols.ArchChipStm32c0.Value)
            .Default(true, when: static () => Symbols.ArchChipStm32f7.Value || Symbols.Stm32CommonF7H7H5.Value)
            .Default(true, when: static () => Symbols.Stm32CommonL4H5L5U5.Value || Symbols.ArchChipStm32wb.Value)
            .Default(true, when: static () => Symbols.ArchChipStm32wl5.Value)
            .Default(false);

        if (Stm32FlashOverride.Value)
        {
            SelectedOverrideFlashSizeDesignator = this.Choice<OverrideFlashSizeDesignator>(choice =>
            {
                choice.Prompt("Override Flash Size Designator");
                choice.Default(OverrideFlashSizeDesignator.Default);
                choice.Help("STM32 parts numbering ends with a number or letter that designates\nthe internal FLASH size.  Select \"Default\" to use the size from\nthe selected chip.  Select another designator only when the part\nvariant differs from the listed chip selection.");

                choice.Option(OverrideFlashSizeDesignator.Default, "STM32_FLASH_OVERRIDE_DEFAULT", "Default");

                choice.Option(OverrideFlashSizeDesignator.Value6, "STM32_FLASH_OVERRIDE_6", "6 32KiB");

                choice.Option(OverrideFlashSizeDesignator.Value8, "STM32_FLASH_OVERRIDE_8", "8 64KiB");

                choice.Option(OverrideFlashSizeDesignator.B, "STM32_FLASH_OVERRIDE_B", "B 128KiB");

                choice.Option(OverrideFlashSizeDesignator.C, "STM32_FLASH_OVERRIDE_C", "C 256KiB");

                choice.Option(OverrideFlashSizeDesignator.C320, "STM32_FLASH_OVERRIDE_C_320", "C 320KiB");

                choice.Option(OverrideFlashSizeDesignator.E, "STM32_FLASH_OVERRIDE_E", "E 512KiB");

                choice.Option(OverrideFlashSizeDesignator.G, "STM32_FLASH_OVERRIDE_G", "G 1024KiB");

                choice.Option(OverrideFlashSizeDesignator.I, "STM32_FLASH_OVERRIDE_I", "I 2048KiB");

                choice.Option(OverrideFlashSizeDesignator.Y, "STM32_FLASH_OVERRIDE_Y", "Y 640KiB");
            });
        }

        if (Symbols.Stm32HaveFlashArtAccelerator.Value)
        {
            Stm32FlashArtAccelerator = this.Config<bool>("STM32_FLASH_ART_ACCELERATOR")
                .Prompt("Flash ART Accelerator")
                .Default(false)
                .Help("ART Accelerator on the flash memory ITCM interface accelerates code execution\nwith a system of instruction prefetch and cache lines.\n\nEnable if code and/or read-only data is accessed through ITCM bus instead of\nAXIM bus.");
        }

        if (Symbols.Stm32Stm32f20xx.Value || Symbols.Stm32Stm32f4xxx.Value || Symbols.Stm32CommonL4H5L5U5.Value || Symbols.ArchChipStm32wb.Value)
        {
            Stm32FlashPrefetch = this.Config<bool>("STM32_FLASH_PREFETCH")
                .Prompt("Enable FLASH Pre-fetch")
                .Default(static () => Symbols.Stm32Stm32f427.Value || Symbols.Stm32Stm32f429.Value || Symbols.Stm32Stm32f446.Value)
                .Default(true)
                .Help("Enable FLASH prefetch in F2 and F4 parts (FLASH pre-fetch is always enabled\non F1 parts).  Some early revisions of F4 parts do not support FLASH pre-fetch\nproperly and enabling this option may interfere with ADC accuracy.");
        }

        if (Symbols.Stm32FlashDcache.Value && (Symbols.Stm32Stm32f20xx.Value || Symbols.Stm32Stm32f4xxx.Value || Symbols.ArchChipStm32l4.Value && (Symbols.Stm32Stm32l4x5.Value || Symbols.Stm32Stm32l4x6.Value || Symbols.Stm32Stm32l4xr.Value)))
        {
            Stm32FlashWorkaroundDataCacheCorruptionOnRww = this.Config<bool>("STM32_FLASH_WORKAROUND_DATA_CACHE_CORRUPTION_ON_RWW")
                .Prompt("Workaround for FLASH data cache corruption")
                .Help("Enable the workaround to fix flash data cache corruption when reading\nfrom one flash bank while writing on other flash bank.  See your STM32\nerrata to check if your STM32 is affected by this problem.");
        }

        if (Symbols.Stm32CommonF0L0G0C0.Value && Symbols.ArchHaveProgmem.Value || Symbols.Stm32CommonF7H7H5.Value)
        {
            Stm32Progmem = this.Config<bool>("STM32_PROGMEM")
                .Prompt("Flash PROGMEM support")
                .Help("Add progmem support, start block and end block options are provided to\nobtain a uniform flash memory mapping.");
            if (Symbols.Stm32Progmem.Value)
            {
                if (Symbols.Stm32CommonF0L0G0C0.Value && Symbols.ArchHaveProgmem.Value)
                {
                    Symbols.Mtd.Value = true;
                }
                if (Symbols.Stm32CommonF0L0G0C0.Value && Symbols.ArchHaveProgmem.Value)
                {
                    Symbols.MtdProgmem.Value = true;
                }
            }
        }

        if (Symbols.Stm32HaveFlashIcache.Value)
        {
            Stm32FlashIcache = this.Config<bool>("STM32_FLASH_ICACHE")
                .Prompt("Enable FLASH Instruction Cache")
                .Default(true)
                .Help("Enable the FLASH instruction cache.");
        }

        if (Symbols.Stm32HaveFlashDcache.Value)
        {
            Stm32FlashDcache = this.Config<bool>("STM32_FLASH_DCACHE")
                .Prompt("Enable FLASH Data Cache")
                .Default(true)
                .Help("Enable the FLASH data cache.");
        }
    }
}
