#ifndef _CRT_SECURE_NO_WARNINGS
#  define _CRT_SECURE_NO_WARNINGS
#endif
#define OS_TYPED_ALLOW_STORAGE_HEADERS 1

#include <nuttx/typed/backend/block.h>
#include <nuttx/typed/backend/block_storage.h>
#include <nuttx/typed/backend/uart.h>
#include <nuttx/typed/backend/uart_storage.h>
#include <nuttx/typed/block.h>
#include <nuttx/typed/dma.h>
#include <nuttx/typed/driver.h>
#include <nuttx/typed/platform.h>
#include <nuttx/typed/provider.h>
#include <nuttx/typed/types.h>
#include <nuttx/typed/uart.h>
#include <nuttx/typed/usb_spec.h>

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

_Static_assert(OS_DTB_FDT_MAGIC == UINT32_C(0xd00dfeed), "FDT magic");
_Static_assert(OS_DTB_FORMAT_VERSION == UINT32_C(2), "DTB format version");
_Static_assert(sizeof(os_uart_dev) > 0u, "os_uart_dev must be complete");
_Static_assert(sizeof(os_uart_family_config_t) > 0u, "os_uart_family_config_t must be complete");
_Static_assert(sizeof(os_block_dev) > 0u, "os_block_dev must be complete");
_Static_assert(sizeof(os_block_family_config_t) > 0u, "os_block_family_config_t must be complete");
_Static_assert(sizeof(os_memory_window) > 0u, "os_memory_window must be complete");
_Static_assert(sizeof(os_dtb_bytes) >= 8u, "os_dtb_bytes must be complete");
_Static_assert(sizeof(os_usb_setup_packet) == 8u, "os_usb_setup_packet must be 8 bytes");

#define FDT_MAGIC       UINT32_C(0xd00dfeed)
#define FDT_BEGIN_NODE  UINT32_C(1)
#define FDT_END_NODE    UINT32_C(2)
#define FDT_PROP        UINT32_C(3)
#define FDT_NOP         UINT32_C(4)
#define FDT_END         UINT32_C(9)
#define MAX_FDT_DEPTH   16u
#define MAX_DTB_FILE    (4u * 1024u * 1024u)

static uint32_t read_be32(const uint8_t *p)
{
  return ((uint32_t)p[0] << 24) |
         ((uint32_t)p[1] << 16) |
         ((uint32_t)p[2] << 8) |
         (uint32_t)p[3];
}

static uint64_t read_be64(const uint8_t *p)
{
  return ((uint64_t)read_be32(p) << 32) | (uint64_t)read_be32(p + 4);
}

static void write_be32(uint8_t *p, uint32_t v)
{
  p[0] = (uint8_t)((v >> 24) & 0xFFu);
  p[1] = (uint8_t)((v >> 16) & 0xFFu);
  p[2] = (uint8_t)((v >> 8) & 0xFFu);
  p[3] = (uint8_t)(v & 0xFFu);
}

static uint32_t crc32_ieee_update(uint32_t crc, const uint8_t *data, size_t len)
{
  size_t i;
  for (i = 0u; i < len; i++)
    {
      uint32_t b = (uint32_t)data[i];
      int bit;
      crc ^= b;
      for (bit = 0; bit < 8; bit++)
        {
          if ((crc & 1u) != 0u)
            {
              crc = (crc >> 1) ^ UINT32_C(0xEDB88320);
            }
          else
            {
              crc >>= 1;
            }
        }
    }
  return crc;
}

static uint32_t crc32_ieee_zeroed_slot(const uint8_t *buf,
                                       uint32_t total_size,
                                       uint32_t crc_offset)
{
  static const uint8_t zeros[4] = { 0u, 0u, 0u, 0u };
  uint32_t crc = UINT32_C(0xFFFFFFFF);
  crc = crc32_ieee_update(crc, buf, (size_t)crc_offset);
  crc = crc32_ieee_update(crc, zeros, 4u);
  crc = crc32_ieee_update(crc, buf + crc_offset + 4u,
                          (size_t)(total_size - crc_offset - 4u));
  return crc ^ UINT32_C(0xFFFFFFFF);
}

static bool valid_utf8(const uint8_t *s, size_t len)
{
  size_t i = 0u;
  while (i < len)
    {
      uint8_t b0 = s[i];
      if (b0 <= 0x7Fu)
        {
          i += 1u;
        }
      else if ((b0 & 0xE0u) == 0xC0u)
        {
          if (i + 1u >= len || b0 < 0xC2u || (s[i + 1u] & 0xC0u) != 0x80u)
            {
              return false;
            }
          i += 2u;
        }
      else if ((b0 & 0xF0u) == 0xE0u)
        {
          if (i + 2u >= len ||
              (s[i + 1u] & 0xC0u) != 0x80u ||
              (s[i + 2u] & 0xC0u) != 0x80u)
            {
              return false;
            }
          if ((b0 == 0xE0u && s[i + 1u] < 0xA0u) ||
              (b0 == 0xEDu && s[i + 1u] >= 0xA0u))
            {
              return false;
            }
          i += 3u;
        }
      else if ((b0 & 0xF8u) == 0xF0u)
        {
          if (i + 3u >= len ||
              b0 > 0xF4u ||
              (s[i + 1u] & 0xC0u) != 0x80u ||
              (s[i + 2u] & 0xC0u) != 0x80u ||
              (s[i + 3u] & 0xC0u) != 0x80u)
            {
              return false;
            }
          if ((b0 == 0xF0u && s[i + 1u] < 0x90u) ||
              (b0 == 0xF4u && s[i + 1u] > 0x8Fu))
            {
              return false;
            }
          i += 4u;
        }
      else
        {
          return false;
        }
    }
  return true;
}

typedef struct fdt_prop_item
{
  const char *name;
  const uint8_t *data;
  uint32_t len;
  uint32_t data_offset;
} fdt_prop_item;

