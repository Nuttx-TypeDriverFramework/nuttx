MEMORY
{
  flash (rx)  : ORIGIN = 0x90000000 + 2K, LENGTH = 32M -2K
  ram  (rwx) : ORIGIN =  0xC0000000, LENGTH =  32M   
}
ENTRY(start)
APP_IMAGE_START = 0x90000000;
__BootAppComSramStart__ = 0x24000000;
#include "common.ld"