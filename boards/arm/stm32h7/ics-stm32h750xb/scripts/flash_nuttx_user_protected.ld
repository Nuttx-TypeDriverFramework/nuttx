
/*
 0xC0000000~0xC0100000 : 1M for kernel
  0xC0100000~0xC0C00000 : 11M for user app
  0xC0C00000~0xC0FFFFFC : 52M for RAM
*/

MEMORY
{
  flash (rx)  : ORIGIN = 0xC0100000, LENGTH = 11M
  ram  (rwx) : ORIGIN =  0xC0100000+11M, LENGTH = 52M   
}
ENTRY(ics_app_main)
#include "common.ld"
