#ifndef __HOST_INCLUDE_SYSLOG_H
#define __HOST_INCLUDE_SYSLOG_H

#define LOG_ERR     3
#define LOG_WARNING 4
#define LOG_NOTICE  5
#define LOG_INFO    6

static inline void syslog(int priority, const char *fmt, ...)
{
  (void)priority;
  (void)fmt;
}

#endif /* __HOST_INCLUDE_SYSLOG_H */
