#ifndef __HOST_INCLUDE_NUTTX_FS_IOCTL_H
#define __HOST_INCLUDE_NUTTX_FS_IOCTL_H

#include <nuttx/compiler.h>
#include <nuttx/config.h>
#include <stdbool.h>
#include <sys/types.h>

#define _BIOCBASE       (0x0500)
#define _MTDIOCBASE     (0x0600)

#define _IOC_MASK       (0x00ff)
#define _IOC_TYPE(cmd)  ((cmd) & ~_IOC_MASK)
#define _IOC_NR(cmd)    ((cmd) & _IOC_MASK)
#define _IOC(type, nr)  ((type) | (nr))

#define _BIOCVALID(c)   (_IOC_TYPE(c) == _BIOCBASE)
#define _BIOC(nr)       _IOC(_BIOCBASE, nr)

#define BIOC_XIPBASE    _BIOC(0x0001)
#define BIOC_PROBE      _BIOC(0x0002)
#define BIOC_EJECT      _BIOC(0x0003)
#define BIOC_GEOMETRY   _BIOC(0x000c)
#define BIOC_FLUSH      _BIOC(0x000d)
#define BIOC_PARTINFO   _BIOC(0x000e)
#define BIOC_BLKSSZGET  _BIOC(0x000f)
#define BIOC_BLKGETSIZE _BIOC(0x0010)
#define BIOC_DISCARD    _BIOC(0x0011)

#define _MTDIOCVALID(c) (_IOC_TYPE(c) == _MTDIOCBASE)
#define _MTDIOC(nr)     _IOC(_MTDIOCBASE, nr)

#ifndef MTDIOC_GEOMETRY
#  define MTDIOC_GEOMETRY _MTDIOC(0x0001)
#endif

#ifndef NAME_MAX
#  define NAME_MAX 32
#endif

struct geometry
{
  bool      geo_available;
  bool      geo_mediachanged;
  bool      geo_writeenabled;
  blkcnt_t  geo_nsectors;
  blksize_t geo_sectorsize;
  char      geo_model[NAME_MAX + 1];
};

#endif /* __HOST_INCLUDE_NUTTX_FS_IOCTL_H */
