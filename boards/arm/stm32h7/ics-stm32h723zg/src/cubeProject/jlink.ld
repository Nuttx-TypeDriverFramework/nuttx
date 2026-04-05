/*
******************************************************************************
**
**  File        : stldr.ld
**
**  Abstract    : Linker script for STM32H723ZG External Loader (SDRAM)
**                External loader runs entirely in RAM
**
**  Target      : STMicroelectronics STM32
**
**  Distribution: The file is distributed "as is," without any warranty
**                of any kind.
**
*****************************************************************************
*/

/* Entry Point */
ENTRY(SEGGER_FL_Prepare)

/* Generate 2 segments for loader code and device info */
PHDRS 
{
  Loader PT_LOAD;
  SgInfo PT_LOAD;
}

/* Specify the memory areas */
MEMORY
{
  RAM (xrw) : ORIGIN = 0x24000000, LENGTH = 250K
}
_estack = ORIGIN(RAM) + 320K;    /* end of RAM */
/* Define output sections */
SECTIONS
{
  /* PrgCode must be the very first section */
  PrgCode :
  {
    . = ALIGN(4);
    KEEP(*jlink_sdram*.*(.text*))
    KEEP(*jlink.main*.*(.text*))
    *(.text)
    *(.text*)
    *(.rodata)
    *(.rodata*)
    *(.ARM.extab* .gnu.linkonce.armextab.*)
    __exidx_start = .;
    *(.ARM.exidx*)
    __exidx_end = .;
    KEEP (*(.init))
    KEEP (*(.fini))
    KEEP (*(.preinit_array*))
    KEEP (*(SORT(.init_array.*)))
    KEEP (*(.init_array*))
    KEEP (*(SORT(.fini_array.*)))
    KEEP (*(.fini_array*))
    . = ALIGN(4);
    _etext = .;
  } >RAM :Loader

  /* PrgData marks start of RW data */
  PrgData :
  {
    . = ALIGN(4);
    _sdata = .;
    _sidata = _sdata;
    *(.data)
    *(.data*)
    . = ALIGN(4);
    _edata = .;

    _sbss = .;
    __bss_start__ = _sbss;
    *(.bss)
    *(.bss*)
    *(COMMON)
    . = ALIGN(4);
    _ebss = .;
    __bss_end__ = _ebss;
  } >RAM :Loader

  /* DevDscr must be the very last section */
  DevDscr :
  {
    . = ALIGN(4);
    KEEP(*(.DevDscr))
    KEEP(*(.FlashDevice))
    KEEP(*(.Dev_info))
    . = ALIGN(4);
  } >RAM :SgInfo

  /* Remove information from the standard libraries */
  /DISCARD/ :
  {
    libc.a ( * )
    libm.a ( * )
    libgcc.a ( * )
  }

  .ARM.attributes 0 : { *(.ARM.attributes) }
}
