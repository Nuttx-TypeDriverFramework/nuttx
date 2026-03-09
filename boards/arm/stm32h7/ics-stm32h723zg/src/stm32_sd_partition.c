/****************************************************************************
 * boards/arm/stm32h7/ics-stm32h723zg/src/stm32_sd_partition.c
 *
 * SPDX-License-Identifier: Apache-2.0
 ****************************************************************************/

/****************************************************************************
 * Included Files
 ****************************************************************************/

#include <nuttx/config.h>

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <unistd.h>
#include <fcntl.h>
#include <errno.h>
#include <sys/ioctl.h>
#include <syslog.h>

#include <nuttx/fs/fs.h>
#include <nuttx/fs/ioctl.h>
#include <nuttx/fs/partition.h>

#include "stm32_sd_partition.h"
#include "stm32_gpt_writer.h"

/****************************************************************************
 * Pre-processor Definitions
 ****************************************************************************/

#define SD_GPT_FIRMWARE_PART "firmware"
#define SD_GPT_ACTIVE_PART   "activeCodeArea"
#define SD_GPT_FS_PART       "data"

#ifndef CONFIG_ICS_SD_FACTORY_FIRMWARE_SIZE_MB
#  define CONFIG_ICS_SD_FACTORY_FIRMWARE_SIZE_MB 32
#endif

#ifndef CONFIG_ICS_SD_FACTORY_ACTIVE_SIZE_MB
#  define CONFIG_ICS_SD_FACTORY_ACTIVE_SIZE_MB 1
#endif

#define SD_FACTORY_ALIGN_SECTORS 2048
#define SD_FACTORY_FIRMWARE_SIZE \
  ((uint64_t)CONFIG_ICS_SD_FACTORY_FIRMWARE_SIZE_MB * 1024ULL * 1024ULL)
#define SD_FACTORY_ACTIVE_SIZE \
  ((uint64_t)CONFIG_ICS_SD_FACTORY_ACTIVE_SIZE_MB * 1024ULL * 1024ULL)

/****************************************************************************
 * Private Types
 ****************************************************************************/

/* Using struct gpt_partition_info_s from stm32_gpt_writer.h */

/****************************************************************************
 * Private Data
 ****************************************************************************/

static const struct gpt_partition_info_s g_factory_partitions[] =
{
  {
    .name = SD_GPT_FIRMWARE_PART,
    .size_bytes = SD_FACTORY_FIRMWARE_SIZE,
    //44332211-6655-8877-99aa-bbccddeeff00
    .uuid = { 0x11, 0x22, 0x33, 0x44, 0x55, 0x66, 0x77, 0x88,
              0x99, 0xaa, 0xbb, 0xcc, 0xdd, 0xee, 0xff, 0x00 },
    .flags = 0x0000000000000001ULL,  /* Bit 0: System partition (Windows won't auto-mount) */
  },
  {
    .name = SD_GPT_ACTIVE_PART,
    .size_bytes = SD_FACTORY_ACTIVE_SIZE,
    //55443322-7766-9988-aabb-ccddeeff0011
    .uuid = { 0x22, 0x33, 0x44, 0x55, 0x66, 0x77, 0x88, 0x99,
              0xaa, 0xbb, 0xcc, 0xdd, 0xee, 0xff, 0x00, 0x11 },
    .flags = 0x0000000000000001ULL,  /* Bit 0: System partition (Windows won't auto-mount) */
  },
  {
    .name = SD_GPT_FS_PART,
    .size_bytes = 0,  /* Use remaining space */
    //66554433-8877-aa99-bbcc-ddeeff001122
    .uuid = { 0x33, 0x44, 0x55, 0x66, 0x77, 0x88, 0x99, 0xaa,
              0xbb, 0xcc, 0xdd, 0xee, 0xff, 0x00, 0x11, 0x22 },
    .flags = 0x0000000000000000ULL,  /* Default: Windows will auto-mount this partition */
  },
};

#define NUM_FACTORY_PARTITIONS (sizeof(g_factory_partitions) / \
                                sizeof(g_factory_partitions[0]))

/****************************************************************************
 * Public Functions
 ****************************************************************************/

