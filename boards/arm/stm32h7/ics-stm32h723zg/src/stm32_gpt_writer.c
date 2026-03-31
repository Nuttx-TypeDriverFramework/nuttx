/****************************************************************************
 * boards/arm/stm32h7/ics-stm32h723zg/src/stm32_gpt_writer.c
 *
 * SPDX-License-Identifier: Apache-2.0
 ****************************************************************************/

/****************************************************************************
 * Included Files
 ****************************************************************************/

#include <nuttx/config.h>

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <inttypes.h>
#include <unistd.h>
#include <fcntl.h>
#include <errno.h>
#include <syslog.h>

#include <nuttx/crc32.h>
#include <nuttx/compiler.h>

#include <stm32_gpt_writer.h>

/****************************************************************************
 * Pre-processor Definitions
 ****************************************************************************/

#define EFI_VERSION       0x00010000
#define EFI_MAGIC         "EFI PART"
#define EFI_ENTRIES       128
#define EFI_NAMELEN       36

/****************************************************************************
 * Private Types
 ****************************************************************************/

begin_packed_struct struct efi_header_s
{
  uint8_t  magic[8];
  uint32_t version;
  uint32_t header_sz;
  uint32_t crc32;
  uint32_t reserved;
  uint64_t header_lba;
  uint64_t backup_lba;
  uint64_t first_lba;
  uint64_t last_lba;
  uint8_t  volume_uuid[16];
  uint64_t entries_lba;
  uint32_t entries_count;
  uint32_t entries_size;
  uint32_t entries_crc32;
} end_packed_struct;

begin_packed_struct struct efi_entry_s
{
  uint8_t  type_uuid[16];
  uint8_t  uniq_uuid[16];
  uint64_t first_lba;
  uint64_t last_lba;
  uint64_t attr;
  uint16_t name[EFI_NAMELEN];
} end_packed_struct;

begin_packed_struct struct efi_ptable_s
{
  uint8_t mbr[512];
  union
  {
    struct efi_header_s header;
    uint8_t block[512];
  } u;

  struct efi_entry_s entry[EFI_ENTRIES];
} end_packed_struct;

/****************************************************************************
 * Private Data
 ****************************************************************************/

/* Linux partition type GUID */

static const uint8_t g_partition_type_linux[16] =
{
  0xa2, 0xa0, 0xd0, 0xeb, 0xe5, 0xb9, 0x33, 0x44,
  0x87, 0xc0, 0x68, 0xb6, 0xb7, 0x26, 0x99, 0xc7,
};

/* Fixed Disk GUID - shared across all SD cards */
// 77665544-9988-bbaa-ccdd-eeff00112233
static const uint8_t g_disk_guid[16] =
{
  0x44, 0x55, 0x66, 0x77, 0x88, 0x99, 0xaa, 0xbb,
  0xcc, 0xdd, 0xee, 0xff, 0x00, 0x11, 0x22, 0x33,
};

/****************************************************************************
 * Private Functions
 ****************************************************************************/


static void init_mbr(FAR uint8_t *mbr, uint32_t blocks)
{
  memset(mbr, 0, 512);

  /* nonbootable */

  mbr[0x1be] = 0x00;

  /* bogus CHS */

  mbr[0x1bf] = 0x00;
  mbr[0x1c0] = 0x01;
  mbr[0x1c1] = 0x00;

  /* GPT partition type */

  mbr[0x1c2] = 0xee;

  /* bogus CHS */

  mbr[0x1c3] = 0xfe;
  mbr[0x1c4] = 0xff;
  mbr[0x1c5] = 0xff;

  /* start sector */

  mbr[0x1c6] = 0x01;
  mbr[0x1c7] = 0x00;
  mbr[0x1c8] = 0x00;
  mbr[0x1c9] = 0x00;

  /* number of sectors */

  memcpy(mbr + 0x1ca, &blocks, sizeof(uint32_t));

  /* MBR signature */

  mbr[0x1fe] = 0x55;
  mbr[0x1ff] = 0xaa;
}

static int add_ptn(FAR struct efi_ptable_s *ptbl, uint64_t first,
                   uint64_t last, FAR const char *name,
                   FAR const uint8_t *type, FAR const uint8_t *uuid,
                   uint64_t flags)
{
  FAR struct efi_header_s *hdr = &ptbl->u.header;
  FAR struct efi_entry_s *entry = ptbl->entry;
  int n;

  if (first < 34)
    {
      syslog(LOG_ERR, "partition '%s' overlaps partition table\n", name);
      return -1;
    }

  if (last > hdr->last_lba)
    {
      syslog(LOG_ERR, "partition '%s' does not fit on disk\n", name);
      return -1;
    }

  if (hdr->entries_count >= EFI_ENTRIES)
    {
      syslog(LOG_ERR, "out of partition table entries\n");
      return -1;
    }

  memcpy(entry[hdr->entries_count].type_uuid, type, 16);
  
  memcpy(entry[hdr->entries_count].uniq_uuid, uuid, 16);
  
  entry[hdr->entries_count].first_lba = first;
  entry[hdr->entries_count].last_lba = last;
  entry[hdr->entries_count].attr = flags;

  for (n = 0; n < EFI_NAMELEN && *name; n++)
    {
      entry[hdr->entries_count].name[n] = *name++;
    }

  hdr->entries_count++;
  return 0;
}

static void update_crc32(FAR struct efi_ptable_s *ptbl)
{
  uint32_t crc;

  /* Calculate entries CRC32 */

  crc = crc32part((FAR const uint8_t *)ptbl->entry,
                  sizeof(ptbl->entry[0]) * ptbl->u.header.entries_count,
                  ~0l) ^ ~0l;
  ptbl->u.header.entries_crc32 = crc;

  /* Calculate header CRC32 */

  ptbl->u.header.crc32 = 0;
  crc = crc32part((FAR const uint8_t *)&ptbl->u.header,
                  sizeof(ptbl->u.header), ~0l) ^ ~0l;
  ptbl->u.header.crc32 = crc;
}

