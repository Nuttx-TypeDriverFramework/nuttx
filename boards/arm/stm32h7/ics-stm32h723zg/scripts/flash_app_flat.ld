MEMORY
{
  flash (rx)  : ORIGIN = 0xC0000000+0x1000, LENGTH = 24M -0x1000
  ram  (rwx) : ORIGIN =  0xC0000000+24M, LENGTH =  40M   
}

#include "common.ld"