typedef struct fdt_node_item
{
  char *name;
  char *path;
  fdt_prop_item *props;
  size_t prop_count;
  size_t prop_cap;
  struct fdt_node_item **children;
  size_t child_count;
  size_t child_cap;
} fdt_node_item;

typedef struct decoded_fdt
{
  uint32_t fdt_magic;
  uint32_t fdt_totalsize;
  uint32_t fdt_off_dt_struct;
  uint32_t fdt_off_dt_strings;
  uint32_t fdt_off_mem_rsvmap;
  uint32_t fdt_version;
  uint32_t fdt_last_comp_version;
  uint32_t fdt_boot_cpuid_phys;
  uint32_t fdt_size_dt_strings;
  uint32_t fdt_size_dt_struct;
  fdt_node_item *root;
} decoded_fdt;

static fdt_node_item *alloc_node(const char *name, const char *path)
{
  fdt_node_item *n = (fdt_node_item *)calloc(1u, sizeof(fdt_node_item));
  if (n == NULL)
    {
      return NULL;
    }
  n->name = (char *)malloc(strlen(name) + 1u);
  n->path = (char *)malloc(strlen(path) + 1u);
  if (n->name == NULL || n->path == NULL)
    {
      free(n->name);
      free(n->path);
      free(n);
      return NULL;
    }
  memcpy(n->name, name, strlen(name) + 1u);
  memcpy(n->path, path, strlen(path) + 1u);
  return n;
}

static void free_node(fdt_node_item *n)
{
  size_t i;
  if (n == NULL)
    {
      return;
    }
  for (i = 0u; i < n->child_count; i++)
    {
      free_node(n->children[i]);
    }
  free(n->children);
  free(n->props);
  free(n->name);
  free(n->path);
  free(n);
}

static bool add_prop(fdt_node_item *node, const char *name,
                     const uint8_t *data, uint32_t len, uint32_t data_offset)
{
  size_t i;
  fdt_prop_item *next;
  for (i = 0u; i < node->prop_count; i++)
    {
      if (strcmp(node->props[i].name, name) == 0)
        {
          return false;
        }
    }
  if (node->prop_count == node->prop_cap)
    {
      size_t new_cap = node->prop_cap == 0u ? 8u : node->prop_cap * 2u;
      next = (fdt_prop_item *)realloc(node->props, new_cap * sizeof(fdt_prop_item));
      if (next == NULL)
        {
          return false;
        }
      node->props = next;
      node->prop_cap = new_cap;
    }
  node->props[node->prop_count].name = name;
  node->props[node->prop_count].data = data;
  node->props[node->prop_count].len = len;
  node->props[node->prop_count].data_offset = data_offset;
  node->prop_count++;
  return true;
}

static const fdt_prop_item *find_prop(const fdt_node_item *node, const char *name)
{
  size_t i;
  for (i = 0u; i < node->prop_count; i++)
    {
      if (strcmp(node->props[i].name, name) == 0)
        {
          return &node->props[i];
        }
    }
  return NULL;
}

static bool add_child(fdt_node_item *parent, fdt_node_item *child)
{
  size_t i;
  fdt_node_item **next;
  for (i = 0u; i < parent->child_count; i++)
    {
      if (strcmp(parent->children[i]->name, child->name) == 0)
        {
          return false;
        }
    }
  if (parent->child_count == parent->child_cap)
    {
      size_t new_cap = parent->child_cap == 0u ? 8u : parent->child_cap * 2u;
      next = (fdt_node_item **)realloc(parent->children, new_cap * sizeof(fdt_node_item *));
      if (next == NULL)
        {
          return false;
        }
      parent->children = next;
      parent->child_cap = new_cap;
    }
  parent->children[parent->child_count++] = child;
  return true;
}

static bool ranges_overlap(uint64_t a_start, uint64_t a_end,
                           uint64_t b_start, uint64_t b_end)
{
  return a_start < b_end && b_start < a_end;
}

