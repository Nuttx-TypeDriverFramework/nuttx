#ifndef __DRIVERS_TYPED_TESTS_CONSOLE_HOST_API_H
#define __DRIVERS_TYPED_TESTS_CONSOLE_HOST_API_H

#include <nuttx/fs/fs.h>
#include <stddef.h>
#include <stdint.h>
#include <sys/types.h>

#ifdef __cplusplus
extern "C" {
#endif

void os_console_host_reset(void);
const struct file_operations *os_console_host_fops(void);
void os_console_host_set_lowputc(void (*fn)(uint8_t ch));
ssize_t os_console_host_syslog_write(const char *buf, size_t buflen);
bool os_console_host_syslog_registered(void);

#ifdef __cplusplus
}
#endif

#endif /* __DRIVERS_TYPED_TESTS_CONSOLE_HOST_API_H */
