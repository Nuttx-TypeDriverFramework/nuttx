

/*
  0x08000000~0x08010000 : 1M for kernel
    0x24000000~0x24050000 : 320K for RAM
 */

MEMORY
{
  flash (rx)  : ORIGIN = 0x08000000, LENGTH = 1M
  ram  (rwx) : ORIGIN =  0x24000000, LENGTH =  320K
}
ENTRY(start)
#include "common.ld"