static bool decode_platform_dtb(const uint8_t *buf, size_t len,
                                decoded_fdt *out,
                                char *err, size_t err_cap)
{
  const uint8_t *fdt;
  uint32_t fdt_size;
  const uint8_t *struct_blk;
  const uint8_t *strings_blk;
  uint32_t pos = 0u;
  bool rsv_ok = false;
  bool ended = false;
  fdt_node_item *stack[MAX_FDT_DEPTH];
  uint32_t depth = 0u;
  const fdt_prop_item *crc_prop;
  const fdt_prop_item *ver_prop;
  const fdt_prop_item *fp_prop;
  const fdt_prop_item *ov_prop;
  const fdt_prop_item *der_prop;
  const fdt_prop_item *ch_prop;
  uint32_t expected_crc;
  uint32_t actual_crc;

  memset(out, 0, sizeof(*out));
  if (buf == NULL || len < 40u)
    {
      snprintf(err, err_cap, "buffer smaller than 40-byte FDT header");
      return false;
    }

  fdt = buf;
  out->fdt_magic = read_be32(fdt + 0x00u);
  out->fdt_totalsize = read_be32(fdt + 0x04u);
  out->fdt_off_dt_struct = read_be32(fdt + 0x08u);
  out->fdt_off_dt_strings = read_be32(fdt + 0x0Cu);
  out->fdt_off_mem_rsvmap = read_be32(fdt + 0x10u);
  out->fdt_version = read_be32(fdt + 0x14u);
  out->fdt_last_comp_version = read_be32(fdt + 0x18u);
  out->fdt_boot_cpuid_phys = read_be32(fdt + 0x1Cu);
  out->fdt_size_dt_strings = read_be32(fdt + 0x20u);
  out->fdt_size_dt_struct = read_be32(fdt + 0x24u);

  if (out->fdt_magic != FDT_MAGIC)
    {
      snprintf(err, err_cap, "invalid FDT magic 0x%08x", out->fdt_magic);
      return false;
    }
  if (out->fdt_totalsize < 40u || (size_t)out->fdt_totalsize != len)
    {
      snprintf(err, err_cap, "FDT totalsize %u != buffer len %zu",
               out->fdt_totalsize, len);
      return false;
    }
  fdt_size = out->fdt_totalsize;

  if (out->fdt_version < 17u || out->fdt_last_comp_version < 16u ||
      out->fdt_last_comp_version > 17u ||
      out->fdt_version < out->fdt_last_comp_version)
    {
      snprintf(err, err_cap, "unsupported FDT version %u/%u",
               out->fdt_version, out->fdt_last_comp_version);
      return false;
    }
  if (out->fdt_off_dt_struct < 40u || (out->fdt_off_dt_struct & 3u) != 0u ||
      (out->fdt_size_dt_struct & 3u) != 0u ||
      (uint64_t)out->fdt_off_dt_struct + (uint64_t)out->fdt_size_dt_struct > fdt_size)
    {
      snprintf(err, err_cap, "invalid FDT struct bounds");
      return false;
    }
  if (out->fdt_off_dt_strings < 40u ||
      (uint64_t)out->fdt_off_dt_strings + (uint64_t)out->fdt_size_dt_strings > fdt_size)
    {
      snprintf(err, err_cap, "invalid FDT strings bounds");
      return false;
    }
  if (out->fdt_off_mem_rsvmap < 40u || out->fdt_off_mem_rsvmap >= fdt_size ||
      (out->fdt_off_mem_rsvmap & 7u) != 0u)
    {
      snprintf(err, err_cap, "invalid FDT mem_rsvmap offset");
      return false;
    }

  uint64_t rsv_pos = (uint64_t)out->fdt_off_mem_rsvmap;
  uint64_t rsv_start;
  uint64_t rsv_end;
  uint64_t struct_start;
  uint64_t struct_end;
  uint64_t strings_start;
  uint64_t strings_end;
  while (rsv_pos + 16ULL <= (uint64_t)fdt_size)
    {
      uint64_t addr = read_be64(fdt + (size_t)rsv_pos);
      uint64_t sz = read_be64(fdt + (size_t)rsv_pos + 8u);
      rsv_pos += 16ULL;
      if (addr == 0u && sz == 0u)
        {
          rsv_ok = true;
          break;
        }
    }
  if (!rsv_ok)
    {
      snprintf(err, err_cap, "unterminated FDT reservation map");
      return false;
    }

  rsv_start = (uint64_t)out->fdt_off_mem_rsvmap;
  rsv_end = rsv_pos;
  struct_start = (uint64_t)out->fdt_off_dt_struct;
  struct_end = struct_start + (uint64_t)out->fdt_size_dt_struct;
  strings_start = (uint64_t)out->fdt_off_dt_strings;
  strings_end = strings_start + (uint64_t)out->fdt_size_dt_strings;
  if (ranges_overlap(rsv_start, rsv_end, struct_start, struct_end) ||
      ranges_overlap(rsv_start, rsv_end, strings_start, strings_end) ||
      ranges_overlap(struct_start, struct_end, strings_start, strings_end))
    {
      snprintf(err, err_cap, "overlapping FDT blocks");
      return false;
    }

  struct_blk = fdt + out->fdt_off_dt_struct;
  strings_blk = fdt + out->fdt_off_dt_strings;

  while (pos < out->fdt_size_dt_struct)
    {
      uint32_t token;
      if (pos + 4u > out->fdt_size_dt_struct)
        {
          snprintf(err, err_cap, "truncated FDT token");
          free_node(out->root);
          out->root = NULL;
          return false;
        }
      token = read_be32(struct_blk + pos);
      pos += 4u;

      if (token == FDT_BEGIN_NODE)
        {
          uint32_t start = pos;
          uint32_t name_len;
          const char *raw_name;
          uint32_t padded;
          while (pos < out->fdt_size_dt_struct && struct_blk[pos] != 0u)
            {
              pos++;
            }
          if (pos >= out->fdt_size_dt_struct)
            {
              snprintf(err, err_cap, "unterminated FDT node name");
              free_node(out->root);
              out->root = NULL;
              return false;
            }
          name_len = pos - start;
          raw_name = (const char *)(struct_blk + start);
          if (!valid_utf8(struct_blk + start, name_len))
            {
              snprintf(err, err_cap, "invalid UTF-8 in node name");
              free_node(out->root);
              out->root = NULL;
              return false;
            }
          padded = ((pos + 1u) + 3u) & ~3u;
          if (padded > out->fdt_size_dt_struct)
            {
              snprintf(err, err_cap, "node name padding exceeds struct block");
              free_node(out->root);
              out->root = NULL;
              return false;
            }
          pos = padded;

          if (depth == 0u)
            {
              if (name_len != 0u || out->root != NULL)
                {
                  snprintf(err, err_cap, "invalid FDT root node");
                  free_node(out->root);
                  out->root = NULL;
                  return false;
                }
              out->root = alloc_node("/", "/");
              if (out->root == NULL)
                {
                  snprintf(err, err_cap, "oom");
                  return false;
                }
              stack[depth++] = out->root;
            }
          else
            {
              fdt_node_item *parent = stack[depth - 1u];
              fdt_node_item *child;
              size_t plen = strlen(parent->path);
              size_t path_cap = plen + 1u + name_len + 1u;
              char *child_path;
              if (name_len == 0u || depth >= MAX_FDT_DEPTH ||
                  memchr(raw_name, '/', name_len) != NULL)
                {
                  snprintf(err, err_cap, "invalid FDT child node name or depth");
                  free_node(out->root);
                  out->root = NULL;
                  return false;
                }
              child_path = (char *)malloc(path_cap);
              if (child_path == NULL)
                {
                  snprintf(err, err_cap, "oom");
                  free_node(out->root);
                  out->root = NULL;
                  return false;
                }
              if (strcmp(parent->path, "/") == 0)
                {
                  snprintf(child_path, path_cap, "/%s", raw_name);
                }
              else
                {
                  snprintf(child_path, path_cap, "%s/%s", parent->path, raw_name);
                }
              child = alloc_node(raw_name, child_path);
              free(child_path);
              if (child == NULL || !add_child(parent, child))
                {
                  free_node(child);
                  snprintf(err, err_cap, "duplicate child node or oom");
                  free_node(out->root);
                  out->root = NULL;
                  return false;
                }
              stack[depth++] = child;
            }
        }
      else if (token == FDT_END_NODE)
        {
          if (depth == 0u)
            {
              snprintf(err, err_cap, "unmatched FDT_END_NODE");
              free_node(out->root);
              out->root = NULL;
              return false;
            }
          depth--;
        }
      else if (token == FDT_PROP)
        {
          uint32_t prop_len;
          uint32_t nameoff;
          uint32_t s_end;
          uint32_t padded;
          const char *prop_name;
          if (depth == 0u || pos + 8u > out->fdt_size_dt_struct)
            {
              snprintf(err, err_cap, "invalid FDT_PROP header");
              free_node(out->root);
              out->root = NULL;
              return false;
            }
          prop_len = read_be32(struct_blk + pos);
          nameoff = read_be32(struct_blk + pos + 4u);
          pos += 8u;
          if ((uint64_t)pos + (uint64_t)prop_len > (uint64_t)out->fdt_size_dt_struct)
            {
              snprintf(err, err_cap, "FDT_PROP payload out of bounds");
              free_node(out->root);
              out->root = NULL;
              return false;
            }
          if (nameoff >= out->fdt_size_dt_strings)
            {
              snprintf(err, err_cap, "FDT_PROP nameoff out of bounds");
              free_node(out->root);
              out->root = NULL;
              return false;
            }
          s_end = nameoff;
          while (s_end < out->fdt_size_dt_strings && strings_blk[s_end] != 0u)
            {
              s_end++;
            }
          if (s_end >= out->fdt_size_dt_strings ||
              s_end == nameoff ||
              !valid_utf8(strings_blk + nameoff, s_end - nameoff))
            {
              snprintf(err, err_cap, "invalid FDT_PROP string");
              free_node(out->root);
              out->root = NULL;
              return false;
            }
          prop_name = (const char *)(strings_blk + nameoff);
          if (!add_prop(stack[depth - 1u], prop_name, struct_blk + pos, prop_len,
                        out->fdt_off_dt_struct + pos))
            {
              snprintf(err, err_cap, "duplicate property '%s'", prop_name);
              free_node(out->root);
              out->root = NULL;
              return false;
            }
          padded = (uint32_t)(((uint64_t)pos + (uint64_t)prop_len + 3ULL) & ~3ULL);
          if (padded > out->fdt_size_dt_struct)
            {
              snprintf(err, err_cap, "FDT_PROP padding out of bounds");
              free_node(out->root);
              out->root = NULL;
              return false;
            }
          pos = padded;
        }
      else if (token == FDT_NOP)
        {
          continue;
        }
      else if (token == FDT_END)
        {
          if (depth != 0u)
            {
              snprintf(err, err_cap, "FDT_END with unclosed nodes");
              free_node(out->root);
              out->root = NULL;
              return false;
            }
          if (pos != out->fdt_size_dt_struct)
            {
              snprintf(err, err_cap, "trailing data after FDT_END");
              free_node(out->root);
              out->root = NULL;
              return false;
            }
          ended = true;
          break;
        }
      else
        {
          snprintf(err, err_cap, "unknown FDT token 0x%08x", token);
          free_node(out->root);
          out->root = NULL;
          return false;
        }
    }

  if (!ended || out->root == NULL)
    {
      snprintf(err, err_cap, "missing FDT_END or root node");
      free_node(out->root);
      out->root = NULL;
      return false;
    }

  crc_prop = find_prop(out->root, "crc32");
  ver_prop = find_prop(out->root, "format-version");
  fp_prop = find_prop(out->root, "firmware-fingerprint");
  ov_prop = find_prop(out->root, "is-overlay");
  der_prop = find_prop(out->root, "is-derived");
  ch_prop = find_prop(out->root, "clock-hash");
  if (crc_prop == NULL || crc_prop->len != 4u)
    {
      snprintf(err, err_cap, "missing or invalid root crc32");
      free_node(out->root);
      out->root = NULL;
      return false;
    }
  expected_crc = read_be32(crc_prop->data);
  actual_crc = crc32_ieee_zeroed_slot(buf, fdt_size, crc_prop->data_offset);
  if (actual_crc != expected_crc)
    {
      snprintf(err, err_cap, "CRC32 mismatch: got 0x%08x expected 0x%08x",
               actual_crc, expected_crc);
      free_node(out->root);
      out->root = NULL;
      return false;
    }

  if (ver_prop == NULL || ver_prop->len != 4u ||
      read_be32(ver_prop->data) != OS_DTB_FORMAT_VERSION)
    {
      snprintf(err, err_cap, "missing or unsupported format-version");
      free_node(out->root);
      out->root = NULL;
      return false;
    }

  if (ch_prop != NULL && ch_prop->len != OS_DTB_CLOCK_HASH_BYTES)
    {
      snprintf(err, err_cap, "invalid clock-hash length");
      free_node(out->root);
      out->root = NULL;
      return false;
    }

  if (ov_prop != NULL)
    {
      if (ov_prop->len != 4u || read_be32(ov_prop->data) != 1u)
        {
          snprintf(err, err_cap, "invalid is-overlay value");
          free_node(out->root);
          out->root = NULL;
          return false;
        }
      if (fp_prop != NULL || der_prop != NULL)
        {
          snprintf(err, err_cap,
                   "overlay DTB forbids firmware-fingerprint and is-derived");
          free_node(out->root);
          out->root = NULL;
          return false;
        }
    }
  else if (fp_prop != NULL && fp_prop->len != OS_DTB_FINGERPRINT_BYTES)
    {
      snprintf(err, err_cap, "invalid firmware-fingerprint length");
      free_node(out->root);
      out->root = NULL;
      return false;
    }

  return true;
}

