
SDRAM_START = 0xC0000000;
SDRAM_SIZE = 64M;
SDRAM_END = SDRAM_START + SDRAM_SIZE - 1;

INTERNAL_FLASH_START = 0x08000000;
INTERNAL_FLASH_SIZE = 1M;
INTERNAL_FLASH_END = INTERNAL_FLASH_START + INTERNAL_FLASH_SIZE - 1;

ICS_NATIVEAOT_USER_IMAGE_START = SDRAM_START + 0x1000;

USER_RAM_START = SDRAM_START + 24M ;
USER_RAM_SIZE = 40M  ;
USER_RAM_END = USER_RAM_START + USER_RAM_SIZE - 1 ;


OUTPUT_ARCH(arm)
EXTERN(_vectors)
ENTRY(start)

SECTIONS
{


    .text :
    {
        _stext = ABSOLUTE(.);
        KEEP(*(.userspace))
        *(.vectors)
        . = ALIGN(2K);
        KEEP(*(.text.ics_loader_thunks))
        . = ALIGN(2K);
        *(.text .text.*)

       
        *(.fixup)
        *(.gnu.warning)
        *(.rodata .rodata.*)
        *(.gnu.linkonce.t.*)
        *(.glue_7)
        *(.glue_7t)
        *(.got)
        *(.gcc_except_table)
        *(.gnu.linkonce.r.*)

        . = ALIGN(4);
    } > flash

    .preinit_array     :
    {
        . = ALIGN(4);
        PROVIDE_HIDDEN (__preinit_array_start = .);
        KEEP (*(.preinit_array*))
        PROVIDE_HIDDEN (__preinit_array_end = .);
        . = ALIGN(4);
    } >flash
    
    .init_section :
    {
        _sinit = ABSOLUTE(.);
        KEEP(*(SORT_BY_INIT_PRIORITY(.init_array.*) SORT_BY_INIT_PRIORITY(.ctors.*)))
        KEEP(*(.init_array EXCLUDE_FILE(*crtbegin.o *crtbegin?.o *crtend.o *crtend?.o) .ctors))
        _einit = ABSOLUTE(.);
    } > flash

    .fini_array :
    {
        . = ALIGN(4);
        PROVIDE_HIDDEN (__fini_array_start = .);
        KEEP (*(SORT(.fini_array.*)))
        KEEP (*(.fini_array*))
        PROVIDE_HIDDEN (__fini_array_end = .);
        . = ALIGN(4);
    } >flash

    .tdata : {
        _stdata = ABSOLUTE(.);
        *(.tdata .tdata.* .gnu.linkonce.td.*);
        _etdata = ABSOLUTE(.);
    } > flash

    .tbss : {
        _stbss = ABSOLUTE(.);
        *(.tbss .tbss.* .gnu.linkonce.tb.* .tcommon);
        _etbss = ABSOLUTE(.);
    } > flash

    .ARM.extab :
    {
        
          __extab_managedcode_start = ABSOLUTE(.);
        /* *(.ARM.extab__managedcode*) */
         *(.ARM.extab* .gnu.linkonce.armextab.*)
         __extab_managedcode_end = ABSOLUTE(.);
         
    } > flash

   
    .ARM.exidx :
    {
       
         __exidx_start = ABSOLUTE(.);
         __exidx_managedcode_start = ABSOLUTE(.);
         /* *(.ARM.exidx__managedcode*) */
          *(.ARM.exidx* .gnu.linkonce.armexidx.*)
         __exidx_managedcode_end = ABSOLUTE(.);
         __exidx_end = ABSOLUTE(.);
         
        
    } > flash
    
     _etext = ABSOLUTE(.);

    

    /*
     * NativeAOT ABI compatibility sections:
     * 固定 SDK 依赖的符号地址，避免跨版本 ABI 不兼容。
     * 
     * .ics_abi_bss_vars (NOLOAD)：
     *   - 包含需要清零的 BSS 变量（如 __security_cookie、RhpTrapThreads）
     *   - 启动代码会明确清零此区间
     *   - 依赖 -fdata-sections 将变量放入 .bss.<symbol> 子段
     *
     * 如需稳定 .data 中的符号地址，可在下方 .data 段中添加：
     *   KEEP(*(.data.__some_stable_var))
     */
    .ics_abi_bss_vars (NOLOAD) :
    {
        . = ALIGN(4);
        __ics_abi_bss_vars_start = ABSOLUTE(.);
        *(.bss.__security_cookie)
        *(.bss.RhpTrapThreads)
        . = ALIGN(4);
        __ics_abi_bss_vars_end = ABSOLUTE(.);
    } > ram

    _eronly = LOADADDR(.data);   

    .data :
    {
        _sdata = ABSOLUTE(.);
        *(.data .data.*)
        *(.gnu.linkonce.d.*)
        CONSTRUCTORS
        . = ALIGN(4);
        _edata = ABSOLUTE(.);

    } > ram AT > flash

    .bss :
    {
         _sbss = ABSOLUTE(.); /* _sbss 必须包括C#的__hydrated段，也就是必须对__hydrated段进行清零*/       
        *(.bss .bss.*)
        *(.gnu.linkonce.b.*)
        *(COMMON)
        . = ALIGN(4);
        _ebss = ABSOLUTE(.);
        
       
    } > ram


    /* Emit the the D3 power domain section for locating BDMA data
     *
     * Static data with locate_data(".sram4") will be located
     * at start of SRAM4; the rest of SRAM4 will be added to the heap.
     */

    __ram_end = ORIGIN(ram) + LENGTH(ram) - 1;   /*RAM结束地址 */
    
    /* Stabs debugging sections. */

    .stab 0 : { *(.stab) }
    .stabstr 0 : { *(.stabstr) }
    .stab.excl 0 : { *(.stab.excl) }
    .stab.exclstr 0 : { *(.stab.exclstr) }
    .stab.index 0 : { *(.stab.index) }
    .stab.indexstr 0 : { *(.stab.indexstr) }
    .comment 0 : { *(.comment) }
    .debug_abbrev 0 : { *(.debug_abbrev) }
    .debug_info 0 : { *(.debug_info) }
    .debug_line 0 : { *(.debug_line) }
    .debug_pubnames 0 : { *(.debug_pubnames) }
    .debug_aranges 0 : { *(.debug_aranges) }
    .ARM.attributes 0 : { *(.ARM.attributes) }
}
