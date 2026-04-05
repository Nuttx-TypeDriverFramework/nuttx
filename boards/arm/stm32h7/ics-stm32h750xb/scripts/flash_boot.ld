/*
 0x08000000~0x08100000 : 1M for flash
    0x24000000~0x24050000 : 320K for RAM
 */

MEMORY
{
  flash (rx)  : ORIGIN = 0x90000000+2K, LENGTH = 32M -2K    
  ram  (rwx) : ORIGIN =  0x24000000 + 0x100, LENGTH =  512K -0x100   /**/
}
ENTRY(start)
APP_IMAGE_START = 0x90000000;
__BootAppComSramStart__ = 0x24000000;
#include "common.ld"