static void print_json_str(const char *s, size_t len)
{
  size_t i;
  putchar('"');
  for (i = 0u; i < len; i++)
    {
      unsigned char ch = (unsigned char)s[i];
      switch (ch)
        {
          case '"':
            fputs("\\\"", stdout);
            break;
          case '\\':
            fputs("\\\\", stdout);
            break;
          case '\n':
            fputs("\\n", stdout);
            break;
          case '\r':
            fputs("\\r", stdout);
            break;
          case '\t':
            fputs("\\t", stdout);
            break;
          default:
            if (ch < 0x20u)
              {
                printf("\\u%04x", (unsigned)ch);
              }
            else
              {
                putchar((int)ch);
              }
            break;
        }
    }
  putchar('"');
}

static bool is_known_non_string_prop(const char *name)
{
  static const char *const k_non_str[] =
  {
    "crc32", "format-version", "firmware-fingerprint",
    "is-overlay", "clock-hash",
    "phandle", "parent", "console-phandle", "count",
    "init-level", "is-derived", "provider", "kind",
    "bytes", "align", "access", "cache-policy",
    "cache-line-bytes", "cpu-base", "dma-base", "size", "master-mask"
  };
  size_t i;
  for (i = 0u; i < sizeof(k_non_str) / sizeof(k_non_str[0]); i++)
    {
      if (strcmp(name, k_non_str[i]) == 0)
        {
          return true;
        }
    }
  return false;
}