int stm32_sd_setup_partitions(int sdio_minor,
                              char *datapart,
                              size_t datapart_len)
{
  int fd;
  int ret;
  int i;
  bool partitions_ready = false;
  struct geometry geo;
  char devname[16];
  char partdevname[32];

  if (datapart == NULL || datapart_len == 0)
    {
      return -EINVAL;
    }

  snprintf(devname, sizeof(devname), "/dev/mmcsd%d", sdio_minor);

  /* First, try to parse existing GPT partition table */

  ret = parse_block_partition(devname, NULL, "/dev");
  if (ret < 0)
    {
      syslog(LOG_WARNING,
             "WARN: Failed to parse GPT on %s: %d, will create new GPT\n",
             devname, ret);
    }

  /* Check if all factory partitions exist */

  if (ret >= 0)
    {
      partitions_ready = true;
      for (i = 0; i < NUM_FACTORY_PARTITIONS; i++)
        {
          snprintf(partdevname, sizeof(partdevname), "/dev/%s",
                   g_factory_partitions[i].name);
          if (access(partdevname, F_OK) != 0)
            {
              partitions_ready = false;
              syslog(LOG_WARNING,
                     "Partition %s not found\n", partdevname);
              break;
            }
        }
    }

  if (!partitions_ready)
    {
      /* Get device geometry to create GPT partition table */

      fd = open(devname, O_RDWR);
      if (fd < 0)
        {
          syslog(LOG_ERR, "ERROR: open %s failed: %d\n", devname, errno);
          return -errno;
        }

      ret = ioctl(fd, BIOC_GEOMETRY, (unsigned long)((uintptr_t)&geo));
      close(fd);
      if (ret < 0 || !geo.geo_available || geo.geo_sectorsize == 0)
        {
          syslog(LOG_ERR,
                 "ERROR: Failed to get geometry from %s: %d\n",
                 devname, ret < 0 ? errno : ret);
          return -EIO;
        }

      syslog(LOG_INFO, "Device %s: %lu sectors, %u bytes/sector\n",
             devname, (unsigned long)geo.geo_nsectors, geo.geo_sectorsize);

      /* Create GPT partition table on the device */

      syslog(LOG_INFO, "Creating GPT partition table on %s...\n", devname);

      /* Convert sectors to 512-byte blocks for GPT */

      uint64_t total_sectors_512 = ((uint64_t)geo.geo_nsectors *
                                    geo.geo_sectorsize) / 512;

      ret = gpt_write_partition_table(devname, total_sectors_512,
                                      g_factory_partitions,
                                      NUM_FACTORY_PARTITIONS);
      if (ret < 0)
        {
          syslog(LOG_ERR,
                 "ERROR: Failed to write GPT partition table: %d\n", ret);
          return ret;
        }

      /* Parse the newly created GPT partition table */

      ret = parse_block_partition(devname, NULL, "/dev");
      if (ret < 0)
        {
          syslog(LOG_ERR,
                 "ERROR: Failed to parse newly created GPT: %d\n", ret);
          return ret;
        }

      /* Verify all partitions are now available */

      partitions_ready = true;
      for (i = 0; i < NUM_FACTORY_PARTITIONS; i++)
        {
          snprintf(partdevname, sizeof(partdevname), "/dev/%s",
                   g_factory_partitions[i].name);
          if (access(partdevname, F_OK) != 0)
            {
              syslog(LOG_ERR,
                     "ERROR: Partition %s still not found after GPT "
                     "creation\n", partdevname);
              partitions_ready = false;
              break;
            }
        }

      if (!partitions_ready)
        {
          syslog(LOG_ERR, "ERROR: GPT partition creation failed\n");
          return -ENOENT;
        }

      syslog(LOG_INFO, "GPT partition table created successfully\n");
    }

  if (!partitions_ready)
    {
      syslog(LOG_ERR, "ERROR: partition init failed\n");
      return -ENOENT;
    }

  snprintf(datapart, datapart_len, "/dev/%s", SD_GPT_FS_PART);
  syslog(LOG_INFO, "Partitions ready: %s, %s, %s\n",
         SD_GPT_FIRMWARE_PART, SD_GPT_ACTIVE_PART, SD_GPT_FS_PART);

  return OK;
}
