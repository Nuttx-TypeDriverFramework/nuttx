#ifndef _CRT_SECURE_NO_WARNINGS
#  define _CRT_SECURE_NO_WARNINGS
#endif
#define OS_TYPED_ALLOW_STORAGE_HEADERS 1

#include <nuttx/typed/backend/uart.h>
#include <nuttx/typed/backend/uart_storage.h>
#include <nuttx/typed/dma.h>
#include <nuttx/typed/driver.h>
#include <nuttx/typed/platform.h>
#include <nuttx/typed/provider.h>
#include <nuttx/typed/types.h>
#include <nuttx/typed/uart.h>

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

_Static_assert(offsetof(os_dtb_early_header, magic) == 0x00u, "magic offset");
_Static_assert(offsetof(os_dtb_early_header, format_version) == 0x04u, "format_version offset");
_Static_assert(offsetof(os_dtb_early_header, header_size) == 0x08u, "header_size offset");
_Static_assert(offsetof(os_dtb_early_header, total_size) == 0x0Cu, "total_size offset");
_Static_assert(offsetof(os_dtb_early_header, crc32) == 0x10u, "crc32 offset");
_Static_assert(offsetof(os_dtb_early_header, fdt_offset) == 0x14u, "fdt_offset offset");
_Static_assert(offsetof(os_dtb_early_header, fdt_size) == 0x18u, "fdt_size offset");
_Static_assert(offsetof(os_dtb_early_header, flags) == 0x1Cu, "flags offset");
_Static_assert(offsetof(os_dtb_early_header, firmware_fingerprint) == 0x20u, "fingerprint offset");
_Static_assert(offsetof(os_dtb_early_header, clock_words) == 0x40u, "clock_words offset");
_Static_assert(offsetof(os_dtb_early_header, console_words) == 0xA0u, "console_words offset");

_Static_assert(sizeof(os_uart_dev) > 0u, "os_uart_dev must be complete");
_Static_assert(sizeof(os_uart_family_config_t) > 0u, "os_uart_family_config_t must be complete");
_Static_assert(sizeof(os_memory_window) > 0u, "os_memory_window must be complete");

#define FDT_MAGIC       UINT32_C(0xd00dfeed)
#define FDT_BEGIN_NODE  UINT32_C(1)
#define FDT_END_NODE    UINT32_C(2)
#define FDT_PROP        UINT32_C(3)
#define FDT_NOP         UINT32_C(4)
#define FDT_END         UINT32_C(9)
#define MAX_FDT_DEPTH   16u
#define MAX_DTB_FILE    (4u * 1024u * 1024u)

static uint32_t read_le32(const uint8_t *p)
{
  return (uint32_t)p[0] |
         ((uint32_t)p[1] << 8) |
         ((uint32_t)p[2] << 16) |
         ((uint32_t)p[3] << 24);
}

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

