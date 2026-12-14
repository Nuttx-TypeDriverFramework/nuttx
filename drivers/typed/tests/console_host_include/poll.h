#ifndef __CONSOLE_HOST_INCLUDE_POLL_H
#define __CONSOLE_HOST_INCLUDE_POLL_H

#include <nuttx/compiler.h>
#include <stdint.h>

typedef uint32_t pollevent_t;

#define POLLIN  0x01u
#define POLLOUT 0x04u

struct pollfd
{
  int         fd;
  pollevent_t events;
  pollevent_t revents;
  void       *priv;
};

void poll_notify(FAR struct pollfd **fds, int nfds, pollevent_t eventset);

#endif /* __CONSOLE_HOST_INCLUDE_POLL_H */