static bool is_clean_cstring(const char *node_path,
                             const char *prop_name,
                             const uint8_t *data,
                             uint32_t len)
{
  uint32_t i;
  bool is_alias = strcmp(node_path, "/aliases") == 0;
  if (!is_alias && is_known_non_string_prop(prop_name))
    {
      return false;
    }
  if (len == 0u || data[len - 1u] != 0u)
    {
      return false;
    }
  for (i = 0u; i + 1u < len; i++)
    {
      if (data[i] == 0u)
        {
          return false;
        }
      if (data[i] < 0x20u && data[i] != '\t' && data[i] != '\n' && data[i] != '\r')
        {
          return false;
        }
    }
  return valid_utf8(data, len - 1u);
}

static void print_node_json(const fdt_node_item *node)
{
  size_t i;
  fputs("{\"name\":", stdout);
  print_json_str(node->name, strlen(node->name));
  fputs(",\"path\":", stdout);
  print_json_str(node->path, strlen(node->path));
  fputs(",\"properties\":{", stdout);
  for (i = 0u; i < node->prop_count; i++)
    {
      const fdt_prop_item *p = &node->props[i];
      uint32_t j;
      if (i > 0u)
        {
          putchar(',');
        }
      print_json_str(p->name, strlen(p->name));
      printf(":{\"length\":%u,\"hex\":\"", p->len);
      for (j = 0u; j < p->len; j++)
        {
          printf("%02x", (unsigned)p->data[j]);
        }
      putchar('"');
      if (p->len == 4u)
        {
          printf(",\"u32\":%u", read_be32(p->data));
        }
      else if (p->len == 8u)
        {
          printf(",\"u64\":%llu", (unsigned long long)read_be64(p->data));
        }
      if (is_clean_cstring(node->path, p->name, p->data, p->len))
        {
          fputs(",\"string\":", stdout);
          print_json_str((const char *)p->data, p->len - 1u);
        }
      putchar('}');
    }
  fputs("},\"nodes\":{", stdout);
  for (i = 0u; i < node->child_count; i++)
    {
      if (i > 0u)
        {
          putchar(',');
        }
      print_json_str(node->children[i]->name, strlen(node->children[i]->name));
      putchar(':');
      print_node_json(node->children[i]);
    }
  fputs("}}", stdout);
}

static void print_decoded_json(const decoded_fdt *d)
{
  fputs("{\"header\":{", stdout);
  printf("\"magic\":\"0x%08x\",", d->fdt_magic);
  printf("\"totalSize\":%u,", d->fdt_totalsize);
  printf("\"version\":%u,", d->fdt_version);
  printf("\"lastCompVersion\":%u,", d->fdt_last_comp_version);
  printf("\"bootCpuidPhys\":%u,", d->fdt_boot_cpuid_phys);
  printf("\"offDtStruct\":%u,", d->fdt_off_dt_struct);
  printf("\"sizeDtStruct\":%u,", d->fdt_size_dt_struct);
  printf("\"offDtStrings\":%u,", d->fdt_off_dt_strings);
  printf("\"sizeDtStrings\":%u,", d->fdt_size_dt_strings);
  printf("\"offMemRsvmap\":%u", d->fdt_off_mem_rsvmap);
  fputs("},\"root\":", stdout);
  print_node_json(d->root);
  fputs("}\n", stdout);
}

typedef struct fdt_builder
{
  uint8_t sblk[2048];
  size_t slen;
  uint8_t str[512];
  size_t str_len;
  uint32_t crc_sblk_off;
  bool has_crc_slot;
} fdt_builder;

static void fb_word(fdt_builder *fb, uint32_t w)
{
  write_be32(fb->sblk + fb->slen, w);
  fb->slen += 4u;
}

static uint32_t fb_intern_str(fdt_builder *fb, const char *s)
{
  size_t off = 0u;
  size_t nlen = strlen(s) + 1u;
  while (off < fb->str_len)
    {
      const char *cur = (const char *)(fb->str + off);
      size_t clen = strlen(cur) + 1u;
      if (strcmp(cur, s) == 0)
        {
          return (uint32_t)off;
        }
      off += clen;
    }
  memcpy(fb->str + fb->str_len, s, nlen);
  off = fb->str_len;
  fb->str_len += nlen;
  return (uint32_t)off;
}

static void fb_begin(fdt_builder *fb, const char *name)
{
  size_t nlen = strlen(name) + 1u;
  fb_word(fb, FDT_BEGIN_NODE);
  memcpy(fb->sblk + fb->slen, name, nlen);
  fb->slen += nlen;
  while ((fb->slen & 3u) != 0u)
    {
      fb->sblk[fb->slen++] = 0u;
    }
}