static void write_le32(uint8_t *p, uint32_t v)
{
  p[0] = (uint8_t)(v & 0xFFu);
  p[1] = (uint8_t)((v >> 8) & 0xFFu);
  p[2] = (uint8_t)((v >> 16) & 0xFFu);
  p[3] = (uint8_t)((v >> 24) & 0xFFu);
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

static uint32_t crc32_ieee_two_stage(const uint8_t *buf, uint32_t total_size)
{
  static const uint8_t zeros[4] = { 0u, 0u, 0u, 0u };
  uint32_t crc = UINT32_C(0xFFFFFFFF);
  crc = crc32_ieee_update(crc, buf, 16u);
  crc = crc32_ieee_update(crc, zeros, 4u);
  crc = crc32_ieee_update(crc, buf + 20u, (size_t)(total_size - 20u));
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

typedef struct decoded_two_stage
{
  os_dtb_early_header early;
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
} decoded_two_stage;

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
                     const uint8_t *data, uint32_t len)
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
  node->prop_count++;
  return true;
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

static bool decode_two_stage_dtb(const uint8_t *buf, size_t len,
                                 decoded_two_stage *out,
                                 char *err, size_t err_cap)
{
  uint32_t expected_crc;
  uint32_t actual_crc;
  const uint8_t *fdt;
  uint32_t fdt_size;
  const uint8_t *struct_blk;
  const uint8_t *strings_blk;
  uint32_t pos = 0u;
  bool rsv_ok = false;
  bool ended = false;
  fdt_node_item *stack[MAX_FDT_DEPTH];
  uint32_t depth = 0u;
  uint32_t i;

  memset(out, 0, sizeof(*out));
  if (buf == NULL || len < OS_DTB_EARLY_HEADER_SIZE)
    {
      snprintf(err, err_cap, "buffer smaller than 224-byte early header");
      return false;
    }

  out->early.magic = read_le32(buf + 0x00u);
  out->early.format_version = read_le32(buf + 0x04u);
  out->early.header_size = read_le32(buf + 0x08u);
  out->early.total_size = read_le32(buf + 0x0Cu);
  out->early.crc32 = read_le32(buf + 0x10u);
  out->early.fdt_offset = read_le32(buf + 0x14u);
  out->early.fdt_size = read_le32(buf + 0x18u);
  out->early.flags = read_le32(buf + 0x1Cu);
  memcpy(out->early.firmware_fingerprint, buf + 0x20u, OS_DTB_FINGERPRINT_BYTES);
  for (i = 0u; i < OS_DTB_EARLY_CLOCK_WORDS; i++)
    {
      out->early.clock_words[i] = read_le32(buf + 0x40u + i * 4u);
    }
  for (i = 0u; i < OS_DTB_EARLY_CONSOLE_WORDS; i++)
    {
      out->early.console_words[i] = read_le32(buf + 0xA0u + i * 4u);
    }

  if (out->early.magic != OS_DTB_EARLY_MAGIC)
    {
      snprintf(err, err_cap, "invalid early header magic 0x%08x", out->early.magic);
      return false;
    }
  if (out->early.format_version != OS_DTB_FORMAT_VERSION)
    {
      snprintf(err, err_cap, "unsupported format_version %u", out->early.format_version);
      return false;
    }
  if (out->early.header_size != OS_DTB_EARLY_HEADER_SIZE)
    {
      snprintf(err, err_cap, "invalid header_size %u", out->early.header_size);
      return false;
    }
  if (out->early.fdt_offset != OS_DTB_EARLY_HEADER_SIZE)
    {
      snprintf(err, err_cap, "invalid fdt_offset %u", out->early.fdt_offset);
      return false;
    }
  if (out->early.fdt_size < 40u)
    {
      snprintf(err, err_cap, "invalid fdt_size %u", out->early.fdt_size);
      return false;
    }
  if ((uint64_t)out->early.fdt_offset + (uint64_t)out->early.fdt_size !=
      (uint64_t)out->early.total_size)
    {
      snprintf(err, err_cap, "total_size mismatch");
      return false;
    }
  if ((size_t)out->early.total_size != len)
    {
      snprintf(err, err_cap, "total_size %u != buffer len %zu", out->early.total_size, len);
      return false;
    }
  if ((out->early.flags & ~(OS_DTB_FLAG_EARLY_CLOCK | OS_DTB_FLAG_EARLY_CONSOLE)) != 0u)
    {
      snprintf(err, err_cap, "unsupported flags 0x%08x", out->early.flags);
      return false;
    }

  expected_crc = out->early.crc32;
  actual_crc = crc32_ieee_two_stage(buf, out->early.total_size);
  if (actual_crc != expected_crc)
    {
      snprintf(err, err_cap, "CRC32 mismatch: got 0x%08x expected 0x%08x",
               actual_crc, expected_crc);
      return false;
    }

  fdt = buf + out->early.fdt_offset;
  fdt_size = out->early.fdt_size;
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
  if (out->fdt_totalsize != fdt_size)
    {
      snprintf(err, err_cap, "FDT totalsize %u != fdt_size %u",
               out->fdt_totalsize, fdt_size);
      return false;
    }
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
          if (!add_prop(stack[depth - 1u], prop_name, struct_blk + pos, prop_len))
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

static bool is_clean_cstring(const uint8_t *data, uint32_t len)
{
  uint32_t i;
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
      if (is_clean_cstring(p->data, p->len))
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

static void print_decoded_json(const decoded_two_stage *d)
{
  uint32_t i;
  fputs("{\"earlyHeader\":{", stdout);
  printf("\"magic\":\"0x%08x\",", d->early.magic);
  printf("\"formatVersion\":%u,", d->early.format_version);
  printf("\"headerSize\":%u,", d->early.header_size);
  printf("\"totalSize\":%u,", d->early.total_size);
  printf("\"crc32\":\"0x%08x\",", d->early.crc32);
  printf("\"fdtOffset\":%u,", d->early.fdt_offset);
  printf("\"fdtSize\":%u,", d->early.fdt_size);
  printf("\"flags\":%u,", d->early.flags);
  printf("\"hasEarlyClock\":%s,", (d->early.flags & OS_DTB_FLAG_EARLY_CLOCK) != 0u ? "true" : "false");
  printf("\"hasEarlyConsole\":%s,", (d->early.flags & OS_DTB_FLAG_EARLY_CONSOLE) != 0u ? "true" : "false");
  fputs("\"firmwareFingerprint\":\"", stdout);
  for (i = 0u; i < OS_DTB_FINGERPRINT_BYTES; i++)
    {
      printf("%02x", (unsigned)d->early.firmware_fingerprint[i]);
    }
  fputs("\",\"clockWords\":[", stdout);
  for (i = 0u; i < OS_DTB_EARLY_CLOCK_WORDS; i++)
    {
      if (i > 0u)
        {
          putchar(',');
        }
      printf("\"0x%08x\"", d->early.clock_words[i]);
    }
  fputs("],\"consoleWords\":[", stdout);
  for (i = 0u; i < OS_DTB_EARLY_CONSOLE_WORDS; i++)
    {
      if (i > 0u)
        {
          putchar(',');
        }
      printf("\"0x%08x\"", d->early.console_words[i]);
    }
  fputs("]},\"fdtHeader\":{", stdout);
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

static void fb_prop_str(fdt_builder *fb, const char *name, const char *val)
{
  uint32_t soff = fb_intern_str(fb, name);
  size_t vlen = strlen(val) + 1u;
  fb_word(fb, FDT_PROP);
  fb_word(fb, (uint32_t)vlen);
  fb_word(fb, soff);
  memcpy(fb->sblk + fb->slen, val, vlen);
  fb->slen += vlen;
  while ((fb->slen & 3u) != 0u)
    {
      fb->sblk[fb->slen++] = 0u;
    }
}

static size_t finalize_selftest_two_stage(const fdt_builder *fb, uint8_t *out, size_t out_cap)
{
  uint32_t rsv_off = 40u;
  uint32_t struct_off = 56u;
  uint32_t strings_off = struct_off + (uint32_t)fb->slen;
  uint32_t fdt_size = strings_off + (uint32_t)fb->str_len;
  uint32_t total_size = OS_DTB_EARLY_HEADER_SIZE + fdt_size;
  uint32_t i;
  uint32_t crc;

  if (total_size > out_cap)
    {
      return 0u;
    }

  memset(out, 0, total_size);
  write_le32(out + 0x00u, OS_DTB_EARLY_MAGIC);
  write_le32(out + 0x04u, OS_DTB_FORMAT_VERSION);
  write_le32(out + 0x08u, OS_DTB_EARLY_HEADER_SIZE);
  write_le32(out + 0x0Cu, total_size);
  write_le32(out + 0x10u, 0u);
  write_le32(out + 0x14u, OS_DTB_EARLY_HEADER_SIZE);
  write_le32(out + 0x18u, fdt_size);
  write_le32(out + 0x1Cu, OS_DTB_FLAG_EARLY_CLOCK | OS_DTB_FLAG_EARLY_CONSOLE);
  for (i = 0u; i < OS_DTB_FINGERPRINT_BYTES; i++)
    {
      out[0x20u + i] = (uint8_t)(0xA0u + i);
    }
  write_le32(out + 0x40u, UINT32_C(0x11223344));
  write_le32(out + 0xA0u, UINT32_C(0x55667788));

  write_be32(out + OS_DTB_EARLY_HEADER_SIZE + 0x00u, FDT_MAGIC);
  write_be32(out + OS_DTB_EARLY_HEADER_SIZE + 0x04u, fdt_size);
  write_be32(out + OS_DTB_EARLY_HEADER_SIZE + 0x08u, struct_off);
  write_be32(out + OS_DTB_EARLY_HEADER_SIZE + 0x0Cu, strings_off);
  write_be32(out + OS_DTB_EARLY_HEADER_SIZE + 0x10u, rsv_off);
  write_be32(out + OS_DTB_EARLY_HEADER_SIZE + 0x14u, 17u);
  write_be32(out + OS_DTB_EARLY_HEADER_SIZE + 0x18u, 16u);
  write_be32(out + OS_DTB_EARLY_HEADER_SIZE + 0x1Cu, 0u);
  write_be32(out + OS_DTB_EARLY_HEADER_SIZE + 0x20u, (uint32_t)fb->str_len);
  write_be32(out + OS_DTB_EARLY_HEADER_SIZE + 0x24u, (uint32_t)fb->slen);
  memcpy(out + OS_DTB_EARLY_HEADER_SIZE + struct_off, fb->sblk, fb->slen);
  memcpy(out + OS_DTB_EARLY_HEADER_SIZE + strings_off, fb->str, fb->str_len);

  crc = crc32_ieee_two_stage(out, total_size);
  write_le32(out + 0x10u, crc);
  return total_size;
}

static size_t build_selftest_two_stage(uint8_t *out, size_t out_cap)
{
  fdt_builder fb;

  memset(&fb, 0, sizeof(fb));
  fb_begin(&fb, "");
  fb_prop_str(&fb, "board", "selftest-board");
  fb_begin(&fb, "chosen");
  fb_prop_str(&fb, "console", "uart0");
  fb_prop_u32(&fb, "console-phandle", 2u);
  fb_end(&fb);
  fb_begin(&fb, "aliases");
  fb_prop_str(&fb, "debug", "uart0");
  fb_end(&fb);
  fb_begin(&fb, "providers");
  fb_prop_u32(&fb, "count", 1u);
  fb_begin(&fb, "clk0");
  fb_prop_u32(&fb, "phandle", 1u);
  fb_prop_str(&fb, "symbol", "clk0");
  fb_end(&fb);
  fb_end(&fb);
  fb_begin(&fb, "devices");
  fb_prop_u32(&fb, "count", 2u);
  fb_begin(&fb, "uart0");
  fb_prop_u32(&fb, "phandle", 2u);
  fb_prop_u32(&fb, "init-level", 30u);
  fb_end(&fb);
  fb_begin(&fb, "flash0");
  fb_prop_u32(&fb, "phandle", 3u);
  fb_prop_u32(&fb, "parent", 2u);
  fb_prop_u32(&fb, "init-level", 40u);
  fb_end(&fb);
  fb_end(&fb);
  fb_end(&fb);
  fb_word(&fb, FDT_END);

  return finalize_selftest_two_stage(&fb, out, out_cap);
}

static void expect_reject(const uint8_t *buf, size_t len, const char *label)
{
  decoded_two_stage d;
  char err[256];
  if (decode_two_stage_dtb(buf, len, &d, err, sizeof(err)))
    {
      free_node(d.root);
      fprintf(stderr, "FAIL: malformed DTB '%s' was unexpectedly accepted\n", label);
      exit(1);
    }
}

static void expect_reject_with(const uint8_t *buf, size_t len,
                               const char *label, const char *expected_err)
{
  decoded_two_stage d;
  char err[256];
  if (decode_two_stage_dtb(buf, len, &d, err, sizeof(err)))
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
  size_t len = build_selftest_two_stage(valid, sizeof(valid));
  decoded_two_stage d;
  char err[256];
  fdt_builder fb;
  size_t bad_len;

  if (len == 0u || !decode_two_stage_dtb(valid, len, &d, err, sizeof(err)))
    {
      fprintf(stderr, "FAIL: selftest valid DTB failed: %s\n", err);
      return 1;
    }

  if (d.early.clock_words[0] != UINT32_C(0x11223344) ||
      d.early.console_words[0] != UINT32_C(0x55667788) ||
      d.root->child_count != 4u ||
      strcmp(d.root->children[3]->name, "devices") != 0 ||
      d.root->children[3]->child_count != 2u)
    {
      free_node(d.root);
      fprintf(stderr, "FAIL: selftest decoded structure mismatch\n");
      return 1;
    }
  free_node(d.root);

  expect_reject(valid, 100u, "truncated below 224B");
  expect_reject(valid, len - 4u, "truncated tail");

  memcpy(mutated, valid, len);
  write_le32(mutated + 0x00u, UINT32_C(0xdeadbeef));
  expect_reject(mutated, len, "bad early magic");

  memcpy(mutated, valid, len);
  mutated[len - 1u] ^= 0x01u;
  expect_reject(mutated, len, "corrupted payload CRC32");

  memcpy(mutated, valid, len);
  write_le32(mutated + 0x14u, 228u);
  write_le32(mutated + 0x10u, crc32_ieee_two_stage(mutated, (uint32_t)len));
  expect_reject(mutated, len, "bad fdt_offset");

  memcpy(mutated, valid, len);
  write_le32(mutated + 0x1Cu, 0x80000000u);
  write_le32(mutated + 0x10u, crc32_ieee_two_stage(mutated, (uint32_t)len));
  expect_reject(mutated, len, "unsupported flags");

  memcpy(mutated, valid, len);
  write_be32(mutated + OS_DTB_EARLY_HEADER_SIZE, UINT32_C(0xbad00000));
  write_le32(mutated + 0x10u, crc32_ieee_two_stage(mutated, (uint32_t)len));
  expect_reject(mutated, len, "bad inner FDT magic");

  memcpy(mutated, valid, len);
  write_be32(mutated + OS_DTB_EARLY_HEADER_SIZE + 0x24u,
             read_be32(mutated + OS_DTB_EARLY_HEADER_SIZE + 0x24u) - 4u);
  write_le32(mutated + 0x10u, crc32_ieee_two_stage(mutated, (uint32_t)len));
  expect_reject(mutated, len, "missing FDT_END");

  /* Overlapping size_dt_struct into dt_strings */
  memcpy(mutated, valid, len);
  write_be32(mutated + OS_DTB_EARLY_HEADER_SIZE + 0x24u,
             read_be32(mutated + OS_DTB_EARLY_HEADER_SIZE + 0x24u) + 4u);
  write_le32(mutated + 0x10u, crc32_ieee_two_stage(mutated, (uint32_t)len));
  expect_reject_with(mutated, len, "overlapping size_dt_struct into dt_strings", "overlapping");

  /* Trailing word after FDT_END inside dt_struct */
  memset(&fb, 0, sizeof(fb));
  fb_begin(&fb, "");
  fb_end(&fb);
  fb_word(&fb, FDT_END);
  fb_word(&fb, UINT32_C(0xdeadbeef));
  bad_len = finalize_selftest_two_stage(&fb, mutated, sizeof(mutated));
  expect_reject_with(mutated, bad_len, "trailing word after FDT_END", "trailing data");

  /* '/' in child node name */
  memset(&fb, 0, sizeof(fb));
  fb_begin(&fb, "");
  fb_begin(&fb, "a/b");
  fb_end(&fb);
  fb_end(&fb);
  fb_word(&fb, FDT_END);
  bad_len = finalize_selftest_two_stage(&fb, mutated, sizeof(mutated));
  expect_reject_with(mutated, bad_len, "slash in child node name", "invalid FDT child node");

  /* Empty property name "" */
  memset(&fb, 0, sizeof(fb));
  fb_begin(&fb, "");
  fb_prop_u32(&fb, "", 7u);
  fb_end(&fb);
  fb_word(&fb, FDT_END);
  bad_len = finalize_selftest_two_stage(&fb, mutated, sizeof(mutated));
  expect_reject_with(mutated, bad_len, "empty property name", "invalid FDT_PROP string");

  printf("typed_dtb_roundtrip: PASS\n");
  return 0;
}

int main(int argc, char **argv)
{
  FILE *fp;
  long file_len;
  uint8_t *buf;
  decoded_two_stage d;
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

  if (!decode_two_stage_dtb(buf, (size_t)file_len, &d, err, sizeof(err)))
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
