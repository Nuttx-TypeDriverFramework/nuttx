#ifndef __CONSOLE_HOST_INCLUDE_TERMIOS_H
#define __CONSOLE_HOST_INCLUDE_TERMIOS_H

#include <stdint.h>

typedef uint32_t tcflag_t;
typedef uint32_t speed_t;

#define ICRNL   0x0001u
#define INLCR   0x0002u
#define IGNCR   0x0004u
#define OPOST   0x0001u
#define ONLCR   0x0002u
#define OCRNL   0x0004u
#define ONLRET  0x0008u
#define CS8     0x0030u
#define CREAD   0x0080u
#define CLOCAL  0x0800u
#define ECHO    0x0008u
#define ICANON  0x0002u
#define B115200 115200u

struct termios
{
  tcflag_t c_iflag;
  tcflag_t c_oflag;
  tcflag_t c_cflag;
  tcflag_t c_lflag;
  speed_t  c_speed;
};

#endif /* __CONSOLE_HOST_INCLUDE_TERMIOS_H */
