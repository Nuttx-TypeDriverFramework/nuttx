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
ENTRY(Reset_Handler)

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
  /* The program code and other data goes into RAM */

 .isr_vector :
  {
    . = ALIGN(4);
    KEEP(*(.isr_vector)) /* Startup code */
    . = ALIGN(4);
  } >RAM :Loader


  .text :
  {
    . = ALIGN(4);
    KEEP(*ext_loader_sdram*.*(.text*))
    KEEP(*Dev_Inf*.*(.text*))
    *(.text)           /* .text sections (code) */
    *(.text*)          /* .text* sections (code) */

    KEEP (*(.init))
    KEEP (*(.fini))

    . = ALIGN(4);
    _etext = .;        /* define a global symbols at end of code */
  } >RAM :Loader

  .Dev_info :
  {
    . = ALIGN(4);
    KEEP(*(.Dev_info))
    . = ALIGN(4);
  } :SgInfo

  /* Constant data goes into RAM */
  .rodata :
  {
    . = ALIGN(4);
    KEEP(*ext_loader_sdram*.*(.rodata*))
    KEEP(*Dev_Inf*.*(.rodata*))
    *(.rodata)         /* .rodata sections (constants, strings, etc.) */
    *(.rodata*)        /* .rodata* sections (constants, strings, etc.) */
    . = ALIGN(4);
  } >RAM :Loader

  .ARM.extab : 
  { 
    *(.ARM.extab* .gnu.linkonce.armextab.*) 
  } >RAM

  .ARM :
  {
    __exidx_start = .;
    *(.ARM.exidx*)
    __exidx_end = .;
  } >RAM :Loader

  .preinit_array :
  {
    PROVIDE_HIDDEN (__preinit_array_start = .);
    KEEP (*(.preinit_array*))
    PROVIDE_HIDDEN (__preinit_array_end = .);
  } >RAM :Loader

  .init_array :
  {
    PROVIDE_HIDDEN (__init_array_start = .);
    KEEP (*(SORT(.init_array.*)))
    KEEP (*(.init_array*))
    PROVIDE_HIDDEN (__init_array_end = .);
  } >RAM :Loader

  .fini_array :
  {
    PROVIDE_HIDDEN (__fini_array_start = .);
    KEEP (*(SORT(.fini_array.*)))
    KEEP (*(.fini_array*))
    PROVIDE_HIDDEN (__fini_array_end = .);
  } >RAM :Loader

  /* used by the startup to initialize data */
  _sidata = LOADADDR(.data);

  /* Initialized data sections goes into RAM */
  .data :
  {
    . = ALIGN(4);
    KEEP(*ext_loader_sdram*.*(.data*))
    KEEP(*Dev_Inf*.*(.data*))
    _sdata = .;        /* create a global symbol at data start */
    *(.data)           /* .data sections */
    *(.data*)          /* .data* sections */

    . = ALIGN(4);
    _edata = .;        /* define a global symbol at data end */
  } >RAM :Loader

  /* Uninitialized data section */
  . = ALIGN(4);
  .bss :
  {
    /* This is used by the startup in order to initialize the .bss section */
    KEEP(*ext_loader_sdram*.*(.bss*))
    KEEP(*Dev_Inf*.*(.bss*))
    _sbss = .;         /* define a global symbol at bss start */
    __bss_start__ = _sbss;
    *(.bss)
    *(.bss*)
    *(COMMON)

    . = ALIGN(4);
    _ebss = .;         /* define a global symbol at bss end */
    __bss_end__ = _ebss;
  } >RAM :Loader

  /* Remove information from the standard libraries */
  /DISCARD/ :
  {
    libc.a ( * )
    libm.a ( * )
    libgcc.a ( * )
  }

  .ARM.attributes 0 : { *(.ARM.attributes) }
}