static void fb_end(fdt_builder *fb)
{
  fb_word(fb, FDT_END_NODE);
}

static void fb_prop_u32(fdt_builder *fb, const char *name, uint32_t val)
{
  uint32_t soff = fb_intern_str(fb, name);
  fb_word(fb, FDT_PROP);
  fb_word(fb, 4u);
  fb_word(fb, soff);
  fb_word(fb, val);
}

static void fb_prop_bytes(fdt_builder *fb, const char *name,
                          const uint8_t *data, size_t len)
{
  uint32_t soff = fb_intern_str(fb, name);
  fb_word(fb, FDT_PROP);
  fb_word(fb, (uint32_t)len);
  fb_word(fb, soff);
  memcpy(fb->sblk + fb->slen, data, len);
  fb->slen += len;
  while ((fb->slen & 3u) != 0u)
    {
      fb->sblk[fb->slen++] = 0u;
    }
}

static void fb_prop_str(fdt_builder *fb, const char *name, const char *val)
{
  fb_prop_bytes(fb, name, (const uint8_t *)val, strlen(val) + 1u);
}

static void fb_add_root_integrity(fdt_builder *fb)
{
  uint8_t fp[OS_DTB_FINGERPRINT_BYTES];
  uint32_t i;
  for (i = 0u; i < OS_DTB_FINGERPRINT_BYTES; i++)
    {
      fp[i] = (uint8_t)(0xA0u + i);
    }
  fb_prop_u32(fb, "format-version", OS_DTB_FORMAT_VERSION);
  fb->crc_sblk_off = (uint32_t)(fb->slen + 12u);
  fb->has_crc_slot = true;
  fb_prop_u32(fb, "crc32", 0u);
  fb_prop_bytes(fb, "firmware-fingerprint", fp, sizeof(fp));
}

static size_t finalize_selftest_fdt(const fdt_builder *fb,
                                    uint8_t *out,
                                    size_t out_cap,
                                    uint32_t *out_crc_off)
{
  uint32_t rsv_off = 40u;
  uint32_t struct_off = 56u;
  uint32_t strings_off = struct_off + (uint32_t)fb->slen;
  uint32_t fdt_size = strings_off + (uint32_t)fb->str_len;
  uint32_t crc_off = struct_off + fb->crc_sblk_off;

  if (fdt_size > out_cap)
    {
      return 0u;
    }

  memset(out, 0, fdt_size);
  write_be32(out + 0x00u, FDT_MAGIC);
  write_be32(out + 0x04u, fdt_size);
  write_be32(out + 0x08u, struct_off);
  write_be32(out + 0x0Cu, strings_off);
  write_be32(out + 0x10u, rsv_off);
  write_be32(out + 0x14u, 17u);
  write_be32(out + 0x18u, 16u);
  write_be32(out + 0x1Cu, 0u);
  write_be32(out + 0x20u, (uint32_t)fb->str_len);
  write_be32(out + 0x24u, (uint32_t)fb->slen);
  memcpy(out + struct_off, fb->sblk, fb->slen);
  memcpy(out + strings_off, fb->str, fb->str_len);

  if (fb->has_crc_slot)
    {
      uint32_t crc = crc32_ieee_zeroed_slot(out, fdt_size, crc_off);
      write_be32(out + crc_off, crc);
      if (out_crc_off != NULL)
        {
          *out_crc_off = crc_off;
        }
    }

  return fdt_size;
}

static size_t build_selftest_dtb(uint8_t *out, size_t out_cap, uint32_t *out_crc_off)
{
  fdt_builder fb;

  memset(&fb, 0, sizeof(fb));
  fb_begin(&fb, "");
  fb_add_root_integrity(&fb);
  fb_prop_str(&fb, "board", "selftest-board");
  fb_begin(&fb, "chosen");
  fb_prop_str(&fb, "console", "uart0");
  fb_prop_u32(&fb, "console-phandle", 2u);
  fb_end(&fb);
  fb_begin(&fb, "aliases");
  fb_prop_str(&fb, "debug", "uart0");
  fb_prop_str(&fb, "sdcard", "sd0");
  fb_end(&fb);
  fb_begin(&fb, "providers");
  fb_prop_u32(&fb, "count", 1u);
  fb_begin(&fb, "clk0");
  fb_prop_u32(&fb, "phandle", 1u);
  fb_prop_str(&fb, "symbol", "clk0");
  fb_end(&fb);
  fb_end(&fb);
  fb_begin(&fb, "devices");
  fb_prop_u32(&fb, "count", 3u);
  fb_begin(&fb, "uart0");
  fb_prop_u32(&fb, "phandle", 2u);
  fb_prop_u32(&fb, "init-level", 30u);
  fb_end(&fb);
  fb_begin(&fb, "flash0");
  fb_prop_u32(&fb, "phandle", 3u);
  fb_prop_u32(&fb, "parent", 2u);
  fb_prop_u32(&fb, "init-level", 40u);
  fb_end(&fb);
  fb_begin(&fb, "sd0");
  fb_prop_u32(&fb, "phandle", 4u);
  fb_prop_str(&fb, "compatible", "st,stm32h7-sdmmc");
  fb_prop_str(&fb, "family", "block");
  fb_prop_u32(&fb, "init-level", 30u);
  fb_begin(&fb, "family-config");
  fb_prop_str(&fb, "vfs_path", "/dev/sd0");
  fb_begin(&fb, "bounce_buf");
  fb_prop_str(&fb, "storage-name", "sd0_bounce");
  fb_prop_u32(&fb, "bytes", 4096u);
  fb_prop_u32(&fb, "align", 64u);
  fb_prop_str(&fb, "memory-domain", "SRAM_AXI");
  fb_end(&fb);
  fb_prop_u32(&fb, "bounce_bytes", 4096u);
  fb_prop_u32(&fb, "max_hz", 50000000u);
  fb_begin(&fb, "dma");
  fb_prop_u32(&fb, "tx_mode", OS_TRANSPORT_DMA);
  fb_prop_u32(&fb, "tx_master_id", 3u);
  fb_prop_u32(&fb, "tx_align_bytes", 4u);
  fb_prop_u32(&fb, "tx_max_step_bytes", 0x01FFFE00u);
  fb_prop_u32(&fb, "rx_mode", OS_TRANSPORT_DMA);
  fb_prop_u32(&fb, "rx_master_id", 3u);
  fb_prop_u32(&fb, "rx_align_bytes", 4u);
  fb_prop_u32(&fb, "rx_max_step_bytes", 0x01FFFE00u);
  fb_end(&fb);
  fb_end(&fb);
  fb_end(&fb);
  fb_end(&fb);
  fb_end(&fb);
  fb_word(&fb, FDT_END);

  return finalize_selftest_fdt(&fb, out, out_cap, out_crc_off);
}

