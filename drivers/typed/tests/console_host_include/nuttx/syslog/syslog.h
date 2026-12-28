#ifndef __CONSOLE_HOST_INCLUDE_NUTTX_SYSLOG_SYSLOG_H
#define __CONSOLE_HOST_INCLUDE_NUTTX_SYSLOG_SYSLOG_H

#include <nuttx/compiler.h>
#include <stddef.h>
#include <stdint.h>
#include <sys/types.h>

#define SYSLOG_CHANNEL_DISABLE_CRLF 0x01u

struct syslog_channel_s;
typedef struct syslog_channel_s syslog_channel_t;

struct syslog_channel_ops_s
{
  int     (*sc_putc)(FAR syslog_channel_t *channel, int ch);
  int     (*sc_force)(FAR syslog_channel_t *channel, int ch);
  int     (*sc_flush)(FAR syslog_channel_t *channel);
  ssize_t (*sc_write)(FAR syslog_channel_t *channel,
                      FAR const char *buf, size_t buflen);
  ssize_t (*sc_write_force)(FAR syslog_channel_t *channel,
                            FAR const char *buf, size_t buflen);
  void    (*sc_close)(FAR syslog_channel_t *channel);
};

struct syslog_channel_s
{
  FAR const struct syslog_channel_ops_s *sc_ops;
#ifdef CONFIG_SYSLOG_IOCTL
  char                                   sc_name[16];
#endif
  uint8_t                                sc_state;
};

int syslog_channel_register(FAR syslog_channel_t *channel);
int syslog_channel_unregister(FAR syslog_channel_t *channel);

#endif /* __CONSOLE_HOST_INCLUDE_NUTTX_SYSLOG_SYSLOG_H */
