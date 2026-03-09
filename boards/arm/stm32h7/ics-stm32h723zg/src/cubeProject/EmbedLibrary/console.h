#ifndef Console_H
#define Console_H
#ifdef __cplusplus
 extern "C" {
#endif
#include "stdint.h"
#include "stdarg.h"
size_t rt_strlen(const char *s);
int32_t rt_vsnprintf(char       *buf,
                        size_t   size,
                        const char *fmt,
                        va_list     args);
void rt_kprintf(const char *fmt, ...);
int32_t rt_sprintf(char *buf, const char *format, ...);
#ifdef __cplusplus
}
#endif

#endif