static void expect_reject(const uint8_t *buf, size_t len, const char *label)
{
  decoded_fdt d;
  char err[256];
  if (decode_platform_dtb(buf, len, &d, err, sizeof(err)))
    {
      free_node(d.root);
      fprintf(stderr, "FAIL: malformed DTB '%s' was unexpectedly accepted\n", label);
      exit(1);
    }
}

static void expect_reject_with(const uint8_t *buf, size_t len,
                               const char *label, const char *expected_err)
{
  decoded_fdt d;
  char err[256];
  if (decode_platform_dtb(buf, len, &d, err, sizeof(err)))
    {
      free_node(d.root);
      fprintf(stderr, "FAIL: malformed DTB '%s' was unexpectedly accepted\n", label);
      exit(1);
    }
  if (expected_err != NULL && strstr(err, expected_err) == NULL)
    {
      fprintf(stderr, "FAIL: malformed DTB '%s' rejected with '%s', expected '%s'\n",
              label, err, expected_err);
      exit(1);
    }
}

static int run_selftest(void)
{
  uint8_t valid[4096];
  uint8_t mutated[4096];
  uint32_t crc_off = 0u;
  size_t len = build_selftest_dtb(valid, sizeof(valid), &crc_off);
  decoded_fdt d;
  char err[256];
  fdt_builder fb;
  size_t bad_len;

  if (len == 0u || !decode_platform_dtb(valid, len, &d, err, sizeof(err)))
    {
      fprintf(stderr, "FAIL: selftest valid DTB failed: %s\n", err);
      return 1;
    }

  if (d.fdt_magic != FDT_MAGIC ||
      d.root->child_count != 4u ||
      find_prop(d.root->children[1], "sdcard") == NULL ||
      strcmp((const char *)find_prop(d.root->children[1], "sdcard")->data, "sd0") != 0 ||
      strcmp(d.root->children[3]->name, "devices") != 0 ||
      d.root->children[3]->child_count != 3u ||
      strcmp(d.root->children[3]->children[2]->name, "sd0") != 0 ||
      find_prop(d.root->children[3]->children[2], "family") == NULL ||
      strcmp((const char *)find_prop(d.root->children[3]->children[2], "family")->data,
             "block") != 0 ||
      d.root->children[3]->children[2]->child_count != 1u ||
      find_prop(d.root->children[3]->children[2]->children[0], "vfs_path") == NULL ||
      strcmp((const char *)find_prop(d.root->children[3]->children[2]->children[0],
                                     "vfs_path")->data,
             "/dev/sd0") != 0 ||
      find_prop(d.root->children[3]->children[2]->children[0], "bounce_bytes") == NULL ||
      read_be32(find_prop(d.root->children[3]->children[2]->children[0],
                          "bounce_bytes")->data) != 4096u ||
      find_prop(d.root, "clock-config") != NULL ||
      find_prop(d.root, "system-clock-hz") != NULL)
    {
      free_node(d.root);
      fprintf(stderr, "FAIL: selftest decoded structure mismatch\n");
      return 1;
    }
  free_node(d.root);

  expect_reject(valid, 24u, "truncated below 40B FDT header");
  expect_reject(valid, len - 4u, "truncated tail");

  memcpy(mutated, valid, len);
  write_be32(mutated + 0x00u, UINT32_C(0xdeadbeef));
  expect_reject(mutated, len, "bad FDT magic");

  memcpy(mutated, valid, len);
  mutated[len - 1u] ^= 0x01u;
  expect_reject(mutated, len, "corrupted payload CRC32");

  memcpy(mutated, valid, len);
  write_be32(mutated + 0x24u, read_be32(mutated + 0x24u) - 4u);
  write_be32(mutated + crc_off, crc32_ieee_zeroed_slot(mutated, (uint32_t)len, crc_off));
  expect_reject(mutated, len, "missing FDT_END");

  /* Overlapping size_dt_struct into dt_strings */
  memcpy(mutated, valid, len);
  write_be32(mutated + 0x24u, read_be32(mutated + 0x24u) + 4u);
  write_be32(mutated + crc_off, crc32_ieee_zeroed_slot(mutated, (uint32_t)len, crc_off));
  expect_reject_with(mutated, len, "overlapping size_dt_struct into dt_strings", "overlapping");

  /* Trailing word after FDT_END inside dt_struct */
  memset(&fb, 0, sizeof(fb));
  fb_begin(&fb, "");
  fb_add_root_integrity(&fb);
  fb_end(&fb);
  fb_word(&fb, FDT_END);
  fb_word(&fb, UINT32_C(0xdeadbeef));
  bad_len = finalize_selftest_fdt(&fb, mutated, sizeof(mutated), NULL);
  expect_reject_with(mutated, bad_len, "trailing word after FDT_END", "trailing data");

  /* '/' in child node name */
  memset(&fb, 0, sizeof(fb));
  fb_begin(&fb, "");
  fb_add_root_integrity(&fb);
  fb_begin(&fb, "a/b");
  fb_end(&fb);
  fb_end(&fb);
  fb_word(&fb, FDT_END);
  bad_len = finalize_selftest_fdt(&fb, mutated, sizeof(mutated), NULL);
  expect_reject_with(mutated, bad_len, "slash in child node name", "invalid FDT child node");

  /* Empty property name "" */
  memset(&fb, 0, sizeof(fb));
  fb_begin(&fb, "");
  fb_add_root_integrity(&fb);
  fb_prop_u32(&fb, "", 7u);
  fb_end(&fb);
  fb_word(&fb, FDT_END);
  bad_len = finalize_selftest_fdt(&fb, mutated, sizeof(mutated), NULL);
  expect_reject_with(mutated, bad_len, "empty property name", "invalid FDT_PROP string");

  /* Valid overlay DTB (is-overlay = 1, clock-hash 32 B, no firmware-fingerprint) */
  {
    uint8_t ch[OS_DTB_CLOCK_HASH_BYTES];
    uint32_t i;
    for (i = 0u; i < OS_DTB_CLOCK_HASH_BYTES; i++) ch[i] = (uint8_t)(0x30u + i);

    memset(&fb, 0, sizeof(fb));
    fb_begin(&fb, "");
    fb_prop_u32(&fb, "format-version", OS_DTB_FORMAT_VERSION);
    fb.crc_sblk_off = (uint32_t)(fb.slen + 12u);
    fb.has_crc_slot = true;
    fb_prop_u32(&fb, "crc32", 0u);
    fb_prop_u32(&fb, "is-overlay", 1u);
    fb_prop_bytes(&fb, "clock-hash", ch, sizeof(ch));
    fb_prop_str(&fb, "board", "selftest-board");
    fb_end(&fb);
    fb_word(&fb, FDT_END);
    bad_len = finalize_selftest_fdt(&fb, mutated, sizeof(mutated), NULL);
    if (bad_len == 0u || !decode_platform_dtb(mutated, bad_len, &d, err, sizeof(err)))
      {
        fprintf(stderr, "FAIL: valid overlay DTB rejected: %s\n", err);
        return 1;
      }
    free_node(d.root);

    /* Overlay DTB with firmware-fingerprint must be rejected */
    memset(&fb, 0, sizeof(fb));
    fb_begin(&fb, "");
    fb_add_root_integrity(&fb);
    fb_prop_u32(&fb, "is-overlay", 1u);
    fb_end(&fb);
    fb_word(&fb, FDT_END);
    bad_len = finalize_selftest_fdt(&fb, mutated, sizeof(mutated), NULL);
    expect_reject_with(mutated, bad_len, "overlay with fingerprint", "forbids");

    /* Overlay DTB with is-derived must be rejected */
    memset(&fb, 0, sizeof(fb));
    fb_begin(&fb, "");
    fb_prop_u32(&fb, "format-version", OS_DTB_FORMAT_VERSION);
    fb.crc_sblk_off = (uint32_t)(fb.slen + 12u);
    fb.has_crc_slot = true;
    fb_prop_u32(&fb, "crc32", 0u);
    fb_prop_u32(&fb, "is-overlay", 1u);
    fb_prop_u32(&fb, "is-derived", 1u);
    fb_end(&fb);
    fb_word(&fb, FDT_END);
    bad_len = finalize_selftest_fdt(&fb, mutated, sizeof(mutated), NULL);
    expect_reject_with(mutated, bad_len, "overlay with is-derived", "forbids");

    /* Invalid clock-hash length must be rejected */
    memset(&fb, 0, sizeof(fb));
    fb_begin(&fb, "");
    fb_prop_u32(&fb, "format-version", OS_DTB_FORMAT_VERSION);
    fb.crc_sblk_off = (uint32_t)(fb.slen + 12u);
    fb.has_crc_slot = true;
    fb_prop_u32(&fb, "crc32", 0u);
    fb_prop_u32(&fb, "is-overlay", 1u);
    fb_prop_bytes(&fb, "clock-hash", ch, 16u);
    fb_end(&fb);
    fb_word(&fb, FDT_END);
    bad_len = finalize_selftest_fdt(&fb, mutated, sizeof(mutated), NULL);
    expect_reject_with(mutated, bad_len, "short clock-hash", "clock-hash");
  }

  printf("typed_dtb_roundtrip: PASS\n");
  return 0;
}