/****************************************************************************
 * Public Functions
 ****************************************************************************/

/****************************************************************************
 * Name: gpt_write_partition_table
 *
 * Description:
 *   Create and write a GPT partition table to a block device
 *
 * Input Parameters:
 *   devname       - Device path (e.g., "/dev/mmcsd0")
 *   total_sectors - Total number of 512-byte sectors on the device
 *   partitions    - Array of partition definitions
 *   num_partitions - Number of partitions in the array
 *
 * Returned Value:
 *   OK on success; negated errno on failure
 *
 ****************************************************************************/

int gpt_write_partition_table(FAR const char *devname,
                               uint64_t total_sectors,
                               FAR const struct gpt_partition_info_s *partitions,
                               int num_partitions)
{
  FAR struct efi_ptable_s *ptbl;
  FAR struct efi_header_s *hdr;
  uint64_t lba;
  uint64_t sz_sectors;
  off_t off;
  int fd;
  int ret = -ENOMEM;
  int i;

  if (!devname || !partitions || num_partitions <= 0)
    {
      return -EINVAL;
    }

  ptbl = calloc(1, sizeof(*ptbl));
  if (!ptbl)
    {
      syslog(LOG_ERR, "Failed to allocate GPT table\n");
      return -ENOMEM;
    }

  /* Initialize MBR (protective) */

  init_mbr(ptbl->mbr, total_sectors - 1);

  /* Initialize GPT header */

  hdr = &ptbl->u.header;
  memcpy(hdr->magic, EFI_MAGIC, sizeof(hdr->magic));
  hdr->version = EFI_VERSION;
  hdr->header_sz = sizeof(struct efi_header_s);
  hdr->header_lba = 1;
  hdr->backup_lba = total_sectors - 1;
  hdr->first_lba = 34;
  hdr->last_lba = total_sectors - 33;
  memcpy(hdr->volume_uuid, g_disk_guid, 16);
  hdr->entries_lba = 2;
  hdr->entries_count = 0;
  hdr->entries_size = sizeof(struct efi_entry_s);

  /* Add partitions */

  lba = hdr->first_lba;

  for (i = 0; i < num_partitions; i++)
    {
      if (partitions[i].size_bytes == 0)
        {
          /* Use remaining space for last partition */

          sz_sectors = hdr->last_lba - lba + 1;
        }
      else
        {
          /* Convert bytes to 512-byte sectors */

          sz_sectors = (partitions[i].size_bytes + 511) / 512;
        }

      if (lba + sz_sectors - 1 > hdr->last_lba)
        {
          syslog(LOG_ERR, "Partition %s exceeds disk capacity\n",
                 partitions[i].name);
          ret = -ENOSPC;
          goto out;
        }

      ret = add_ptn(ptbl, lba, lba + sz_sectors - 1,
                    partitions[i].name,
                    g_partition_type_linux,
                    partitions[i].uuid,
                    partitions[i].flags);
      if (ret < 0)
        {
          goto out;
        }

      syslog(LOG_INFO, "GPT partition %d: %s, LBA %" PRIu64 "-%" PRIu64
             " (%" PRIu64 " sectors)\n",
             i, partitions[i].name, lba, lba + sz_sectors - 1,
             sz_sectors);

      lba += sz_sectors;
    }

  /* Update CRC32 checksums */

  update_crc32(ptbl);

  /* Open device and write primary GPT */

  fd = open(devname, O_RDWR);
  if (fd < 0)
    {
      syslog(LOG_ERR, "Failed to open %s: %d\n", devname, errno);
      ret = -errno;
      goto out;
    }

  /* Write primary GPT (MBR + header + entries) */

  if (write(fd, ptbl, sizeof(*ptbl)) != sizeof(*ptbl))
    {
      syslog(LOG_ERR, "Failed to write primary GPT\n");
      ret = -EIO;
      goto close_fd;
    }

  /* Write backup GPT (entries + header) at end of disk
   * Backup entries start at LBA (N-33), where N = total_sectors
   * In bytes: (N-33) * 512
   * Note: This must be within device size (N * 512)
   */

  off = (off_t)(total_sectors - 33) * 512;
  
  syslog(LOG_INFO, "Writing backup GPT entries at offset %lld (LBA %lld)\n",
         (long long)off, (long long)(total_sectors - 33));
  
  if (lseek(fd, off, SEEK_SET) != off)
    {
      syslog(LOG_ERR, "Failed to seek to backup GPT at offset %lld\n",
             (long long)off);
      ret = -EIO;
      goto close_fd;
    }

  /* Update header for backup copy */

  hdr->header_lba = total_sectors - 1;
  hdr->backup_lba = 1;
  update_crc32(ptbl);

  /* Write backup entries */

  if (write(fd, &ptbl->entry, sizeof(ptbl->entry)) !=
      sizeof(ptbl->entry))
    {
      syslog(LOG_ERR, "Failed to write backup GPT entries\n");
      ret = -EIO;
      goto close_fd;
    }

  /* Write backup header */

  if (write(fd, &ptbl->u.header, 512) != 512)
    {
      syslog(LOG_ERR, "Failed to write backup GPT header\n");
      ret = -EIO;
      goto close_fd;
    }

  fsync(fd);
  ret = OK;

  syslog(LOG_INFO, "GPT partition table written successfully to %s\n",
         devname);

close_fd:
  close(fd);
out:
  free(ptbl);
  return ret;
}
