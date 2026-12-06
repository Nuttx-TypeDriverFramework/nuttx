#ifndef WIN32_LEAN_AND_MEAN
#  define WIN32_LEAN_AND_MEAN
#endif
#define OS_TYPED_ALLOW_STORAGE_HEADERS 1
#include <Windows.h>

#include <drivers/typed/block/block_internal.h>
#include <drivers/typed/core/internal.h>
#include <errno.h>
#include <nuttx/fs/fs.h>
#include <nuttx/spinlock.h>
#include <nuttx/typed/backend/block.h>
#include <nuttx/typed/backend/block_storage.h>
#include <nuttx/typed/block.h>
#include <nuttx/typed/driver.h>
#include <nuttx/typed/platform.h>
#include <nuttx/typed/types.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#define TEST_CHECK(cond) \
  do \
    { \
      if (!(cond)) \
        { \
          fprintf(stderr, "FAIL: %s (%s:%d)\n", #cond, __FILE__, __LINE__); \
          return 1; \
        } \
    } \
  while (0)

#ifndef MNT_FORCE
#  define MNT_FORCE 1
#endif

/* =========================================================================
 * Host Mount / Umount Simulation Hooks for block_automount.c
 * (Tracks per-mount-point state for concurrent multi-card automount testing!)
 * ========================================================================= */

#define VFS_SIM_MAX_MOUNTS 8u

typedef struct vfs_sim_mount_slot
{
  bool     used;
  bool     mounted;
  bool     files_open;
  char     target[256];
  char     source[256];
  uint32_t mount_calls;
  uint32_t umount_calls;
  uint32_t umount_force_calls;
} vfs_sim_mount_slot;

static spinlock_t g_vfs_sim_lock = SP_UNLOCKED;
static vfs_sim_mount_slot g_vfs_sim_slots[VFS_SIM_MAX_MOUNTS];
static uint32_t g_vfs_mount_calls;
static uint32_t g_vfs_umount_calls;
static uint32_t g_vfs_umount_force_calls;

static vfs_sim_mount_slot *vfs_sim_find_or_alloc_locked(const char *target)
{
  uint32_t i;
  vfs_sim_mount_slot *free_slot = NULL;

  for (i = 0u; i < VFS_SIM_MAX_MOUNTS; i++)
    {
      if (g_vfs_sim_slots[i].used &&
          strcmp(g_vfs_sim_slots[i].target, target) == 0)
        {
          return &g_vfs_sim_slots[i];
        }
      if (!g_vfs_sim_slots[i].used && free_slot == NULL)
        {
          free_slot = &g_vfs_sim_slots[i];
        }
    }

  if (free_slot != NULL)
    {
      memset(free_slot, 0, sizeof(*free_slot));
      free_slot->used = true;
      snprintf(free_slot->target, sizeof(free_slot->target), "%s", target);
    }

  return free_slot;
}

static void vfs_sim_set_files_open(const char *target, bool open)
{
  irqstate_t flags = spin_lock_irqsave(&g_vfs_sim_lock);
  vfs_sim_mount_slot *slot = vfs_sim_find_or_alloc_locked(target);
  if (slot != NULL)
    {
      slot->files_open = open;
    }
  spin_unlock_irqrestore(&g_vfs_sim_lock, flags);
}

static bool vfs_sim_is_mounted(const char *target)
{
  irqstate_t flags = spin_lock_irqsave(&g_vfs_sim_lock);
  vfs_sim_mount_slot *slot = vfs_sim_find_or_alloc_locked(target);
  bool mounted = (slot != NULL) && slot->mounted;
  spin_unlock_irqrestore(&g_vfs_sim_lock, flags);
  return mounted;
}

int os_block_am_host_mount(const char *source, const char *target,
                           const char *fstype)
{
  irqstate_t flags;
  vfs_sim_mount_slot *slot;
  (void)fstype;

  flags = spin_lock_irqsave(&g_vfs_sim_lock);
  slot = vfs_sim_find_or_alloc_locked(target);
  if (slot == NULL)
    {
      spin_unlock_irqrestore(&g_vfs_sim_lock, flags);
      return -ENOMEM;
    }
  snprintf(slot->source, sizeof(slot->source), "%s", source != NULL ? source : "");
  slot->mount_calls++;
  slot->mounted = true;
  g_vfs_mount_calls++;
  spin_unlock_irqrestore(&g_vfs_sim_lock, flags);
  return 0;
}

int os_block_am_host_umount2(const char *target, unsigned int mnt_flags)
{
  irqstate_t flags;
  vfs_sim_mount_slot *slot;
  bool force = (mnt_flags & MNT_FORCE) != 0u;

  flags = spin_lock_irqsave(&g_vfs_sim_lock);
  g_vfs_umount_calls++;
  if (force)
    {
      g_vfs_umount_force_calls++;
    }
  slot = vfs_sim_find_or_alloc_locked(target);
  if (slot == NULL || !slot->mounted)
    {
      spin_unlock_irqrestore(&g_vfs_sim_lock, flags);
      return -ENOENT;
    }
  slot->umount_calls++;
  if (force)
    {
      slot->umount_force_calls++;
    }
  if (!force && slot->files_open)
    {
      spin_unlock_irqrestore(&g_vfs_sim_lock, flags);
      return -EBUSY;
    }
  slot->mounted = false;
  spin_unlock_irqrestore(&g_vfs_sim_lock, flags);
  return 0;
}

/* =========================================================================
 * Minimal Mock Block Backend (Two Ports: sd0 + sd1)
 * ========================================================================= */

typedef struct am_mock_hw
{
  os_block_backend base;
  os_block_port   *port;
  bool             present;
  uint32_t         media_gen;
} am_mock_hw;

static am_mock_hw g_hw0;
static am_mock_hw g_hw1;
static os_block_dev g_bdevs[2];
static os_device_desc g_devs[2];
static os_alias_entry g_aliases[2];
static os_platform_boot_desc g_boot_desc;

static os_result mock_open(os_block_backend *b, os_deadline dl, uint32_t *gen)
{
  am_mock_hw *hw = OS_CONTAINER_OF(b, am_mock_hw, base);
  (void)dl;
  if (!hw->present)
    {
      return os_typed_res(OS_NO_MEDIA, OS_DOMAIN_STORAGE, 0u, 0u);
    }
  *gen = hw->media_gen;
  return OS_RESULT_OK;
}

static os_result mock_probe_media(os_block_backend *b,
                                  bool allow_bus,
                                  os_deadline dl,
                                  bool *out_present,
                                  bool *out_ro,
                                  uint32_t *out_gen)
{
  am_mock_hw *hw = OS_CONTAINER_OF(b, am_mock_hw, base);
  (void)allow_bus;
  (void)dl;
  *out_present = hw->present;
  *out_ro = false;
  *out_gen = hw->media_gen;
  return OS_RESULT_OK;
}

static os_result mock_query_presence(os_block_backend *b, bool *out_present)
{
  am_mock_hw *hw = OS_CONTAINER_OF(b, am_mock_hw, base);
  *out_present = hw->present;
  return OS_RESULT_OK;
}

static os_result mock_get_info(os_block_backend *b, os_block_info *info)
{
  am_mock_hw *hw = OS_CONTAINER_OF(b, am_mock_hw, base);
  memset(info, 0, sizeof(*info));
  info->sector_count = 4096u;
  info->sector_bytes = 512u;
  info->media_generation = hw->media_gen;
  info->flags = OS_BLOCK_FLAG_REMOVABLE |
                (hw->present ? OS_BLOCK_FLAG_MEDIA_PRESENT : 0u);
  return OS_RESULT_OK;
}

static os_result mock_read(os_block_backend *b, uint64_t lba, uint8_t *buf,
                           uint32_t count, os_deadline dl)
{
  (void)b;
  (void)lba;
  (void)dl;
  memset(buf, 0, (size_t)count * 512u);
  return OS_RESULT_OK;
}

static os_result mock_write(os_block_backend *b, uint64_t lba,
                            const uint8_t *buf, uint32_t count, os_deadline dl)
{
  (void)b;
  (void)lba;
  (void)buf;
  (void)count;
  (void)dl;
  return OS_RESULT_OK;
}

static const os_block_backend_ops g_mock_bops =
{
  .open = mock_open,
  .close = NULL,
  .probe_media = mock_probe_media,
  .query_presence = mock_query_presence,
  .get_info = mock_get_info,
  .read = mock_read,
  .write = mock_write,
  .sync = NULL,
  .trim = NULL,
  .abort = NULL,
  .clear_abort = NULL
};

/* Use a real FDT boot so os_platform_resolve_alias / _path work identically */
#define FDT_MAGIC      UINT32_C(0xd00dfeed)
#define FDT_BEGIN_NODE UINT32_C(1)
#define FDT_END_NODE   UINT32_C(2)
#define FDT_PROP       UINT32_C(3)
#define FDT_END        UINT32_C(9)

static const uint8_t k_fp[32] = { 0x5Au };

struct am_drv_hw_cfg
{
  uint32_t slot;
};

static os_result am_mock_probe(const os_device_desc *dev,
                               const struct am_drv_hw_cfg *cfg)
{
  am_mock_hw *hw = (cfg->slot == 0u) ? &g_hw0 : &g_hw1;
  hw->base.ops = &g_mock_bops;
  hw->port = os_block_backend_register(dev, &hw->base);
  return hw->port != NULL
           ? OS_RESULT_OK
           : os_typed_res(OS_IO_ERROR, OS_DOMAIN_STORAGE, 0u, 0u);
}

OS_DRIVER(g_am_mock_drv, struct am_drv_hw_cfg, am_mock_probe);

static const os_dtb_field_desc k_hw_fields[] =
{
  {
    .name = "slot",
    .kind = OS_DTB_FIELD_U32,
    .offset = (uint16_t)offsetof(struct am_drv_hw_cfg, slot),
    .size = (uint16_t)sizeof(uint32_t)
  }
};

static const os_dtb_field_desc k_dma_fields[] =
{
  {
    .name = "tx_mode",
    .kind = OS_DTB_FIELD_U8,
    .offset = (uint16_t)offsetof(os_family_dma_caps, tx_mode),
    .size = 1u
  },
  {
    .name = "rx_mode",
    .kind = OS_DTB_FIELD_U8,
    .offset = (uint16_t)offsetof(os_family_dma_caps, rx_mode),
    .size = 1u
  }
};

static const os_dtb_field_desc k_fam_fields[] =
{
  {
    .name = "vfs_path",
    .kind = OS_DTB_FIELD_STR,
    .offset = (uint16_t)offsetof(os_block_family_config_t, vfs_path),
    .size = (uint16_t)sizeof(const char *)
  },
  {
    .name = "max_hz",
    .kind = OS_DTB_FIELD_U32,
    .offset = (uint16_t)offsetof(os_block_family_config_t, max_hz),
    .size = (uint16_t)sizeof(uint32_t)
  },
  {
    .name = "dma",
    .kind = OS_DTB_FIELD_STRUCT,
    .offset = (uint16_t)offsetof(os_block_family_config_t, dma),
    .size = (uint16_t)sizeof(os_family_dma_caps),
    .subfields = k_dma_fields,
    .subfield_count = 2u,
    .elem_size = (uint16_t)sizeof(os_family_dma_caps)
  }
};

static const os_driver_entry k_drv_tbl[] =
{
  {
    .compatible = "mock,am-block",
    .driver = &g_am_mock_drv,
    .hw_fields = k_hw_fields,
    .hw_field_count = 1u
  }
};

static const os_family_entry k_fam_tbl[] =
{
  {
    .name = "block",
    .family = OS_FAMILY_BLOCK,
    .family_config_size = (uint32_t)sizeof(os_block_family_config_t),
    .family_config_align = (uint32_t)_Alignof(os_block_family_config_t),
    .family_fields = k_fam_fields,
    .family_field_count = 3u,
    .flags = OS_FAMILY_FLAG_SESSION_PARKED,
    .dev_pool = (uint8_t *)g_bdevs,
    .dev_stride = (uint32_t)sizeof(os_block_dev),
    .dev_capacity = 2u,
    .reset = os_block_family_reset
  }
};

static _Alignas(8) uint8_t g_cfg_arena[2048];
static uint8_t g_dtb_buf[4096];

typedef struct fdt_b
{
  uint8_t  sblk[3072];
  uint32_t slen;
  char     strs[512];
  uint32_t str_len;
} fdt_b;

static fdt_b g_fb;

static void wbe32(uint8_t *p, uint32_t v)
{
  p[0] = (uint8_t)(v >> 24);
  p[1] = (uint8_t)(v >> 16);
  p[2] = (uint8_t)(v >> 8);
  p[3] = (uint8_t)v;
}

static void fb_u32(uint32_t v)
{
  wbe32(g_fb.sblk + g_fb.slen, v);
  g_fb.slen += 4u;
}

static uint32_t fb_str(const char *s)
{
  uint32_t off = g_fb.str_len;
  uint32_t len = (uint32_t)strlen(s) + 1u;
  memcpy(g_fb.strs + off, s, len);
  g_fb.str_len += len;
  return off;
}

static void fb_begin(const char *name)
{
  uint32_t len = (uint32_t)strlen(name) + 1u;
  fb_u32(FDT_BEGIN_NODE);
  memcpy(g_fb.sblk + g_fb.slen, name, len);
  g_fb.slen = (g_fb.slen + len + 3u) & ~3u;
}

static void fb_end(void)
{
  fb_u32(FDT_END_NODE);
}

static void fb_prop(const char *name, const uint8_t *data, uint32_t len)
{
  uint32_t noff = fb_str(name);
  fb_u32(FDT_PROP);
  fb_u32(len);
  fb_u32(noff);
  if (len > 0u)
    {
      memcpy(g_fb.sblk + g_fb.slen, data, len);
    }
  g_fb.slen = (g_fb.slen + len + 3u) & ~3u;
}

static void fb_prop_u32(const char *name, uint32_t v)
{
  uint8_t b[4];
  wbe32(b, v);
  fb_prop(name, b, 4u);
}

static void fb_prop_str(const char *name, const char *s)
{
  fb_prop(name, (const uint8_t *)s, (uint32_t)strlen(s) + 1u);
}

static uint32_t crc32_ieee(const uint8_t *data, uint32_t len)
{
  uint32_t crc = UINT32_C(0xFFFFFFFF);
  uint32_t i;
  for (i = 0u; i < len; i++)
    {
      int bit;
      crc ^= data[i];
      for (bit = 0; bit < 8; bit++)
        {
          crc = (crc & 1u) ? ((crc >> 1) ^ UINT32_C(0xEDB88320)) : (crc >> 1);
        }
    }
  return crc ^ UINT32_C(0xFFFFFFFF);
}

static uint32_t build_two_block_dtb(void)
{
  uint32_t crc_sblk_off;
  uint32_t off_rsv = 40u;
  uint32_t off_struct = 56u;
  uint32_t off_strings;
  uint32_t total;
  uint32_t crc;

  memset(&g_fb, 0, sizeof(g_fb));
  fb_begin("");
  fb_prop_u32("format-version", OS_DTB_FORMAT_VERSION);
  crc_sblk_off = g_fb.slen + 12u;
  fb_prop_u32("crc32", 0u);
  fb_prop("firmware-fingerprint", k_fp, OS_DTB_FINGERPRINT_BYTES);
  fb_prop_str("board", "am-host-test");

  fb_begin("chosen");
  fb_end();

  fb_begin("aliases");
  fb_prop_str("sdcard", "sd0");
  fb_prop_str("auxcard", "sd1");
  fb_end();

  fb_begin("providers");
  fb_prop_u32("count", 0u);
  fb_end();

  fb_begin("devices");
  fb_prop_u32("count", 2u);

  fb_begin("sd0");
  fb_prop_u32("phandle", 1u);
  fb_prop_str("compatible", "mock,am-block");
  fb_prop_str("family", "block");
  fb_prop_u32("init-level", OS_INIT_LEVEL_EXTERNAL);
  fb_begin("resources");
  fb_prop_u32("count", 0u);
  fb_end();
  fb_begin("hw-config");
  fb_prop_u32("slot", 0u);
  fb_end();
  fb_begin("family-config");
  fb_prop_str("vfs_path", "/dev/sd0");
  fb_prop_u32("max_hz", 25000000u);
  fb_begin("dma");
  fb_prop_u32("tx_mode", OS_TRANSPORT_POLL);
  fb_prop_u32("rx_mode", OS_TRANSPORT_POLL);
  fb_end();
  fb_end();
  fb_end();

  fb_begin("sd1");
  fb_prop_u32("phandle", 2u);
  fb_prop_str("compatible", "mock,am-block");
  fb_prop_str("family", "block");
  fb_prop_u32("init-level", OS_INIT_LEVEL_EXTERNAL);
  fb_begin("resources");
  fb_prop_u32("count", 0u);
  fb_end();
  fb_begin("hw-config");
  fb_prop_u32("slot", 1u);
  fb_end();
  fb_begin("family-config");
  fb_prop_str("vfs_path", "/dev/sd1");
  fb_prop_u32("max_hz", 25000000u);
  fb_begin("dma");
  fb_prop_u32("tx_mode", OS_TRANSPORT_POLL);
  fb_prop_u32("rx_mode", OS_TRANSPORT_POLL);
  fb_end();
  fb_end();
  fb_end();

  fb_end();
  fb_end();
  fb_u32(FDT_END);

  off_strings = off_struct + g_fb.slen;
  total = off_strings + g_fb.str_len;
  memset(g_dtb_buf, 0, total);
  wbe32(g_dtb_buf + 0u, FDT_MAGIC);
  wbe32(g_dtb_buf + 4u, total);
  wbe32(g_dtb_buf + 8u, off_struct);
  wbe32(g_dtb_buf + 12u, off_strings);
  wbe32(g_dtb_buf + 16u, off_rsv);
  wbe32(g_dtb_buf + 20u, 17u);
  wbe32(g_dtb_buf + 24u, 16u);
  wbe32(g_dtb_buf + 32u, g_fb.str_len);
  wbe32(g_dtb_buf + 36u, g_fb.slen);
  memcpy(g_dtb_buf + off_struct, g_fb.sblk, g_fb.slen);
  memcpy(g_dtb_buf + off_strings, g_fb.strs, g_fb.str_len);

  crc = crc32_ieee(g_dtb_buf, total);
  wbe32(g_dtb_buf + off_struct + crc_sblk_off, crc);
  return total;
}

static bool wait_condition_ms(bool (*pred)(void), uint32_t timeout_ms)
{
  uint32_t waited = 0u;
  while (waited < timeout_ms)
    {
      if (pred())
        {
          return true;
        }
      Sleep(5);
      waited += 5u;
    }
  return pred();
}

static bool pred_mounted(void)
{
  static const os_block_alias k_sd = { "sdcard", false };
  os_block_automount_info info;
  return os_block_automount_get_info_alias(&k_sd, &info,
                                           NULL, 0u, NULL, 0u).code == OS_OK &&
         info.mounted;
}

static bool pred_removed_once(void)
{
  static const os_block_alias k_sd = { "sdcard", false };
  os_block_automount_info info;
  return os_block_automount_get_info_alias(&k_sd, &info,
                                           NULL, 0u, NULL, 0u).code == OS_OK &&
         info.remove_count >= 1u && !info.present;
}

static bool pred_inserted_once(void)
{
  static const os_block_alias k_sd = { "sdcard", false };
  os_block_automount_info info;
  return os_block_automount_get_info_alias(&k_sd, &info,
                                           NULL, 0u, NULL, 0u).code == OS_OK &&
         info.insert_count >= 1u && info.present;
}

static bool pred_both_cards_mounted(void)
{
  static const os_block_alias k_sd = { "sdcard", false };
  static const os_block_alias k_aux = { "auxcard", false };
  os_block_automount_info i0;
  os_block_automount_info i1;

  return os_block_automount_get_info_alias(&k_sd, &i0,
                                           NULL, 0u, NULL, 0u).code == OS_OK &&
         os_block_automount_get_info_alias(&k_aux, &i1,
                                           NULL, 0u, NULL, 0u).code == OS_OK &&
         i0.mounted && i1.mounted;
}

static bool pred_aux_removed_once(void)
{
  static const os_block_alias k_aux = { "auxcard", false };
  os_block_automount_info i1;

  return os_block_automount_get_info_alias(&k_aux, &i1,
                                           NULL, 0u, NULL, 0u).code == OS_OK &&
         i1.remove_count >= 1u && !i1.present && !i1.mounted;
}

static bool pred_aux_remounted_twice(void)
{
  static const os_block_alias k_aux = { "auxcard", false };
  os_block_automount_info i1;

  return os_block_automount_get_info_alias(&k_aux, &i1,
                                           NULL, 0u, NULL, 0u).code == OS_OK &&
         i1.insert_count >= 1u && i1.present && i1.mounted &&
         i1.mount_ok_count == 2u;
}

static bool pred_aux_suspended_hotplug_seen(void)
{
  static const os_block_alias k_aux = { "auxcard", false };
  os_block_automount_info i1;

  return os_block_automount_get_info_alias(&k_aux, &i1,
                                           NULL, 0u, NULL, 0u).code == OS_OK &&
         i1.remove_count >= 2u && i1.insert_count >= 2u && i1.present;
}

static bool pred_sd_remounted_twice(void)
{
  static const os_block_alias k_sd = { "sdcard", false };
  os_block_automount_info i0;

  return os_block_automount_get_info_alias(&k_sd, &i0,
                                           NULL, 0u, NULL, 0u).code == OS_OK &&
         i0.remove_count >= 1u && i0.insert_count >= 1u &&
         i0.present && i0.mounted && i0.mount_ok_count == 2u;
}

static bool pred_aux_removed_three(void)
{
  static const os_block_alias k_aux = { "auxcard", false };
  os_block_automount_info i1;

  return os_block_automount_get_info_alias(&k_aux, &i1,
                                           NULL, 0u, NULL, 0u).code == OS_OK &&
         i1.remove_count >= 3u && !i1.present && !i1.mounted;
}

int main(void)
{
  static const os_block_alias k_sd = { "sdcard", false };
  static const os_block_alias k_aux = { "auxcard", false };
  uint32_t dtb_len;
  os_block_automount_info info;

  g_hw0.present = true;
  g_hw0.media_gen = 1u;
  g_hw1.present = false;
  g_hw1.media_gen = 1u;

  dtb_len = build_two_block_dtb();
  memset(g_aliases, 0, sizeof(g_aliases));
  g_aliases[0].alias = "sdcard";
  g_aliases[0].family = OS_FAMILY_BLOCK;
  g_aliases[1].alias = "auxcard";
  g_aliases[1].family = OS_FAMILY_BLOCK;

  memset(&g_boot_desc, 0, sizeof(g_boot_desc));
  g_boot_desc.default_dtb = g_dtb_buf;
  g_boot_desc.default_dtb_size = dtb_len;
  memcpy(g_boot_desc.expected_fingerprint, k_fp, OS_DTB_FINGERPRINT_BYTES);
  g_boot_desc.drivers = k_drv_tbl;
  g_boot_desc.driver_count = 1u;
  g_boot_desc.families = k_fam_tbl;
  g_boot_desc.family_count = 1u;
  g_boot_desc.devices = g_devs;
  g_boot_desc.device_capacity = 2u;
  g_boot_desc.config_arena = g_cfg_arena;
  g_boot_desc.config_arena_bytes = sizeof(g_cfg_arena);
  g_boot_desc.aliases = g_aliases;
  g_boot_desc.alias_count = 2u;

  {
    os_result bres = os_platform_boot(g_dtb_buf, dtb_len, &g_boot_desc);
    if (bres.code != OS_OK)
      {
        fprintf(stderr, "boot failed: code=%u err=%s\n",
                (unsigned int)bres.code, os_platform_last_boot_error());
        return 1;
      }
  }

  /* 1) Before automount starts: suspend & resume return OS_OK (no-op) */
  TEST_CHECK(os_block_automount_suspend(&k_sd, false).code == OS_OK);
  TEST_CHECK(os_block_automount_resume(&k_sd).code == OS_OK);

  /* 2) Start automount -> initial card present mounts immediately */
  TEST_CHECK(os_block_automount_start(&k_sd, "/mnt/sd", "vfat").code == OS_OK);
  TEST_CHECK(wait_condition_ms(pred_mounted, 1000u));
  TEST_CHECK(os_block_automount_get_info_alias(&k_sd, &info,
                                               NULL, 0u, NULL, 0u).code == OS_OK);
  TEST_CHECK(info.running && info.present && info.mounted && !info.suspended);
  TEST_CHECK(info.mount_ok_count == 1u);
  TEST_CHECK(info.dev_path == NULL && info.dev_path_len == strlen("/dev/sd0"));
  TEST_CHECK(info.mount_point == NULL && info.mount_point_len == strlen("/mnt/sd"));

  /* Invalid buffer arguments rejected cleanly */
  TEST_CHECK(os_block_automount_get_info_alias(&k_sd, &info,
                                               NULL, 8u, NULL, 0u).code ==
             OS_INVALID_ARGUMENT);
  TEST_CHECK(os_block_automount_get_info_at(0u, &info,
                                            NULL, 0u, NULL, 8u).code ==
             OS_INVALID_ARGUMENT);

  /* 3) Wrong alias returns OS_NOT_FOUND */
  TEST_CHECK(os_block_automount_suspend(&k_aux, false).code == OS_NOT_FOUND);
  TEST_CHECK(os_block_automount_resume(&k_aux).code == OS_NOT_FOUND);

  /* 4) Simulated open file (-EBUSY): force=false MUST return OS_BUSY and
   *    MUST NOT set suspended=true!
   */
  vfs_sim_set_files_open("/mnt/sd", true);
  TEST_CHECK(os_block_automount_suspend(&k_sd, false).code == OS_BUSY);
  TEST_CHECK(os_block_automount_get_info_alias(&k_sd, &info,
                                               NULL, 0u, NULL, 0u).code == OS_OK);
  TEST_CHECK(info.mounted && !info.suspended);

  /* 5) force=true succeeds even when files are open, sets suspended=true */
  TEST_CHECK(os_block_automount_suspend(&k_sd, true).code == OS_OK);
  TEST_CHECK(os_block_automount_get_info_alias(&k_sd, &info,
                                               NULL, 0u, NULL, 0u).code == OS_OK);
  TEST_CHECK(!info.mounted && info.suspended);
  TEST_CHECK(g_vfs_umount_force_calls >= 1u);

  /* Idempotent re-suspend while already suspended */
  TEST_CHECK(os_block_automount_suspend(&k_sd, false).code == OS_OK);

  /* 6) Hot-remove & hot-insert while suspended: updates present & counters
   *    but NEVER triggers automatic mount!
   */
  vfs_sim_set_files_open("/mnt/sd", false);
  g_hw0.present = false;
  os_block_backend_notify_event(g_hw0.port, OS_BLOCK_EV_MEDIA_REMOVED);
  TEST_CHECK(wait_condition_ms(pred_removed_once, 1000u));

  g_hw0.media_gen++;
  g_hw0.present = true;
  os_block_backend_notify_event(g_hw0.port, OS_BLOCK_EV_MEDIA_INSERTED);
  TEST_CHECK(wait_condition_ms(pred_inserted_once, 1000u));
  Sleep(25);

  TEST_CHECK(os_block_automount_get_info_alias(&k_sd, &info,
                                               NULL, 0u, NULL, 0u).code == OS_OK);
  TEST_CHECK(info.suspended && info.present && !info.mounted);
  TEST_CHECK(info.mount_ok_count == 1u);

  /* 7) Resume clears suspended=false and immediately remounts present card */
  TEST_CHECK(os_block_automount_resume(&k_sd).code == OS_OK);
  TEST_CHECK(os_block_automount_get_info_alias(&k_sd, &info,
                                               NULL, 0u, NULL, 0u).code == OS_OK);
  TEST_CHECK(!info.suspended && info.present && info.mounted);
  TEST_CHECK(info.mount_ok_count == 2u);

  /* 8) Graceful suspend (force=false) succeeds when no open files */
  TEST_CHECK(os_block_automount_suspend_path("/dev/typed/sdcard", false).code ==
             OS_OK);
  TEST_CHECK(os_block_automount_get_info_alias(&k_sd, &info,
                                               NULL, 0u, NULL, 0u).code == OS_OK);
  TEST_CHECK(info.suspended && !info.mounted);

  /* Resume via path */
  TEST_CHECK(os_block_automount_resume_path("/dev/typed/sdcard").code == OS_OK);
  TEST_CHECK(os_block_automount_get_info_alias(&k_sd, &info,
                                               NULL, 0u, NULL, 0u).code == OS_OK);
  TEST_CHECK(!info.suspended && info.mounted);
  TEST_CHECK(info.mount_ok_count == 3u);

  /* 9) Stop & reset cleanly unwatch and unmount */
  TEST_CHECK(os_block_automount_stop_all().code == OS_OK);
  TEST_CHECK(os_block_automount_get_info_alias(&k_sd, &info,
                                               NULL, 0u, NULL, 0u).code ==
             OS_NOT_FOUND);
  TEST_CHECK(!info.running && !info.mounted && !info.suspended);
  TEST_CHECK(os_block_automount_count() == 0u);
  TEST_CHECK(!vfs_sim_is_mounted("/mnt/sd"));

  /* =======================================================================
   * 10) Dual TF Card Concurrent Automount (os_block_automount_boot ->
   *     /mnt/sd0 + /mnt/sd1 sharing ONE single event-driven worker thread!)
   * ======================================================================= */
  os_block_automount_reset();
  g_hw0.present = true;
  g_hw1.present = true;
  os_block_automount_boot();

  TEST_CHECK(os_block_automount_count() == 2u);
  TEST_CHECK(os_block_automount_worker_spawn_count() == 1u);
  TEST_CHECK(wait_condition_ms(pred_both_cards_mounted, 1000u));

  {
    os_block_automount_info i0;
    os_block_automount_info i1;
    os_block_automount_info i2;
    char dev0[32];
    char mp0[32];
    char dev1[32];
    char mp1[32];

    TEST_CHECK(os_block_automount_get_info_alias(&k_sd, &i0,
                                                 dev0, sizeof(dev0),
                                                 mp0, sizeof(mp0)).code == OS_OK);
    TEST_CHECK(os_block_automount_get_info_alias(&k_aux, &i1,
                                                 dev1, sizeof(dev1),
                                                 mp1, sizeof(mp1)).code == OS_OK);
    TEST_CHECK(i0.running && i0.present && i0.mounted && !i0.suspended);
    TEST_CHECK(i0.dev_path == dev0 && strcmp(i0.dev_path, "/dev/sd0") == 0);
    TEST_CHECK(i0.mount_point == mp0 && strcmp(i0.mount_point, "/mnt/sd0") == 0);
    TEST_CHECK(i1.running && i1.present && i1.mounted && !i1.suspended);
    TEST_CHECK(i1.dev_path == dev1 && strcmp(i1.dev_path, "/dev/sd1") == 0);
    TEST_CHECK(i1.mount_point == mp1 && strcmp(i1.mount_point, "/mnt/sd1") == 0);
    TEST_CHECK(vfs_sim_is_mounted("/mnt/sd0") && vfs_sim_is_mounted("/mnt/sd1"));

    /* Enumerate via index */
    TEST_CHECK(os_block_automount_get_info_at(0u, &i0,
                                              dev0, sizeof(dev0),
                                              mp0, sizeof(mp0)).code == OS_OK);
    TEST_CHECK(os_block_automount_get_info_at(1u, &i1,
                                              dev1, sizeof(dev1),
                                              mp1, sizeof(mp1)).code == OS_OK);
    TEST_CHECK(os_block_automount_get_info_at(2u, &i2,
                                              dev0, sizeof(dev0),
                                              mp0, sizeof(mp0)).code ==
               OS_NOT_FOUND);
    TEST_CHECK(!i2.running && i2.dev_path == NULL && i2.mount_point == NULL);
    TEST_CHECK(dev0[0] == '\0' && mp0[0] == '\0');

    /* Duplicate port or duplicate mount point MUST return OS_BUSY */
    TEST_CHECK(os_block_automount_start(&k_sd, "/mnt/other", "vfat").code ==
               OS_BUSY);
    TEST_CHECK(os_block_automount_start_path("/dev/typed/auxcard", "/mnt/sd0",
                                             "vfat").code == OS_BUSY);
  }

  /* 11) Independent hot-plug on card 1 does NOT disturb card 0 */
  g_hw1.present = false;
  os_block_backend_notify_event(g_hw1.port, OS_BLOCK_EV_MEDIA_REMOVED);
  TEST_CHECK(wait_condition_ms(pred_aux_removed_once, 1000u));
  TEST_CHECK(!vfs_sim_is_mounted("/mnt/sd1"));
  TEST_CHECK(vfs_sim_is_mounted("/mnt/sd0"));

  {
    os_block_automount_info i0;
    TEST_CHECK(os_block_automount_get_info_alias(&k_sd, &i0,
                                                 NULL, 0u, NULL, 0u).code == OS_OK);
    TEST_CHECK(i0.mounted && i0.present && i0.remove_count == 0u &&
               i0.mount_ok_count == 1u);
  }

  g_hw1.media_gen++;
  g_hw1.present = true;
  os_block_backend_notify_event(g_hw1.port, OS_BLOCK_EV_MEDIA_INSERTED);
  TEST_CHECK(wait_condition_ms(pred_aux_remounted_twice, 1000u));
  TEST_CHECK(vfs_sim_is_mounted("/mnt/sd1") && vfs_sim_is_mounted("/mnt/sd0"));

  /* 12) USB MSC suspend/resume isolation: suspending card 1 MUST NOT affect
   *     card 0; card 0 still handles hot-plug while card 1 stays suspended!
   */
  TEST_CHECK(os_block_automount_suspend_path("/dev/typed/auxcard", false).code ==
             OS_OK);
  TEST_CHECK(!vfs_sim_is_mounted("/mnt/sd1") && vfs_sim_is_mounted("/mnt/sd0"));

  {
    os_block_automount_info i0;
    os_block_automount_info i1;
    TEST_CHECK(os_block_automount_get_info_path("/dev/typed/sdcard", &i0,
                                                NULL, 0u, NULL, 0u).code ==
               OS_OK);
    TEST_CHECK(os_block_automount_get_info_path("/dev/typed/auxcard", &i1,
                                                NULL, 0u, NULL, 0u).code ==
               OS_OK);
    TEST_CHECK(!i0.suspended && i0.mounted);
    TEST_CHECK(i1.suspended && !i1.mounted);
  }

  /* Hot-swap card 1 while suspended -> stays unmounted */
  g_hw1.present = false;
  os_block_backend_notify_event(g_hw1.port, OS_BLOCK_EV_MEDIA_REMOVED);
  g_hw1.media_gen++;
  g_hw1.present = true;
  os_block_backend_notify_event(g_hw1.port, OS_BLOCK_EV_MEDIA_INSERTED);
  TEST_CHECK(wait_condition_ms(pred_aux_suspended_hotplug_seen, 1000u));
  Sleep(25);
  TEST_CHECK(!vfs_sim_is_mounted("/mnt/sd1"));

  /* Meanwhile hot-swap card 0 -> unmounts & remounts cleanly! */
  g_hw0.present = false;
  os_block_backend_notify_event(g_hw0.port, OS_BLOCK_EV_MEDIA_REMOVED);
  g_hw0.media_gen++;
  g_hw0.present = true;
  os_block_backend_notify_event(g_hw0.port, OS_BLOCK_EV_MEDIA_INSERTED);
  TEST_CHECK(wait_condition_ms(pred_sd_remounted_twice, 1000u));
  TEST_CHECK(vfs_sim_is_mounted("/mnt/sd0") && !vfs_sim_is_mounted("/mnt/sd1"));

  /* Resume card 1 -> remounts at /mnt/sd1 without disturbing /mnt/sd0 */
  TEST_CHECK(os_block_automount_resume(&k_aux).code == OS_OK);
  TEST_CHECK(vfs_sim_is_mounted("/mnt/sd0") && vfs_sim_is_mounted("/mnt/sd1"));
  TEST_CHECK(os_block_automount_worker_spawn_count() == 1u);

  /* 13) Stop ONLY card 0 -> card 1 keeps running on the SAME shared worker!
   *     Also verify P1-1 snapshot safety under ASan: info captured BEFORE
   *     stop_alias() frees the slot remains safely readable afterward!
   */
  {
    os_block_automount_info snap0;
    char snap_dev0[32];
    char snap_mp0[32];
    TEST_CHECK(os_block_automount_get_info_alias(&k_sd, &snap0,
                                                 snap_dev0, sizeof(snap_dev0),
                                                 snap_mp0, sizeof(snap_mp0)).code ==
               OS_OK);
    TEST_CHECK(os_block_automount_stop_alias(&k_sd).code == OS_OK);
    TEST_CHECK(strcmp(snap0.dev_path, "/dev/sd0") == 0);
    TEST_CHECK(strcmp(snap0.mount_point, "/mnt/sd0") == 0);
  }
  TEST_CHECK(os_block_automount_count() == 1u);
  TEST_CHECK(!vfs_sim_is_mounted("/mnt/sd0") && vfs_sim_is_mounted("/mnt/sd1"));
  {
    char dev_buf[32] = "dirty";
    char mp_buf[32] = "dirty";
    TEST_CHECK(os_block_automount_get_info_alias(&k_sd, &info,
                                                 dev_buf, sizeof(dev_buf),
                                                 mp_buf, sizeof(mp_buf)).code ==
               OS_NOT_FOUND);
    TEST_CHECK(info.dev_path == NULL && info.mount_point == NULL);
    TEST_CHECK(dev_buf[0] == '\0' && mp_buf[0] == '\0');
  }
  TEST_CHECK(os_block_automount_stop_alias(&k_sd).code == OS_NOT_FOUND);

  g_hw1.present = false;
  os_block_backend_notify_event(g_hw1.port, OS_BLOCK_EV_MEDIA_REMOVED);
  TEST_CHECK(wait_condition_ms(pred_aux_removed_three, 1000u));
  TEST_CHECK(!vfs_sim_is_mounted("/mnt/sd1"));
  TEST_CHECK(os_block_automount_worker_spawn_count() == 1u);

  /* Stop last remaining card -> worker cleanly exits */
  TEST_CHECK(os_block_automount_stop_path("/dev/typed/auxcard").code == OS_OK);
  TEST_CHECK(os_block_automount_count() == 0u);

  /* 14) Restart both cards explicitly via start + start_path -> spawns exactly
   *     1 new shared worker (spawn_count == 2), then stop-all leaves 0 leaks
   *     and pre-stop snapshots remain valid (zero UAF under ASan)!
   */
  g_hw0.present = true;
  g_hw1.present = true;
  TEST_CHECK(os_block_automount_start(&k_sd, "/mnt/sd0", "vfat").code == OS_OK);
  TEST_CHECK(os_block_automount_start_path("/dev/typed/auxcard", "/mnt/sd1",
                                           "vfat").code == OS_OK);
  TEST_CHECK(os_block_automount_count() == 2u);
  TEST_CHECK(os_block_automount_worker_spawn_count() == 2u);
  TEST_CHECK(wait_condition_ms(pred_both_cards_mounted, 1000u));
  {
    os_block_automount_info snap0;
    os_block_automount_info snap1;
    char dev0[32];
    char mp0[32];
    char dev1[32];
    char mp1[32];
    TEST_CHECK(os_block_automount_get_info_alias(&k_sd, &snap0,
                                                 dev0, sizeof(dev0),
                                                 mp0, sizeof(mp0)).code == OS_OK);
    TEST_CHECK(os_block_automount_get_info_alias(&k_aux, &snap1,
                                                 dev1, sizeof(dev1),
                                                 mp1, sizeof(mp1)).code == OS_OK);
    TEST_CHECK(os_block_automount_stop_all().code == OS_OK);
    TEST_CHECK(strcmp(snap0.dev_path, "/dev/sd0") == 0);
    TEST_CHECK(strcmp(snap0.mount_point, "/mnt/sd0") == 0);
    TEST_CHECK(strcmp(snap1.dev_path, "/dev/sd1") == 0);
    TEST_CHECK(strcmp(snap1.mount_point, "/mnt/sd1") == 0);
  }
  TEST_CHECK(os_block_automount_count() == 0u);
  TEST_CHECK(!vfs_sim_is_mounted("/mnt/sd0") && !vfs_sim_is_mounted("/mnt/sd1"));

  /* 15) Long mount_point (> 64 chars) & long fstype (> 32 chars) via packed
   *     C99 flexible array succeeds cleanly with zero fixed path cap!
   */
  {
    const char *long_mp =
      "/mnt/removable/storage/department_alpha/sub_slot_0/very_long_mount_point_over_64_chars";
    const char *long_fs = "custom_long_filesystem_type_name_40chars";
    char small_mp[16];
    char full_mp[128];
    char full_dev[32];

    TEST_CHECK(strlen(long_mp) > 64u);
    TEST_CHECK(os_block_automount_start(&k_sd, long_mp, long_fs).code == OS_OK);
    TEST_CHECK(wait_condition_ms(pred_mounted, 1000u));

    /* Small caller buffer truncates safely & reports exact untruncated length */
    TEST_CHECK(os_block_automount_get_info_alias(&k_sd, &info,
                                                 full_dev, sizeof(full_dev),
                                                 small_mp, sizeof(small_mp)).code ==
               OS_OK);
    TEST_CHECK(info.mount_point_len == strlen(long_mp));
    TEST_CHECK(strlen(small_mp) == sizeof(small_mp) - 1u);
    TEST_CHECK(strncmp(small_mp, long_mp, sizeof(small_mp) - 1u) == 0);

    /* Full caller buffer retrieves exact untruncated mount_point & dev_path */
    TEST_CHECK(os_block_automount_get_info_alias(&k_sd, &info,
                                                 full_dev, sizeof(full_dev),
                                                 full_mp, sizeof(full_mp)).code ==
               OS_OK);
    TEST_CHECK(strcmp(info.dev_path, "/dev/sd0") == 0);
    TEST_CHECK(strcmp(info.mount_point, long_mp) == 0);
    TEST_CHECK(vfs_sim_is_mounted(long_mp));

    TEST_CHECK(os_block_automount_stop_all().code == OS_OK);
    TEST_CHECK(os_block_automount_count() == 0u);
    TEST_CHECK(!vfs_sim_is_mounted(long_mp));
  }

  os_platform_reset();
  host_fs_reset_blockdrivers();

  printf("typed_block_automount: PASS\n");
  return 0;
}