int main(int argc, char **argv)
{
  FILE *fp;
  long file_len;
  uint8_t *buf;
  decoded_fdt d;
  char err[256];

  if (argc < 2)
    {
      return run_selftest();
    }

  fp = fopen(argv[1], "rb");
  if (fp == NULL)
    {
      fprintf(stderr, "Failed to open DTB file: %s\n", argv[1]);
      return 1;
    }

  if (fseek(fp, 0L, SEEK_END) != 0)
    {
      fclose(fp);
      fprintf(stderr, "Failed to seek DTB file\n");
      return 1;
    }
  file_len = ftell(fp);
  if (file_len <= 0L || (unsigned long)file_len > MAX_DTB_FILE ||
      fseek(fp, 0L, SEEK_SET) != 0)
    {
      fclose(fp);
      fprintf(stderr, "Invalid DTB file size: %ld\n", file_len);
      return 1;
    }

  buf = (uint8_t *)malloc((size_t)file_len);
  if (buf == NULL)
    {
      fclose(fp);
      fprintf(stderr, "Out of memory\n");
      return 1;
    }
  if (fread(buf, 1u, (size_t)file_len, fp) != (size_t)file_len)
    {
      free(buf);
      fclose(fp);
      fprintf(stderr, "Failed to read DTB file\n");
      return 1;
    }
  fclose(fp);

  if (!decode_platform_dtb(buf, (size_t)file_len, &d, err, sizeof(err)))
    {
      free(buf);
      fprintf(stderr, "DTB validation failed: %s\n", err);
      return 1;
    }

  print_decoded_json(&d);
  free_node(d.root);
  free(buf);
  return 0;
}
