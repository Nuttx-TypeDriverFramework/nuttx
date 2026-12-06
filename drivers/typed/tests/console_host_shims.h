#ifndef __DRIVERS_TYPED_TESTS_CONSOLE_HOST_SHIMS_H
#define __DRIVERS_TYPED_TESTS_CONSOLE_HOST_SHIMS_H

#include <nuttx/compiler.h>
#include <nuttx/irq.h>
#include <nuttx/mutex.h>
#include <nuttx/semaphore.h>
#include <nuttx/spinlock.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <sys/types.h>

#ifndef O_NONBLOCK
#  define O_NONBLOCK 0x0004
#endif

#ifndef ENOTSUP
#  define ENOTSUP 129
#endif

#ifndef ENOTTY
#  define ENOTTY 25
#endif

#ifndef ETIMEDOUT
#  define ETIMEDOUT 138
#endif

#ifndef ECANCELED
#  define ECANCELED 125
#endif

#define ASCII_BS       0x08
#define ASCII_DEL      0x7f
#define ASCII_ESC      0x1b
#define ASCII_LBRACKET '['

typedef uint32_t tcflag_t;
typedef uint32_t speed_t;
typedef uint32_t pollevent_t;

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

#define TCGETS   0x0101
#define TCSETS   0x0102
#define TCSETSW  0x0103
#define TCSETSF  0x0104
#define TCFLSH   0x0105
#define FIONREAD 0x0106
#define TIOCINQ  0x0107

#define TCIFLUSH  0u
#define TCOFLUSH  1u
#define TCIOFLUSH 2u

#define POLLIN  0x01u
#define POLLOUT 0x04u

struct termios
{
  tcflag_t c_iflag;
  tcflag_t c_oflag;
  tcflag_t c_cflag;
  tcflag_t c_lflag;
  speed_t  c_speed;
};

struct pollfd
{
  int         fd;
  pollevent_t events;
  pollevent_t revents;
  void       *priv;
};

struct file
{
  int f_oflags;
};

struct file_operations
{
  int     (*open)(FAR struct file *filep);
  int     (*close)(FAR struct file *filep);
  ssize_t (*read)(FAR struct file *filep, FAR char *buffer, size_t buflen);
  ssize_t (*write)(FAR struct file *filep, FAR const char *buffer,
                   size_t buflen);
  int     (*ioctl)(FAR struct file *filep, int cmd, unsigned long arg);
  int     (*poll)(FAR struct file *filep, FAR struct pollfd *fds, bool setup);
};

#define NXMUTEX_INITIALIZER { { 0u, 0u } }
#define SEM_INITIALIZER(v)  { { (uintptr_t)(v), 0u } }

#define OSINIT_OS_READY() (true)
#define OSINIT_IS_PANIC() (false)

static inline int sched_lockcount(void)
{
  return 0;
}

static inline bool sched_idletask(void)
{
  return false;
}

static inline bool nxmutex_is_hold(mutex_t *mutex)
{
  return nxmutex_is_locked(mutex);
}

static inline int nxsem_get_value(sem_t *sem, int *sval)
{
  (void)sem;
  if (sval != NULL)
    {
      *sval = 0;
    }
  return 0;
}

int nxsig_usleep(uint32_t usec);
int register_driver(FAR const char *path,
                    FAR const struct file_operations *fops,
                    mode_t mode,
                    FAR void *priv);
void poll_notify(FAR struct pollfd **fds, int nfds, pollevent_t eventset);

void os_console_host_reset(void);
const struct file_operations *os_console_host_fops(void);

#endif /* __DRIVERS_TYPED_TESTS_CONSOLE_HOST_SHIMS_H */
