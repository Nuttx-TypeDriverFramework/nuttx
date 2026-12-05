#include "dtb_decode.h"

#include <drivers/typed/core/internal.h>

#include <stdio.h>
#include <string.h>
#ifdef __NuttX__
#  include <nuttx/kmalloc.h>
#else
#  include <stdlib.h>
#endif

#define FDT_MAGIC                  UINT32_C(0xd00dfeed)
#define FDT_BEGIN_NODE             UINT32_C(1)
#define FDT_END_NODE               UINT32_C(2)
#define FDT_PROP                   UINT32_C(3)
#define FDT_NOP                    UINT32_C(4)
#define FDT_END                    UINT32_C(9)

#define OS_FDT_MAX_DEPTH           16u
#define OS_FDT_MAX_NODES           4096u
#define OS_FDT_MAX_PROPS_PER_NODE  128u
#define OS_DTB_MAX_SCHEMA_DEPTH    8u

#ifdef __NuttX__
static inline void *dtb_tmp_zalloc(size_t bytes)
{
  return kmm_zalloc(bytes);
}

static inline void dtb_tmp_free(void *ptr)
{
  kmm_free(ptr);
}
#else
static inline void *dtb_tmp_zalloc(size_t bytes)
{
  return calloc(1u, bytes);
}

static inline void dtb_tmp_free(void *ptr)
{
  free(ptr);
}
#endif

typedef struct fdt_view
{
  const uint8_t *fdt;
  uint32_t fdt_size;
  const uint8_t *struct_blk;
  uint32_t struct_size;
  const uint8_t *strings_blk;
  uint32_t strings_size;
} fdt_view;

typedef struct fdt_node_ref
{
  const fdt_view *view;
  uint32_t body_pos; /* offset right after padded node name in struct_blk */
} fdt_node_ref;

typedef struct decoded_provider_slot
{
  uint32_t phandle;
  const os_provider_entry *entry;
} decoded_provider_slot;

typedef struct decoded_device_slot
{
  uint32_t phandle;
  fdt_node_ref node;
  const os_driver_entry *drv_entry;
  const os_family_entry *fam_entry;
} decoded_device_slot;

typedef struct decode_ctx
{
  const os_platform_boot_desc *boot_desc;
  const os_memory_window *memory_windows;
  uint32_t memory_window_count;
  uint8_t *arena_base;
  uint32_t arena_cap;
  uint32_t arena_used;
  uint32_t res_used;
  uint32_t *fam_dev_used;
  uint32_t *drv_priv_used;
  uint32_t *storage_used;
  decoded_provider_slot *providers;
  uint32_t provider_count;
  uint32_t provider_cap;
  decoded_device_slot *devices;
  uint32_t device_count;
  uint32_t device_cap;
  os_family_kind cur_dev_family;
  char *err_buf;
  size_t err_cap;
} decode_ctx;

static uint32_t read_be32(const uint8_t *p)
{
  return ((uint32_t)p[0] << 24) |
         ((uint32_t)p[1] << 16) |
         ((uint32_t)p[2] << 8) |
         (uint32_t)p[3];
}

static uint64_t read_be64(const uint8_t *p)
{
  return ((uint64_t)read_be32(p) << 32) | (uint64_t)read_be32(p + 4u);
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

static uint32_t crc32_fdt_slot(const uint8_t *blob,
                               uint32_t total_size,
                               uint32_t crc_offset)
{
  static const uint8_t zeros[4] = { 0u, 0u, 0u, 0u };
  uint32_t crc = UINT32_C(0xFFFFFFFF);

  crc = crc32_ieee_update(crc, blob, (size_t)crc_offset);
  crc = crc32_ieee_update(crc, zeros, 4u);
  crc = crc32_ieee_update(crc, blob + crc_offset + 4u,
                          (size_t)(total_size - crc_offset - 4u));
  return crc ^ UINT32_C(0xFFFFFFFF);
}

static os_result fail_decode(decode_ctx *ctx, uint16_t code, const char *msg)
{
  if (ctx != NULL && ctx->err_buf != NULL && ctx->err_cap > 0u)
    {
      snprintf(ctx->err_buf, ctx->err_cap, "%s", msg != NULL ? msg : "decode error");
    }

  return os_plat_res(code);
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
              (s[i + 2u] & 0xC0u) != 0x80u ||
              (b0 == 0xE0u && s[i + 1u] < 0xA0u) ||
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
              (s[i + 3u] & 0xC0u) != 0x80u ||
              (b0 == 0xF0u && s[i + 1u] < 0x90u) ||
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

static bool is_clean_cstring(const uint8_t *data, uint32_t len)
{
  uint32_t i;

  if (data == NULL || len == 0u || data[len - 1u] != 0u)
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

static bool is_valid_c_ident(const char *s)
{
  size_t i;

  if (s == NULL || s[0] == '\0')
    {
      return false;
    }

  if (!((s[0] >= 'a' && s[0] <= 'z') ||
        (s[0] >= 'A' && s[0] <= 'Z') ||
        s[0] == '_'))
    {
      return false;
    }

  for (i = 1u; s[i] != '\0'; i++)
    {
      char c = s[i];
      if (!((c >= 'a' && c <= 'z') ||
            (c >= 'A' && c <= 'Z') ||
            (c >= '0' && c <= '9') ||
            c == '_'))
        {
          return false;
        }
    }

  return true;
}

static bool ascii_ieq(const char *a, const char *b)
{
  if (a == NULL || b == NULL)
    {
      return false;
    }

  while (*a != '\0' && *b != '\0')
    {
      char ca = *a >= 'A' && *a <= 'Z' ? (char)(*a - 'A' + 'a') : *a;
      char cb = *b >= 'A' && *b <= 'Z' ? (char)(*b - 'A' + 'a') : *b;
      if (ca != cb)
        {
          return false;
        }
      a++;
      b++;
    }

  return *a == '\0' && *b == '\0';
}

static bool ranges_overlap(uint64_t a_start, uint64_t a_end,
                           uint64_t b_start, uint64_t b_end)
{
  return a_start < b_end && b_start < a_end;
}

static bool fdt_has_sibling_before(const fdt_view *v,
                                   uint32_t parent_body_pos,
                                   uint32_t limit_pos,
                                   const char *candidate_name)
{
  uint32_t pos = parent_body_pos;
  uint32_t rel_depth = 0u;

  while (pos < limit_pos)
    {
      uint32_t tok = read_be32(v->struct_blk + pos);
      pos += 4u;
      if (tok == FDT_BEGIN_NODE)
        {
          const char *nm = (const char *)(v->struct_blk + pos);
          uint32_t nlen = (uint32_t)strlen(nm);
          pos = ((pos + nlen + 1u) + 3u) & ~3u;
          if (rel_depth == 0u && strcmp(nm, candidate_name) == 0)
            {
              return true;
            }
          rel_depth++;
        }
      else if (tok == FDT_END_NODE)
        {
          if (rel_depth == 0u)
            {
              break;
            }
          rel_depth--;
        }
      else if (tok == FDT_PROP)
        {
          uint32_t plen = read_be32(v->struct_blk + pos);
          pos += 8u;
          pos = ((pos + plen) + 3u) & ~3u;
        }
    }

  return false;
}

static bool fdt_has_prop_before(const fdt_view *v,
                                uint32_t node_body_pos,
                                uint32_t limit_pos,
                                const char *prop_name)
{
  uint32_t pos = node_body_pos;
  uint32_t rel_depth = 0u;

  while (pos < limit_pos)
    {
      uint32_t tok = read_be32(v->struct_blk + pos);
      pos += 4u;
      if (tok == FDT_BEGIN_NODE)
        {
          const char *nm = (const char *)(v->struct_blk + pos);
          uint32_t nlen = (uint32_t)strlen(nm);
          pos = ((pos + nlen + 1u) + 3u) & ~3u;
          rel_depth++;
        }
      else if (tok == FDT_END_NODE)
        {
          if (rel_depth == 0u)
            {
              break;
            }
          rel_depth--;
        }
      else if (tok == FDT_PROP)
        {
          uint32_t plen = read_be32(v->struct_blk + pos);
          uint32_t noff = read_be32(v->struct_blk + pos + 4u);
          pos += 8u;
          if (rel_depth == 0u &&
              strcmp((const char *)(v->strings_blk + noff), prop_name) == 0)
            {
              return true;
            }
          pos = ((pos + plen) + 3u) & ~3u;
        }
    }

  return false;
}

static os_result fdt_validate_and_open(decode_ctx *ctx,
                                       const uint8_t *fdt,
                                       uint32_t fdt_size,
                                       fdt_view *out_view,
                                       fdt_node_ref *out_root)
{
  uint32_t magic;
  uint32_t totalsize;
  uint32_t off_struct;
  uint32_t off_strings;
  uint32_t off_rsvmap;
  uint32_t version;
  uint32_t last_comp;
  uint32_t size_strings;
  uint32_t size_struct;
  uint64_t rsv_pos;
  bool rsv_ok = false;
  uint32_t stack_body[OS_FDT_MAX_DEPTH];
  uint32_t prop_counts[OS_FDT_MAX_DEPTH];
  uint32_t depth = 0u;
  uint32_t total_nodes = 0u;
  uint32_t pos = 0u;
  bool ended = false;
  bool seen_root = false;
  uint32_t root_body = 0u;

  if (fdt_size < 40u)
    {
      return fail_decode(ctx, OS_INVALID_ARGUMENT, "FDT smaller than 40B");
    }

  magic = read_be32(fdt + 0x00u);
  totalsize = read_be32(fdt + 0x04u);
  off_struct = read_be32(fdt + 0x08u);
  off_strings = read_be32(fdt + 0x0Cu);
  off_rsvmap = read_be32(fdt + 0x10u);
  version = read_be32(fdt + 0x14u);
  last_comp = read_be32(fdt + 0x18u);
  size_strings = read_be32(fdt + 0x20u);
  size_struct = read_be32(fdt + 0x24u);

  if (magic != FDT_MAGIC || totalsize != fdt_size)
    {
      return fail_decode(ctx, OS_INVALID_ARGUMENT, "invalid FDT header magic/size");
    }

  if (version < 17u || last_comp < 16u || last_comp > 17u || version < last_comp)
    {
      return fail_decode(ctx, OS_UNSUPPORTED, "unsupported FDT version");
    }

  if (off_struct < 40u || (off_struct & 3u) != 0u || (size_struct & 3u) != 0u ||
      (uint64_t)off_struct + (uint64_t)size_struct > (uint64_t)fdt_size ||
      off_strings < 40u ||
      (uint64_t)off_strings + (uint64_t)size_strings > (uint64_t)fdt_size ||
      off_rsvmap < 40u || off_rsvmap >= fdt_size || (off_rsvmap & 7u) != 0u)
    {
      return fail_decode(ctx, OS_INVALID_ARGUMENT, "invalid FDT block bounds");
    }

  rsv_pos = (uint64_t)off_rsvmap;
  while (rsv_pos + 16ULL <= (uint64_t)fdt_size)
    {
      uint64_t a = read_be64(fdt + (size_t)rsv_pos);
      uint64_t s = read_be64(fdt + (size_t)rsv_pos + 8u);
      rsv_pos += 16ULL;
      if (a == 0u && s == 0u)
        {
          rsv_ok = true;
          break;
        }
    }

  if (!rsv_ok)
    {
      return fail_decode(ctx, OS_INVALID_ARGUMENT, "unterminated FDT mem_rsvmap");
    }

  if (ranges_overlap(off_rsvmap, rsv_pos, off_struct, (uint64_t)off_struct + size_struct) ||
      ranges_overlap(off_rsvmap, rsv_pos, off_strings, (uint64_t)off_strings + size_strings) ||
      ranges_overlap(off_struct, (uint64_t)off_struct + size_struct,
                     off_strings, (uint64_t)off_strings + size_strings))
    {
      return fail_decode(ctx, OS_INVALID_ARGUMENT, "overlapping FDT blocks");
    }

  out_view->fdt = fdt;
  out_view->fdt_size = fdt_size;
  out_view->struct_blk = fdt + off_struct;
  out_view->struct_size = size_struct;
  out_view->strings_blk = fdt + off_strings;
  out_view->strings_size = size_strings;

  while (pos < size_struct)
    {
      uint32_t token;
      if (pos + 4u > size_struct)
        {
          return fail_decode(ctx, OS_INVALID_ARGUMENT, "truncated FDT token");
        }

      token = read_be32(out_view->struct_blk + pos);
      pos += 4u;

      if (token == FDT_BEGIN_NODE)
        {
          uint32_t node_tok_pos = pos - 4u;
          uint32_t start = pos;
          uint32_t nlen;
          uint32_t padded;
          const char *raw_name;

          while (pos < size_struct && out_view->struct_blk[pos] != 0u)
            {
              pos++;
            }
          if (pos >= size_struct)
            {
              return fail_decode(ctx, OS_INVALID_ARGUMENT, "unterminated FDT node name");
            }

          nlen = pos - start;
          raw_name = (const char *)(out_view->struct_blk + start);
          if (!valid_utf8(out_view->struct_blk + start, nlen))
            {
              return fail_decode(ctx, OS_INVALID_ARGUMENT, "invalid UTF-8 in FDT node name");
            }

          padded = (uint32_t)(((uint64_t)pos + 4ULL) & ~3ULL);
          if (padded > size_struct)
            {
              return fail_decode(ctx, OS_INVALID_ARGUMENT, "FDT node name padding out of bounds");
            }
          pos = padded;

          total_nodes++;
          if (total_nodes > OS_FDT_MAX_NODES)
            {
              return fail_decode(ctx, OS_NO_MEMORY, "FDT node count exceeds safety limit");
            }

          if (depth == 0u)
            {
              if (seen_root || nlen != 0u)
                {
                  return fail_decode(ctx, OS_INVALID_ARGUMENT, "invalid FDT root node");
                }
              seen_root = true;
              root_body = pos;
            }
          else
            {
              if (nlen == 0u || depth >= OS_FDT_MAX_DEPTH ||
                  memchr(raw_name, '/', nlen) != NULL)
                {
                  return fail_decode(ctx, OS_INVALID_ARGUMENT, "invalid FDT child node name/depth");
                }
              if (fdt_has_sibling_before(out_view, stack_body[depth - 1u], node_tok_pos, raw_name))
                {
                  return fail_decode(ctx, OS_CONFIG_CONFLICT, "duplicate FDT child node");
                }
            }

          stack_body[depth] = pos;
          prop_counts[depth] = 0u;
          depth++;
        }
      else if (token == FDT_END_NODE)
        {
          if (depth == 0u)
            {
              return fail_decode(ctx, OS_INVALID_ARGUMENT, "unmatched FDT_END_NODE");
            }
          depth--;
        }
      else if (token == FDT_PROP)
        {
          uint32_t prop_tok_pos = pos - 4u;
          uint32_t prop_len;
          uint32_t nameoff;
          uint32_t s_end;
          uint32_t padded;
          const char *prop_name;

          if (depth == 0u || pos + 8u > size_struct)
            {
              return fail_decode(ctx, OS_INVALID_ARGUMENT, "invalid FDT_PROP header");
            }

          prop_len = read_be32(out_view->struct_blk + pos);
          nameoff = read_be32(out_view->struct_blk + pos + 4u);
          pos += 8u;
          if ((uint64_t)pos + (uint64_t)prop_len > (uint64_t)size_struct ||
              nameoff >= size_strings)
            {
              return fail_decode(ctx, OS_INVALID_ARGUMENT, "FDT_PROP out of bounds");
            }

          s_end = nameoff;
          while (s_end < size_strings && out_view->strings_blk[s_end] != 0u)
            {
              s_end++;
            }
          if (s_end >= size_strings || s_end == nameoff ||
              !valid_utf8(out_view->strings_blk + nameoff, s_end - nameoff))
            {
              return fail_decode(ctx, OS_INVALID_ARGUMENT, "invalid FDT_PROP name");
            }

          prop_counts[depth - 1u]++;
          if (prop_counts[depth - 1u] > OS_FDT_MAX_PROPS_PER_NODE)
            {
              return fail_decode(ctx, OS_NO_MEMORY, "FDT property count exceeds safety limit");
            }

          prop_name = (const char *)(out_view->strings_blk + nameoff);
          if (fdt_has_prop_before(out_view, stack_body[depth - 1u], prop_tok_pos, prop_name))
            {
              return fail_decode(ctx, OS_CONFIG_CONFLICT, "duplicate FDT property");
            }

          padded = (uint32_t)(((uint64_t)pos + (uint64_t)prop_len + 3ULL) & ~3ULL);
          if (padded > size_struct)
            {
              return fail_decode(ctx, OS_INVALID_ARGUMENT, "FDT_PROP padding out of bounds");
            }
          pos = padded;
        }
      else if (token == FDT_NOP)
        {
          continue;
        }
      else if (token == FDT_END)
        {
          if (depth != 0u || pos != size_struct)
            {
              return fail_decode(ctx, OS_INVALID_ARGUMENT, "invalid FDT_END position");
            }
          ended = true;
          break;
        }
      else
        {
          return fail_decode(ctx, OS_INVALID_ARGUMENT, "unknown FDT token");
        }
    }

  if (!ended || !seen_root)
    {
      return fail_decode(ctx, OS_INVALID_ARGUMENT, "missing FDT root or FDT_END");
    }

  out_root->view = out_view;
  out_root->body_pos = root_body;
  return OS_RESULT_OK;
}

static bool fdt_get_prop(const fdt_node_ref *node,
                         const char *name,
                         const uint8_t **out_data,
                         uint32_t *out_len)
{
  const fdt_view *v = node->view;
  uint32_t pos = node->body_pos;
  uint32_t rel_depth = 0u;

  while (pos < v->struct_size)
    {
      uint32_t tok = read_be32(v->struct_blk + pos);
      pos += 4u;
      if (tok == FDT_BEGIN_NODE)
        {
          const char *nm = (const char *)(v->struct_blk + pos);
          pos = ((pos + (uint32_t)strlen(nm) + 1u) + 3u) & ~3u;
          rel_depth++;
        }
      else if (tok == FDT_END_NODE)
        {
          if (rel_depth == 0u)
            {
              break;
            }
          rel_depth--;
        }
      else if (tok == FDT_PROP)
        {
          uint32_t plen = read_be32(v->struct_blk + pos);
          uint32_t noff = read_be32(v->struct_blk + pos + 4u);
          pos += 8u;
          if (rel_depth == 0u &&
              strcmp((const char *)(v->strings_blk + noff), name) == 0)
            {
              if (out_data != NULL)
                {
                  *out_data = v->struct_blk + pos;
                }
              if (out_len != NULL)
                {
                  *out_len = plen;
                }
              return true;
            }
          pos = ((pos + plen) + 3u) & ~3u;
        }
    }

  return false;
}

static os_result dtb_check_and_open(
    decode_ctx *ctx,
    const uint8_t *blob,
    uint32_t max_bytes,
    const uint8_t expected_fingerprint[OS_DTB_FINGERPRINT_BYTES],
    uint32_t *out_boot_flags,
    fdt_view *out_view,
    fdt_node_ref *out_root)
{
  const uint8_t *crc_data = NULL;
  uint32_t crc_len = 0u;
  uint32_t crc_offset;
  const uint8_t *ver_data = NULL;
  uint32_t ver_len = 0u;
  const uint8_t *fp_data = NULL;
  uint32_t fp_len = 0u;
  uint32_t total_size;
  os_result res;

  if (out_boot_flags != NULL)
    {
      *out_boot_flags = OS_BOOT_FLAG_FALLBACK_DTB;
    }

  if (blob == NULL || expected_fingerprint == NULL || max_bytes < 40u)
    {
      return fail_decode(ctx, OS_CONFIG_CONFLICT,
                         "DTB buffer smaller than 40-byte FDT header");
    }

  if (read_be32(blob + 0x00u) != OS_DTB_FDT_MAGIC)
    {
      return fail_decode(ctx, OS_CONFIG_CONFLICT, "invalid FDT magic");
    }

  total_size = read_be32(blob + 0x04u);
  if (total_size < 40u || total_size > max_bytes)
    {
      return fail_decode(ctx, OS_CONFIG_CONFLICT,
                         "FDT totalsize out of partition bounds");
    }

  res = fdt_validate_and_open(ctx, blob, total_size, out_view, out_root);
  if (res.code != OS_OK)
    {
      return res;
    }

  if (!fdt_get_prop(out_root, "crc32", &crc_data, &crc_len) ||
      crc_len != 4u || crc_data == NULL ||
      crc_data < blob || (size_t)(crc_data - blob) + 4u > (size_t)total_size)
    {
      return fail_decode(ctx, OS_CONFIG_CONFLICT,
                         "missing or invalid root crc32 property");
    }

  crc_offset = (uint32_t)(crc_data - blob);
  if (crc32_fdt_slot(blob, total_size, crc_offset) != read_be32(crc_data))
    {
      return fail_decode(ctx, OS_CONFIG_CONFLICT, "DTB CRC32 mismatch");
    }

  if (!fdt_get_prop(out_root, "format-version", &ver_data, &ver_len) ||
      ver_len != 4u || ver_data == NULL ||
      read_be32(ver_data) != OS_DTB_FORMAT_VERSION)
    {
      return fail_decode(ctx, OS_CONFIG_CONFLICT,
                         "unsupported DTB format-version");
    }

  if (!fdt_get_prop(out_root, "firmware-fingerprint", &fp_data, &fp_len) ||
      fp_len != OS_DTB_FINGERPRINT_BYTES || fp_data == NULL)
    {
      return fail_decode(ctx, OS_CONFIG_CONFLICT,
                         "missing or invalid root firmware-fingerprint");
    }

  if (memcmp(fp_data, expected_fingerprint, OS_DTB_FINGERPRINT_BYTES) != 0)
    {
      if (out_boot_flags != NULL)
        {
          *out_boot_flags = OS_BOOT_FLAG_FALLBACK_DTB |
                            OS_BOOT_FLAG_FINGERPRINT_MISMATCH;
        }
      return fail_decode(ctx, OS_CONFIG_CONFLICT,
                         "DTB firmware-fingerprint mismatch");
    }

  if (out_boot_flags != NULL)
    {
      *out_boot_flags = OS_BOOT_FLAG_NONE;
    }

  return OS_RESULT_OK;
}

bool os_dtb_check(const uint8_t *blob,
                  uint32_t max_bytes,
                  const uint8_t expected_fingerprint[OS_DTB_FINGERPRINT_BYTES],
                  uint32_t *out_boot_flags)
{
  fdt_view view;
  fdt_node_ref root;

  return dtb_check_and_open(NULL, blob, max_bytes, expected_fingerprint,
                            out_boot_flags, &view, &root).code == OS_OK;
}

bool os_dtb_valid(const uint8_t *blob,
                  uint32_t max_bytes,
                  const uint8_t expected_fingerprint[OS_DTB_FINGERPRINT_BYTES])
{
  return os_dtb_check(blob, max_bytes, expected_fingerprint, NULL);
}

static bool fdt_find_child(const fdt_node_ref *parent,
                           const char *child_name,
                           fdt_node_ref *out_child)
{
  const fdt_view *v = parent->view;
  uint32_t pos = parent->body_pos;
  uint32_t rel_depth = 0u;

  while (pos < v->struct_size)
    {
      uint32_t tok = read_be32(v->struct_blk + pos);
      pos += 4u;
      if (tok == FDT_BEGIN_NODE)
        {
          const char *nm = (const char *)(v->struct_blk + pos);
          uint32_t body = ((pos + (uint32_t)strlen(nm) + 1u) + 3u) & ~3u;
          if (rel_depth == 0u && strcmp(nm, child_name) == 0)
            {
              if (out_child != NULL)
                {
                  out_child->view = v;
                  out_child->body_pos = body;
                }
              return true;
            }
          pos = body;
          rel_depth++;
        }
      else if (tok == FDT_END_NODE)
        {
          if (rel_depth == 0u)
            {
              break;
            }
          rel_depth--;
        }
      else if (tok == FDT_PROP)
        {
          uint32_t plen = read_be32(v->struct_blk + pos);
          pos += 8u;
          pos = ((pos + plen) + 3u) & ~3u;
        }
    }

  return false;
}

static uint32_t fdt_skip_node_body(const fdt_view *v, uint32_t body_pos)
{
  uint32_t pos = body_pos;
  uint32_t rel_depth = 0u;

  while (pos < v->struct_size)
    {
      uint32_t tok = read_be32(v->struct_blk + pos);
      pos += 4u;
      if (tok == FDT_BEGIN_NODE)
        {
          const char *nm = (const char *)(v->struct_blk + pos);
          pos = ((pos + (uint32_t)strlen(nm) + 1u) + 3u) & ~3u;
          rel_depth++;
        }
      else if (tok == FDT_END_NODE)
        {
          if (rel_depth == 0u)
            {
              return pos;
            }
          rel_depth--;
        }
      else if (tok == FDT_PROP)
        {
          uint32_t plen = read_be32(v->struct_blk + pos);
          pos += 8u;
          pos = ((pos + plen) + 3u) & ~3u;
        }
    }

  return pos;
}

static bool fdt_next_child(const fdt_node_ref *parent,
                           uint32_t *io_cursor,
                           fdt_node_ref *out_child,
                           const char **out_name)
{
  const fdt_view *v = parent->view;
  uint32_t pos = *io_cursor == 0u ? parent->body_pos : *io_cursor;

  while (pos < v->struct_size)
    {
      uint32_t tok = read_be32(v->struct_blk + pos);
      pos += 4u;
      if (tok == FDT_BEGIN_NODE)
        {
          const char *nm = (const char *)(v->struct_blk + pos);
          uint32_t body = ((pos + (uint32_t)strlen(nm) + 1u) + 3u) & ~3u;
          if (out_child != NULL)
            {
              out_child->view = v;
              out_child->body_pos = body;
            }
          if (out_name != NULL)
            {
              *out_name = nm;
            }
          *io_cursor = fdt_skip_node_body(v, body);
          return true;
        }
      else if (tok == FDT_END_NODE)
        {
          *io_cursor = pos;
          return false;
        }
      else if (tok == FDT_PROP)
        {
          uint32_t plen = read_be32(v->struct_blk + pos);
          pos += 8u;
          pos = ((pos + plen) + 3u) & ~3u;
        }
    }

  *io_cursor = pos;
  return false;
}

static uint32_t fdt_count_children(const fdt_node_ref *parent)
{
  uint32_t cursor = 0u;
  uint32_t count = 0u;

  while (fdt_next_child(parent, &cursor, NULL, NULL))
    {
      count++;
    }

  return count;
}

static bool fdt_next_prop(const fdt_node_ref *node,
                          uint32_t *io_cursor,
                          const char **out_name,
                          const uint8_t **out_data,
                          uint32_t *out_len)
{
  const fdt_view *v = node->view;
  uint32_t pos = *io_cursor == 0u ? node->body_pos : *io_cursor;

  while (pos < v->struct_size)
    {
      uint32_t tok = read_be32(v->struct_blk + pos);
      pos += 4u;
      if (tok == FDT_BEGIN_NODE)
        {
          const char *nm = (const char *)(v->struct_blk + pos);
          uint32_t body = ((pos + (uint32_t)strlen(nm) + 1u) + 3u) & ~3u;
          pos = fdt_skip_node_body(v, body);
        }
      else if (tok == FDT_END_NODE)
        {
          *io_cursor = pos;
          return false;
        }
      else if (tok == FDT_PROP)
        {
          uint32_t plen = read_be32(v->struct_blk + pos);
          uint32_t noff = read_be32(v->struct_blk + pos + 4u);
          pos += 8u;
          if (out_name != NULL)
            {
              *out_name = (const char *)(v->strings_blk + noff);
            }
          if (out_data != NULL)
            {
              *out_data = v->struct_blk + pos;
            }
          if (out_len != NULL)
            {
              *out_len = plen;
            }
          *io_cursor = ((pos + plen) + 3u) & ~3u;
          return true;
        }
    }

  *io_cursor = pos;
  return false;
}

static bool fdt_read_u32_prop(const fdt_node_ref *node,
                              const char *name,
                              uint32_t *out_val)
{
  const uint8_t *data = NULL;
  uint32_t len = 0u;

  if (!fdt_get_prop(node, name, &data, &len) || len != 4u)
    {
      return false;
    }

  *out_val = read_be32(data);
  return true;
}

static bool fdt_read_u64_prop(const fdt_node_ref *node,
                              const char *name,
                              uint64_t *out_val)
{
  const uint8_t *data = NULL;
  uint32_t len = 0u;

  if (!fdt_get_prop(node, name, &data, &len) || len != 8u)
    {
      return false;
    }

  *out_val = read_be64(data);
  return true;
}

static bool fdt_read_str_prop(const fdt_node_ref *node,
                              const char *name,
                              const char **out_str)
{
  const uint8_t *data = NULL;
  uint32_t len = 0u;

  if (!fdt_get_prop(node, name, &data, &len) || !is_clean_cstring(data, len))
    {
      return false;
    }

  *out_str = (const char *)data;
  return true;
}

static uint8_t *arena_alloc(decode_ctx *ctx, size_t size, size_t align)
{
  uintptr_t base_addr;
  uintptr_t cur_addr;
  uintptr_t aligned_addr;
  size_t pad;

  if (size == 0u)
    {
      return NULL;
    }

  if (ctx->arena_base == NULL || align == 0u || (align & (align - 1u)) != 0u)
    {
      return NULL;
    }

  base_addr = (uintptr_t)ctx->arena_base;
  cur_addr = base_addr + (uintptr_t)ctx->arena_used;
  aligned_addr = (cur_addr + ((uintptr_t)align - 1u)) & ~((uintptr_t)align - 1u);
  pad = (size_t)(aligned_addr - cur_addr);

  if (pad > (size_t)(ctx->arena_cap - ctx->arena_used) ||
      size > (size_t)(ctx->arena_cap - ctx->arena_used) - pad)
    {
      return NULL;
    }

  ctx->arena_used += (uint32_t)(pad + size);
  memset((uint8_t *)aligned_addr, 0, size);
  return (uint8_t *)aligned_addr;
}

static const char *arena_strdup(decode_ctx *ctx, const char *s)
{
  size_t len;
  uint8_t *dst;

  if (s == NULL)
    {
      return NULL;
    }

  len = strlen(s) + 1u;
  dst = arena_alloc(ctx, len, 1u);
  if (dst == NULL)
    {
      return NULL;
    }

  memcpy(dst, s, len);
  return (const char *)dst;
}

static bool phandle_exists(const decode_ctx *ctx, uint32_t phandle)
{
  uint32_t i;

  for (i = 0u; i < ctx->provider_count; i++)
    {
      if (ctx->providers[i].phandle == phandle)
        {
          return true;
        }
    }

  for (i = 0u; i < ctx->device_count; i++)
    {
      if (ctx->devices[i].phandle == phandle)
        {
          return true;
        }
    }

  return false;
}

static const os_provider_entry *resolve_provider_phandle(const decode_ctx *ctx,
                                                         uint32_t phandle)
{
  uint32_t i;

  for (i = 0u; i < ctx->provider_count; i++)
    {
      if (ctx->providers[i].phandle == phandle)
        {
          return ctx->providers[i].entry;
        }
    }

  return NULL;
}

static os_device_desc *resolve_device_phandle(const decode_ctx *ctx,
                                              uint32_t phandle)
{
  uint32_t i;

  for (i = 0u; i < ctx->device_count; i++)
    {
      if (ctx->devices[i].phandle == phandle)
        {
          return &ctx->boot_desc->devices[i];
        }
    }

  return NULL;
}

static bool parse_family_name(const char *s, os_family_kind *out_kind)
{
  if (strcmp(s, "none") == 0)
    {
      *out_kind = OS_FAMILY_NONE;
      return true;
    }
  if (strcmp(s, "uart") == 0)
    {
      *out_kind = OS_FAMILY_UART;
      return true;
    }
  if (strcmp(s, "spi") == 0)
    {
      *out_kind = OS_FAMILY_SPI;
      return true;
    }
  if (strcmp(s, "i2c") == 0)
    {
      *out_kind = OS_FAMILY_I2C;
      return true;
    }
  if (strcmp(s, "mtd") == 0)
    {
      *out_kind = OS_FAMILY_MTD;
      return true;
    }
  if (strcmp(s, "block") == 0)
    {
      *out_kind = OS_FAMILY_BLOCK;
      return true;
    }
  if (strcmp(s, "usb_dev") == 0)
    {
      *out_kind = OS_FAMILY_USB_DEV;
      return true;
    }
  if (strcmp(s, "usb_serial") == 0)
    {
      *out_kind = OS_FAMILY_USB_SERIAL;
      return true;
    }
  if (strcmp(s, "usb_bulk") == 0)
    {
      *out_kind = OS_FAMILY_USB_BULK;
      return true;
    }
  if (strcmp(s, "usb_msc") == 0)
    {
      *out_kind = OS_FAMILY_USB_MSC;
      return true;
    }
  if (strcmp(s, "usb_net") == 0)
    {
      *out_kind = OS_FAMILY_USB_NET;
      return true;
    }
  if (strcmp(s, "gpio") == 0)
    {
      *out_kind = OS_FAMILY_GPIO;
      return true;
    }
  if (strcmp(s, "pwm") == 0)
    {
      *out_kind = OS_FAMILY_PWM;
      return true;
    }
  if (strcmp(s, "adc") == 0)
    {
      *out_kind = OS_FAMILY_ADC;
      return true;
    }
  if (strcmp(s, "adc_stream") == 0)
    {
      *out_kind = OS_FAMILY_ADC_STREAM;
      return true;
    }
  if (strcmp(s, "can") == 0)
    {
      *out_kind = OS_FAMILY_CAN;
      return true;
    }
  if (strcmp(s, "eth") == 0)
    {
      *out_kind = OS_FAMILY_ETH;
      return true;
    }
  return false;
}

static bool valid_init_level(uint32_t level)
{
  return level == OS_INIT_LEVEL_SOC_CORE ||
         level == OS_INIT_LEVEL_SOC_INFRA ||
         level == OS_INIT_LEVEL_BUS ||
         level == OS_INIT_LEVEL_EXTERNAL ||
         level == OS_INIT_LEVEL_FILESYSTEM ||
         level == OS_INIT_LEVEL_SERVICE;
}

static os_result allocate_storage_slice(decode_ctx *ctx,
                                        const fdt_node_ref *storage_node,
                                        uint8_t **out_ptr)
{
  const os_platform_boot_desc *bd = ctx->boot_desc;
  const char *storage_name = NULL;
  const char *req_domain = NULL;
  bool has_domain = false;
  uint32_t bytes = 0u;
  uint32_t align = 0u;
  uint32_t prop_cursor = 0u;
  const char *pname = NULL;
  uint32_t p;

  if (fdt_count_children(storage_node) != 0u)
    {
      return fail_decode(ctx, OS_TYPE_MISMATCH, "CRefStorage must not have subnodes");
    }

  while (fdt_next_prop(storage_node, &prop_cursor, &pname, NULL, NULL))
    {
      if (strcmp(pname, "storage-name") != 0 &&
          strcmp(pname, "bytes") != 0 &&
          strcmp(pname, "align") != 0 &&
          strcmp(pname, "memory-domain") != 0)
        {
          return fail_decode(ctx, OS_TYPE_MISMATCH, "unexpected property in CRefStorage");
        }
    }

  if (!fdt_read_str_prop(storage_node, "storage-name", &storage_name) ||
      storage_name[0] == '\0' ||
      !fdt_read_u32_prop(storage_node, "bytes", &bytes) ||
      bytes == 0u ||
      !fdt_read_u32_prop(storage_node, "align", &align))
    {
      return fail_decode(ctx, OS_TYPE_MISMATCH, "malformed CRefStorage properties");
    }

  if (align == 0u)
    {
      align = 1u;
    }
  if ((align & (align - 1u)) != 0u)
    {
      return fail_decode(ctx, OS_ALIGNMENT_ERROR, "CRefStorage align is not power of two");
    }

  if (fdt_get_prop(storage_node, "memory-domain", NULL, NULL))
    {
      if (!fdt_read_str_prop(storage_node, "memory-domain", &req_domain) ||
          req_domain[0] == '\0')
        {
          return fail_decode(ctx, OS_TYPE_MISMATCH, "invalid CRefStorage memory-domain");
        }
      has_domain = true;
    }

  if (has_domain && ctx->memory_window_count > 0u)
    {
      bool found_win = false;
      uint32_t w;
      for (w = 0u; w < ctx->memory_window_count; w++)
        {
          const os_memory_window *win = &ctx->memory_windows[w];
          if (win->name != NULL && ascii_ieq(win->name, req_domain))
            {
              if ((win->access & OS_MEMORY_ACCESS_RW) != OS_MEMORY_ACCESS_RW)
                {
                  return fail_decode(ctx, OS_PERMISSION_DENIED,
                                     "CRefStorage domain is not read-write");
                }
              found_win = true;
              break;
            }
        }
      if (!found_win)
        {
          return fail_decode(ctx, OS_DMA_UNREACHABLE,
                             "CRefStorage memory-domain missing in memory_windows");
        }
    }

  for (int pass = 0; pass < (has_domain ? 1 : 2); pass++)
    {
      for (p = 0u; p < bd->storage_pool_count; p++)
        {
          const os_storage_pool_desc *pool = &bd->storage_pools[p];
          uintptr_t base_addr;
          uintptr_t cur_addr;
          uintptr_t aligned_addr;
          size_t pad;

          if (pool->buffer == NULL || pool->bytes == 0u)
            {
              continue;
            }

          if (pool->family != OS_FAMILY_NONE &&
              pool->family != ctx->cur_dev_family)
            {
              continue;
            }

          if (has_domain)
            {
              if (pool->memory_domain == NULL || !ascii_ieq(pool->memory_domain, req_domain))
                {
                  continue;
                }
            }
          else if (pass == 0 && pool->memory_domain != NULL)
            {
              continue;
            }

          base_addr = (uintptr_t)pool->buffer;
          cur_addr = base_addr + (uintptr_t)ctx->storage_used[p];
          aligned_addr = (cur_addr + ((uintptr_t)align - 1u)) & ~((uintptr_t)align - 1u);
          pad = (size_t)(aligned_addr - cur_addr);
          if (pad <= (size_t)(pool->bytes - ctx->storage_used[p]) &&
              (size_t)bytes <= (size_t)(pool->bytes - ctx->storage_used[p]) - pad)
            {
              ctx->storage_used[p] += (uint32_t)(pad + (size_t)bytes);
              memset((uint8_t *)aligned_addr, 0, bytes);
              *out_ptr = (uint8_t *)aligned_addr;
              return OS_RESULT_OK;
            }
        }
    }

  return fail_decode(ctx, OS_NO_MEMORY, "CRefStorage exceeds firmware storage pool capacity");
}

static os_result decode_scalar_value(decode_ctx *ctx,
                                     os_dtb_field_kind kind,
                                     uint16_t dst_size,
                                     const uint8_t *data,
                                     uint32_t len,
                                     uint8_t *dst)
{
  switch (kind)
    {
      case OS_DTB_FIELD_U8:
        {
          uint32_t v;
          if (len != 4u || dst_size != 1u)
            {
              return fail_decode(ctx, OS_TYPE_MISMATCH, "U8 size/length mismatch");
            }
          v = read_be32(data);
          if (v > UINT8_MAX)
            {
              return fail_decode(ctx, OS_INVALID_ARGUMENT, "U8 value out of range");
            }
          dst[0] = (uint8_t)v;
          return OS_RESULT_OK;
        }

      case OS_DTB_FIELD_I8:
        {
          int32_t s;
          int8_t v;
          if (len != 4u || dst_size != 1u)
            {
              return fail_decode(ctx, OS_TYPE_MISMATCH, "I8 size/length mismatch");
            }
          s = (int32_t)read_be32(data);
          if (s < INT8_MIN || s > INT8_MAX)
            {
              return fail_decode(ctx, OS_INVALID_ARGUMENT, "I8 value out of range");
            }
          v = (int8_t)s;
          memcpy(dst, &v, 1u);
          return OS_RESULT_OK;
        }

      case OS_DTB_FIELD_U16:
        {
          uint32_t v;
          uint16_t u16;
          if (len != 4u || dst_size != 2u)
            {
              return fail_decode(ctx, OS_TYPE_MISMATCH, "U16 size/length mismatch");
            }
          v = read_be32(data);
          if (v > UINT16_MAX)
            {
              return fail_decode(ctx, OS_INVALID_ARGUMENT, "U16 value out of range");
            }
          u16 = (uint16_t)v;
          memcpy(dst, &u16, 2u);
          return OS_RESULT_OK;
        }

      case OS_DTB_FIELD_I16:
        {
          int32_t s;
          int16_t i16;
          if (len != 4u || dst_size != 2u)
            {
              return fail_decode(ctx, OS_TYPE_MISMATCH, "I16 size/length mismatch");
            }
          s = (int32_t)read_be32(data);
          if (s < INT16_MIN || s > INT16_MAX)
            {
              return fail_decode(ctx, OS_INVALID_ARGUMENT, "I16 value out of range");
            }
          i16 = (int16_t)s;
          memcpy(dst, &i16, 2u);
          return OS_RESULT_OK;
        }

      case OS_DTB_FIELD_U32:
        {
          uint32_t v;
          if (len != 4u)
            {
              return fail_decode(ctx, OS_TYPE_MISMATCH, "U32 FDT length != 4");
            }
          v = read_be32(data);
          if (dst_size == 4u)
            {
              memcpy(dst, &v, 4u);
              return OS_RESULT_OK;
            }
          if (dst_size == 1u && v <= UINT8_MAX)
            {
              uint8_t u8 = (uint8_t)v;
              memcpy(dst, &u8, 1u);
              return OS_RESULT_OK;
            }
          if (dst_size == 2u && v <= UINT16_MAX)
            {
              uint16_t u16 = (uint16_t)v;
              memcpy(dst, &u16, 2u);
              return OS_RESULT_OK;
            }
          return fail_decode(ctx, OS_TYPE_MISMATCH, "U32 target field size/range mismatch");
        }

      case OS_DTB_FIELD_I32:
        {
          int32_t s;
          if (len != 4u)
            {
              return fail_decode(ctx, OS_TYPE_MISMATCH, "I32 FDT length != 4");
            }
          s = (int32_t)read_be32(data);
          if (dst_size == 4u)
            {
              memcpy(dst, &s, 4u);
              return OS_RESULT_OK;
            }
          if (dst_size == 1u && s >= INT8_MIN && s <= INT8_MAX)
            {
              int8_t i8 = (int8_t)s;
              memcpy(dst, &i8, 1u);
              return OS_RESULT_OK;
            }
          if (dst_size == 2u && s >= INT16_MIN && s <= INT16_MAX)
            {
              int16_t i16 = (int16_t)s;
              memcpy(dst, &i16, 2u);
              return OS_RESULT_OK;
            }
          return fail_decode(ctx, OS_TYPE_MISMATCH, "I32 target field size/range mismatch");
        }

      case OS_DTB_FIELD_U64:
        {
          uint64_t v;
          if (len != 8u || dst_size != 8u)
            {
              return fail_decode(ctx, OS_TYPE_MISMATCH, "U64 size/length mismatch");
            }
          v = read_be64(data);
          memcpy(dst, &v, 8u);
          return OS_RESULT_OK;
        }

      case OS_DTB_FIELD_I64:
        {
          int64_t s;
          if (len != 8u || dst_size != 8u)
            {
              return fail_decode(ctx, OS_TYPE_MISMATCH, "I64 size/length mismatch");
            }
          s = (int64_t)read_be64(data);
          memcpy(dst, &s, 8u);
          return OS_RESULT_OK;
        }

      case OS_DTB_FIELD_BOOL:
        {
          uint32_t v;
          bool b;
          if (len != 4u || dst_size != sizeof(bool))
            {
              return fail_decode(ctx, OS_TYPE_MISMATCH, "BOOL size/length mismatch");
            }
          v = read_be32(data);
          if (v > 1u)
            {
              return fail_decode(ctx, OS_INVALID_ARGUMENT, "BOOL value must be 0 or 1");
            }
          b = (v == 1u);
          memcpy(dst, &b, sizeof(bool));
          return OS_RESULT_OK;
        }

      case OS_DTB_FIELD_SIZE:
        {
          uint64_t v;
          size_t sz;
          if (len != 8u || dst_size != sizeof(size_t))
            {
              return fail_decode(ctx, OS_TYPE_MISMATCH, "SIZE size/length mismatch");
            }
          v = read_be64(data);
          if (v > (uint64_t)SIZE_MAX)
            {
              return fail_decode(ctx, OS_INVALID_ARGUMENT, "SIZE overflows size_t");
            }
          sz = (size_t)v;
          memcpy(dst, &sz, sizeof(size_t));
          return OS_RESULT_OK;
        }

      case OS_DTB_FIELD_UINTPTR:
        {
          uint64_t v;
          uintptr_t up;
          if (len != 8u || dst_size != sizeof(uintptr_t))
            {
              return fail_decode(ctx, OS_TYPE_MISMATCH, "UINTPTR size/length mismatch");
            }
          v = read_be64(data);
          if (v > (uint64_t)UINTPTR_MAX)
            {
              return fail_decode(ctx, OS_INVALID_ARGUMENT, "UINTPTR overflows uintptr_t");
            }
          up = (uintptr_t)v;
          memcpy(dst, &up, sizeof(uintptr_t));
          return OS_RESULT_OK;
        }

      case OS_DTB_FIELD_STR:
        {
          const char *dup_s;
          if (!is_clean_cstring(data, len) || dst_size != sizeof(const char *))
            {
              return fail_decode(ctx, OS_TYPE_MISMATCH, "STR invalid cstring or field size");
            }
          dup_s = arena_strdup(ctx, (const char *)data);
          if (dup_s == NULL)
            {
              return fail_decode(ctx, OS_NO_MEMORY, "config_arena exhausted copying string");
            }
          memcpy(dst, &dup_s, sizeof(const char *));
          return OS_RESULT_OK;
        }

      case OS_DTB_FIELD_REF_NODE:
        {
          uint32_t ph;
          const os_device_desc *target;
          if (len != 4u || dst_size != sizeof(const os_device_desc *))
            {
              return fail_decode(ctx, OS_TYPE_MISMATCH, "REF_NODE size/length mismatch");
            }
          ph = read_be32(data);
          target = resolve_device_phandle(ctx, ph);
          if (target == NULL)
            {
              return fail_decode(ctx, OS_NOT_FOUND, "REF_NODE target phandle not found");
            }
          memcpy(dst, &target, sizeof(const os_device_desc *));
          return OS_RESULT_OK;
        }

      case OS_DTB_FIELD_REF_PROVIDER:
        {
          uint32_t ph;
          const os_provider_entry *pe;
          const os_provider *prov;
          if (len != 4u || dst_size != sizeof(const os_provider *))
            {
              return fail_decode(ctx, OS_TYPE_MISMATCH, "REF_PROVIDER size/length mismatch");
            }
          ph = read_be32(data);
          pe = resolve_provider_phandle(ctx, ph);
          if (pe == NULL || pe->provider == NULL)
            {
              return fail_decode(ctx, OS_NOT_FOUND, "REF_PROVIDER target phandle not found");
            }
          prov = pe->provider;
          memcpy(dst, &prov, sizeof(const os_provider *));
          return OS_RESULT_OK;
        }

      default:
        return fail_decode(ctx, OS_TYPE_MISMATCH, "unsupported scalar field kind");
    }
}

static const os_dtb_field_desc *find_field_desc(const os_dtb_field_desc *fields,
                                                uint16_t field_count,
                                                const char *name)
{
  uint16_t i;

  for (i = 0u; i < field_count; i++)
    {
      if (fields[i].name != NULL && strcmp(fields[i].name, name) == 0)
        {
          return &fields[i];
        }
    }

  return NULL;
}

static bool is_companion_count_field(const char *name)
{
  size_t len;

  if (name == NULL)
    {
      return false;
    }

  if (strcmp(name, "count") == 0)
    {
      return true;
    }

  len = strlen(name);
  return len > 6u && strcmp(name + (len - 6u), "_count") == 0;
}

static bool map_scalar_array_kind(os_dtb_field_kind kind,
                                  os_dtb_field_kind *out_scalar_kind,
                                  uint16_t *out_elem_size,
                                  size_t *out_elem_align,
                                  uint32_t *out_cell_bytes)
{
  switch (kind)
    {
      case OS_DTB_FIELD_ARRAY_U8:
        *out_scalar_kind = OS_DTB_FIELD_U8;
        *out_elem_size   = 1u;
        *out_elem_align  = 1u;
        *out_cell_bytes  = 4u;
        return true;

      case OS_DTB_FIELD_ARRAY_I8:
        *out_scalar_kind = OS_DTB_FIELD_I8;
        *out_elem_size   = 1u;
        *out_elem_align  = 1u;
        *out_cell_bytes  = 4u;
        return true;

      case OS_DTB_FIELD_ARRAY_U16:
        *out_scalar_kind = OS_DTB_FIELD_U16;
        *out_elem_size   = 2u;
        *out_elem_align  = _Alignof(uint16_t);
        *out_cell_bytes  = 4u;
        return true;

      case OS_DTB_FIELD_ARRAY_I16:
        *out_scalar_kind = OS_DTB_FIELD_I16;
        *out_elem_size   = 2u;
        *out_elem_align  = _Alignof(int16_t);
        *out_cell_bytes  = 4u;
        return true;

      case OS_DTB_FIELD_ARRAY_U32:
        *out_scalar_kind = OS_DTB_FIELD_U32;
        *out_elem_size   = 4u;
        *out_elem_align  = _Alignof(uint32_t);
        *out_cell_bytes  = 4u;
        return true;

      case OS_DTB_FIELD_ARRAY_I32:
        *out_scalar_kind = OS_DTB_FIELD_I32;
        *out_elem_size   = 4u;
        *out_elem_align  = _Alignof(int32_t);
        *out_cell_bytes  = 4u;
        return true;

      case OS_DTB_FIELD_ARRAY_BOOL:
        *out_scalar_kind = OS_DTB_FIELD_BOOL;
        *out_elem_size   = (uint16_t)sizeof(bool);
        *out_elem_align  = _Alignof(bool);
        *out_cell_bytes  = 4u;
        return true;

      case OS_DTB_FIELD_ARRAY_U64:
        *out_scalar_kind = OS_DTB_FIELD_U64;
        *out_elem_size   = 8u;
        *out_elem_align  = _Alignof(uint64_t);
        *out_cell_bytes  = 8u;
        return true;

      case OS_DTB_FIELD_ARRAY_I64:
        *out_scalar_kind = OS_DTB_FIELD_I64;
        *out_elem_size   = 8u;
        *out_elem_align  = _Alignof(int64_t);
        *out_cell_bytes  = 8u;
        return true;

      case OS_DTB_FIELD_ARRAY_SIZE:
        *out_scalar_kind = OS_DTB_FIELD_SIZE;
        *out_elem_size   = (uint16_t)sizeof(size_t);
        *out_elem_align  = _Alignof(size_t);
        *out_cell_bytes  = 8u;
        return true;

      case OS_DTB_FIELD_ARRAY_UINTPTR:
        *out_scalar_kind = OS_DTB_FIELD_UINTPTR;
        *out_elem_size   = (uint16_t)sizeof(uintptr_t);
        *out_elem_align  = _Alignof(uintptr_t);
        *out_cell_bytes  = 8u;
        return true;

      default:
        return false;
    }
}

static os_result decode_struct_fields(decode_ctx *ctx,
                                      const fdt_node_ref *struct_node,
                                      const os_dtb_field_desc *fields,
                                      uint16_t field_count,
                                      uint8_t *struct_out,
                                      size_t struct_size,
                                      uint32_t depth)
{
  uint32_t cursor;
  const char *item_name = NULL;
  uint16_t i;
  bool has_prev_arr_count = false;
  uint32_t prev_arr_count = 0u;

  if (depth > OS_DTB_MAX_SCHEMA_DEPTH)
    {
      return fail_decode(ctx, OS_CONFIG_CONFLICT, "struct schema nesting exceeds max depth");
    }

  if (field_count > 0u && (fields == NULL || struct_out == NULL))
    {
      return fail_decode(ctx, OS_CONFIG_CONFLICT, "missing decode table or destination buffer");
    }

  for (i = 0u; i < field_count; i++)
    {
      const os_dtb_field_desc *f = &fields[i];
      if (f->name == NULL || f->size == 0u ||
          (size_t)f->offset > struct_size ||
          (size_t)f->size > struct_size - (size_t)f->offset)
        {
          return fail_decode(ctx, OS_CONFIG_CONFLICT, "field offset/size exceeds target struct");
        }
    }

  /* Reject any unexpected property or subnode not declared in fields[] */
  cursor = 0u;
  while (fdt_next_prop(struct_node, &cursor, &item_name, NULL, NULL))
    {
      if (find_field_desc(fields, field_count, item_name) == NULL)
        {
          return fail_decode(ctx, OS_TYPE_MISMATCH, "unknown FDT property in config struct");
        }
    }

  cursor = 0u;
  while (fdt_next_child(struct_node, &cursor, NULL, &item_name))
    {
      if (find_field_desc(fields, field_count, item_name) == NULL)
        {
          return fail_decode(ctx, OS_TYPE_MISMATCH, "unknown FDT subnode in config struct");
        }
    }

  for (i = 0u; i < field_count; i++)
    {
      const os_dtb_field_desc *f = &fields[i];
      uint8_t *dst;
      const uint8_t *pdata = NULL;
      uint32_t plen = 0u;
      bool has_prop;
      fdt_node_ref subnode;
      bool has_subnode;

      if (f->name == NULL || f->size == 0u ||
          (size_t)f->offset > struct_size ||
          (size_t)f->size > struct_size - (size_t)f->offset)
        {
          return fail_decode(ctx, OS_CONFIG_CONFLICT, "field offset/size exceeds target struct");
        }

      dst = struct_out + f->offset;
      has_prop = fdt_get_prop(struct_node, f->name, &pdata, &plen);
      has_subnode = fdt_find_child(struct_node, f->name, &subnode);

      if (has_prop && has_subnode)
        {
          return fail_decode(ctx, OS_CONFIG_CONFLICT, "field present as both property and subnode");
        }

      switch (f->kind)
        {
          case OS_DTB_FIELD_STRUCT:
            has_prev_arr_count = false;
            if (!has_subnode || f->subfields == NULL || f->elem_size != f->size)
              {
                return fail_decode(ctx, OS_TYPE_MISMATCH, "missing or invalid nested CStruct subnode");
              }
            OS_TRY(decode_struct_fields(ctx, &subnode, f->subfields,
                                        f->subfield_count, dst, f->size, depth + 1u));
            break;

          case OS_DTB_FIELD_PTR_OR_NULL:
            has_prev_arr_count = false;
            if (f->size != sizeof(uintptr_t))
              {
                return fail_decode(ctx, OS_CONFIG_CONFLICT, "PTR_OR_NULL field is not pointer-sized");
              }
            if (has_prop)
              {
                uintptr_t null_ptr = 0u;
                if (plen != 0u)
                  {
                    return fail_decode(ctx, OS_TYPE_MISMATCH, "PTR_OR_NULL property must be empty");
                  }
                memcpy(dst, &null_ptr, sizeof(uintptr_t));
              }
            else if (has_subnode && f->subfields != NULL && f->elem_size > 0u)
              {
                uint8_t *nested_buf = arena_alloc(ctx, f->elem_size, _Alignof(max_align_t) > 8u ? 8u : _Alignof(max_align_t));
                if (nested_buf == NULL)
                  {
                    return fail_decode(ctx, OS_NO_MEMORY, "config_arena exhausted on PTR_OR_NULL struct");
                  }
                OS_TRY(decode_struct_fields(ctx, &subnode, f->subfields,
                                            f->subfield_count, nested_buf,
                                            f->elem_size, depth + 1u));
                memcpy(dst, &nested_buf, sizeof(uint8_t *));
              }
            else
              {
                return fail_decode(ctx, OS_TYPE_MISMATCH, "invalid or missing PTR_OR_NULL field");
              }
            break;

          case OS_DTB_FIELD_REF_STORAGE:
            {
              uint8_t *slice_ptr = NULL;
              has_prev_arr_count = false;
              if (f->size != sizeof(uint8_t *))
                {
                  return fail_decode(ctx, OS_CONFIG_CONFLICT, "REF_STORAGE field is not pointer-sized");
                }
              if (has_prop)
                {
                  if (plen != 0u)
                    {
                      return fail_decode(ctx, OS_TYPE_MISMATCH, "REF_STORAGE property must be empty");
                    }
                  memcpy(dst, &slice_ptr, sizeof(uint8_t *));
                }
              else if (has_subnode)
                {
                  OS_TRY(allocate_storage_slice(ctx, &subnode, &slice_ptr));
                  memcpy(dst, &slice_ptr, sizeof(uint8_t *));
                }
              else
                {
                  return fail_decode(ctx, OS_TYPE_MISMATCH, "missing or invalid REF_STORAGE field");
                }
              break;
            }

          case OS_DTB_FIELD_ARRAY:
            {
              uint32_t arr_count = 0u;
              uint8_t *arr_buf;
              uint32_t idx;

              has_prev_arr_count = false;
              if (!has_subnode || f->size != sizeof(uint8_t *) ||
                  f->subfields == NULL || f->subfield_count == 0u ||
                  f->elem_size == 0u || f->max_count == 0u)
                {
                  return fail_decode(ctx, OS_TYPE_MISMATCH, "missing or invalid struct ARRAY subnode");
                }
              if (!fdt_read_u32_prop(&subnode, "count", &arr_count) ||
                  arr_count == 0u || arr_count > f->max_count ||
                  fdt_count_children(&subnode) != arr_count)
                {
                  return fail_decode(ctx, arr_count > f->max_count ? OS_NO_MEMORY : OS_TYPE_MISMATCH,
                                     "ARRAY count invalid or exceeds max_count");
                }
              if ((size_t)arr_count > SIZE_MAX / (size_t)f->elem_size)
                {
                  return fail_decode(ctx, OS_NO_MEMORY, "ARRAY byte size overflow");
                }

              arr_buf = arena_alloc(ctx, (size_t)arr_count * (size_t)f->elem_size, 8u);
              if (arr_buf == NULL)
                {
                  return fail_decode(ctx, OS_NO_MEMORY, "config_arena exhausted on ARRAY");
                }

              for (idx = 0u; idx < arr_count; idx++)
                {
                  char item_key[24];
                  fdt_node_ref item_node;
                  uint8_t *elem_dst = arr_buf + (size_t)idx * (size_t)f->elem_size;

                  snprintf(item_key, sizeof(item_key), "item-%u", (unsigned)idx);
                  if (!fdt_find_child(&subnode, item_key, &item_node))
                    {
                      return fail_decode(ctx, OS_TYPE_MISMATCH, "missing ARRAY item-i subnode");
                    }

                  OS_TRY(decode_struct_fields(ctx, &item_node, f->subfields,
                                              f->subfield_count, elem_dst,
                                              f->elem_size, depth + 1u));
                }

              memcpy(dst, &arr_buf, sizeof(uint8_t *));
              has_prev_arr_count = true;
              prev_arr_count = arr_count;
              break;
            }

          case OS_DTB_FIELD_ARRAY_U8:
          case OS_DTB_FIELD_ARRAY_I8:
          case OS_DTB_FIELD_ARRAY_U16:
          case OS_DTB_FIELD_ARRAY_I16:
          case OS_DTB_FIELD_ARRAY_U32:
          case OS_DTB_FIELD_ARRAY_I32:
          case OS_DTB_FIELD_ARRAY_U64:
          case OS_DTB_FIELD_ARRAY_I64:
          case OS_DTB_FIELD_ARRAY_BOOL:
          case OS_DTB_FIELD_ARRAY_SIZE:
          case OS_DTB_FIELD_ARRAY_UINTPTR:
            {
              os_dtb_field_kind scalar_kind = OS_DTB_FIELD_U32;
              uint16_t expected_elem_size = 0u;
              size_t elem_align = 1u;
              uint32_t cell_bytes = 4u;
              uint32_t arr_count;
              uint8_t *arr_buf = NULL;
              uint32_t idx;

              has_prev_arr_count = false;
              if (!map_scalar_array_kind(f->kind, &scalar_kind,
                                         &expected_elem_size, &elem_align,
                                         &cell_bytes))
                {
                  return fail_decode(ctx, OS_CONFIG_CONFLICT, "unsupported scalar ARRAY kind");
                }

              if (!has_prop || f->size != sizeof(uint8_t *) ||
                  f->subfields != NULL || f->subfield_count != 0u ||
                  f->elem_size != expected_elem_size)
                {
                  return fail_decode(ctx, OS_TYPE_MISMATCH, "missing or invalid scalar ARRAY property");
                }

              if ((plen % cell_bytes) != 0u)
                {
                  return fail_decode(ctx, OS_TYPE_MISMATCH, "scalar ARRAY byte length misaligned");
                }

              arr_count = plen / cell_bytes;
              if (arr_count > (uint32_t)f->max_count)
                {
                  return fail_decode(ctx, OS_NO_MEMORY, "scalar ARRAY count exceeds max_count");
                }

              if (arr_count > 0u)
                {
                  if ((size_t)arr_count > SIZE_MAX / (size_t)expected_elem_size)
                    {
                      return fail_decode(ctx, OS_NO_MEMORY, "scalar ARRAY byte size overflow");
                    }

                  arr_buf = arena_alloc(ctx, (size_t)arr_count * (size_t)expected_elem_size,
                                        elem_align);
                  if (arr_buf == NULL)
                    {
                      return fail_decode(ctx, OS_NO_MEMORY, "config_arena exhausted on scalar ARRAY");
                    }

                  for (idx = 0u; idx < arr_count; idx++)
                    {
                      OS_TRY(decode_scalar_value(
                          ctx,
                          scalar_kind,
                          expected_elem_size,
                          pdata + (size_t)idx * (size_t)cell_bytes,
                          cell_bytes,
                          arr_buf + (size_t)idx * (size_t)expected_elem_size));
                    }
                }

              memcpy(dst, &arr_buf, sizeof(uint8_t *));
              has_prev_arr_count = true;
              prev_arr_count = arr_count;
              break;
            }

          case OS_DTB_FIELD_BYTES:
            {
              os_dtb_bytes out_bytes;
              has_prev_arr_count = false;
              if (!has_prop)
                {
                  return fail_decode(ctx, OS_TYPE_MISMATCH, "missing BYTES property in struct");
                }
              if (f->size != sizeof(os_dtb_bytes))
                {
                  return fail_decode(ctx, OS_CONFIG_CONFLICT, "BYTES field size != sizeof(os_dtb_bytes)");
                }
              if (plen > OS_DTB_BYTES_MAX_LEN)
                {
                  return fail_decode(ctx, OS_INVALID_ARGUMENT, "BYTES property exceeds 16384B hard limit");
                }
              if (f->max_count > 0u && plen > (uint32_t)f->max_count)
                {
                  return fail_decode(ctx, OS_INVALID_ARGUMENT, "BYTES property exceeds schema max_count");
                }
              if (plen == 0u)
                {
                  out_bytes.data = NULL;
                  out_bytes.len = 0u;
                }
              else
                {
                  uint8_t *copy_buf = arena_alloc(ctx, (size_t)plen, 4u);
                  if (copy_buf == NULL)
                    {
                      return fail_decode(ctx, OS_NO_MEMORY, "config_arena exhausted copying BYTES");
                    }
                  memcpy(copy_buf, pdata, (size_t)plen);
                  out_bytes.data = copy_buf;
                  out_bytes.len = plen;
                }
              memcpy(dst, &out_bytes, sizeof(os_dtb_bytes));
              break;
            }

          default:
            if (!has_prop)
              {
                return fail_decode(ctx, OS_TYPE_MISMATCH, "missing scalar property in struct");
              }
            OS_TRY(decode_scalar_value(ctx, f->kind, f->size, pdata, plen, dst));
            if (has_prev_arr_count &&
                f->kind == OS_DTB_FIELD_U32 &&
                f->size == sizeof(uint32_t) &&
                is_companion_count_field(f->name))
              {
                uint32_t declared_count = 0u;
                memcpy(&declared_count, dst, sizeof(uint32_t));
                if (declared_count != prev_arr_count)
                  {
                    return fail_decode(ctx, OS_CONFIG_CONFLICT,
                                       "ARRAY count field does not match decoded element count");
                  }
              }
            has_prev_arr_count = false;
            break;
        }
    }

  return OS_RESULT_OK;
}

static os_result decode_optional_or_struct_node(decode_ctx *ctx,
                                                const fdt_node_ref *parent_node,
                                                const char *child_name,
                                                size_t cfg_size,
                                                size_t cfg_align,
                                                const os_dtb_field_desc *fields,
                                                uint16_t field_count,
                                                uint8_t **out_cfg)
{
  const uint8_t *pdata = NULL;
  uint32_t plen = 0u;
  fdt_node_ref sub;
  bool has_prop = fdt_get_prop(parent_node, child_name, &pdata, &plen);
  bool has_sub = fdt_find_child(parent_node, child_name, &sub);

  *out_cfg = NULL;
  if (has_prop && has_sub)
    {
      return fail_decode(ctx, OS_CONFIG_CONFLICT, "config node present as both prop and subnode");
    }

  if (cfg_size == 0u)
    {
      if (has_prop && plen == 0u)
        {
          return OS_RESULT_OK;
        }
      if (has_sub && field_count == 0u && fdt_count_children(&sub) == 0u)
        {
          uint32_t prop_cursor = 0u;
          const char *pname = NULL;
          if (!fdt_next_prop(&sub, &prop_cursor, &pname, NULL, NULL))
            {
              return OS_RESULT_OK;
            }
        }
      if (!has_prop && !has_sub && field_count == 0u)
        {
          return OS_RESULT_OK;
        }
      return fail_decode(ctx, OS_TYPE_MISMATCH, "unexpected non-empty config for 0-byte schema");
    }

  if (has_prop && plen == 0u && field_count == 0u)
    {
      return OS_RESULT_OK;
    }

  if (!has_sub)
    {
      return fail_decode(ctx, OS_TYPE_MISMATCH, "missing required config subnode");
    }

  {
    size_t align = cfg_align > 0u ? cfg_align : 8u;
    uint8_t *buf;
    if ((align & (align - 1u)) != 0u)
      {
        align = 8u;
      }
    buf = arena_alloc(ctx, cfg_size, align);
    if (buf == NULL)
      {
        return fail_decode(ctx, OS_NO_MEMORY, "config_arena exhausted allocating config struct");
      }
    OS_TRY(decode_struct_fields(ctx, &sub, fields, field_count, buf, cfg_size, 0u));
    *out_cfg = buf;
    return OS_RESULT_OK;
  }
}

static os_result decode_memory_windows_node(decode_ctx *ctx,
                                            const fdt_node_ref *root,
                                            os_dtb_decoded_meta *out_meta)
{
  fdt_node_ref mw_node;
  uint32_t win_count = 0u;
  uint32_t prop_cursor = 0u;
  const char *pname = NULL;
  os_memory_window *wins;
  uint32_t w;

  ctx->memory_windows = ctx->boot_desc->memory_windows;
  ctx->memory_window_count = ctx->boot_desc->memory_window_count;
  if (out_meta != NULL)
    {
      out_meta->memory_windows = ctx->memory_windows;
      out_meta->memory_window_count = ctx->memory_window_count;
    }

  if (fdt_get_prop(root, "memory-windows", NULL, NULL))
    {
      return fail_decode(ctx, OS_TYPE_MISMATCH,
                         "/memory-windows must be a subnode");
    }

  if (!fdt_find_child(root, "memory-windows", &mw_node))
    {
      return OS_RESULT_OK;
    }

  while (fdt_next_prop(&mw_node, &prop_cursor, &pname, NULL, NULL))
    {
      if (strcmp(pname, "count") != 0)
        {
          return fail_decode(ctx, OS_TYPE_MISMATCH,
                             "unexpected property in /memory-windows");
        }
    }

  if (!fdt_read_u32_prop(&mw_node, "count", &win_count))
    {
      return fail_decode(ctx, OS_INVALID_ARGUMENT,
                         "missing or invalid /memory-windows count");
    }

  if (fdt_count_children(&mw_node) != win_count)
    {
      return fail_decode(ctx,
                         OS_INVALID_ARGUMENT,
                         "/memory-windows count mismatch");
    }

  if ((size_t)win_count > SIZE_MAX / sizeof(os_memory_window))
    {
      return fail_decode(ctx, OS_NO_MEMORY,
                         "/memory-windows byte size overflow");
    }

  if (win_count == 0u)
    {
      ctx->memory_windows = NULL;
      ctx->memory_window_count = 0u;
      if (out_meta != NULL)
        {
          out_meta->memory_windows = NULL;
          out_meta->memory_window_count = 0u;
        }
      return OS_RESULT_OK;
    }

  wins = (os_memory_window *)arena_alloc(
      ctx,
      (size_t)win_count * sizeof(os_memory_window),
      _Alignof(os_memory_window));
  if (wins == NULL)
    {
      return fail_decode(ctx, OS_NO_MEMORY,
                         "config_arena exhausted on /memory-windows");
    }

  for (w = 0u; w < win_count; w++)
    {
      char item_key[24];
      fdt_node_ref witem;
      uint32_t wprop_cursor = 0u;
      const char *wpname = NULL;
      const char *raw_name = NULL;
      const char *dup_name;
      uint64_t cpu_u64 = 0u;
      uint64_t dma_u64 = 0u;
      uint64_t size_u64 = 0u;
      uint64_t master_mask = 0u;
      uint32_t access = 0u;
      uint32_t cache_policy = 0u;
      uint32_t cache_line = 0u;
      uint64_t cur_end;
      uint32_t prev;

      snprintf(item_key, sizeof(item_key), "item-%u", (unsigned)w);
      if (!fdt_find_child(&mw_node, item_key, &witem) ||
          fdt_count_children(&witem) != 0u)
        {
          return fail_decode(ctx, OS_INVALID_ARGUMENT,
                             "missing or invalid /memory-windows item-i");
        }

      while (fdt_next_prop(&witem, &wprop_cursor, &wpname, NULL, NULL))
        {
          if (strcmp(wpname, "name") != 0 &&
              strcmp(wpname, "cpu-base") != 0 &&
              strcmp(wpname, "dma-base") != 0 &&
              strcmp(wpname, "size") != 0 &&
              strcmp(wpname, "master-mask") != 0 &&
              strcmp(wpname, "access") != 0 &&
              strcmp(wpname, "cache-policy") != 0 &&
              strcmp(wpname, "cache-line-bytes") != 0)
            {
              return fail_decode(ctx, OS_TYPE_MISMATCH,
                                 "unexpected property in /memory-windows item");
            }
        }

      if (!fdt_read_str_prop(&witem, "name", &raw_name) ||
          raw_name[0] == '\0' ||
          !fdt_read_u64_prop(&witem, "cpu-base", &cpu_u64) ||
          !fdt_read_u64_prop(&witem, "dma-base", &dma_u64) ||
          !fdt_read_u64_prop(&witem, "size", &size_u64) ||
          !fdt_read_u64_prop(&witem, "master-mask", &master_mask) ||
          !fdt_read_u32_prop(&witem, "access", &access) ||
          !fdt_read_u32_prop(&witem, "cache-policy", &cache_policy) ||
          !fdt_read_u32_prop(&witem, "cache-line-bytes", &cache_line))
        {
          return fail_decode(ctx, OS_TYPE_MISMATCH,
                             "malformed /memory-windows item properties");
        }

      if (size_u64 == 0u ||
          size_u64 > (uint64_t)SIZE_MAX ||
          cpu_u64 > (uint64_t)UINTPTR_MAX ||
          (size_u64 - 1u) > (uint64_t)UINTPTR_MAX - cpu_u64 ||
          dma_u64 > (uint64_t)UINTPTR_MAX ||
          (size_u64 - 1u) > (uint64_t)UINTPTR_MAX - dma_u64 ||
          access == 0u ||
          (access & ~(uint32_t)(OS_MEMORY_ACCESS_RW |
                                OS_MEMORY_ACCESS_EXECUTE)) != 0u ||
          (cache_policy != OS_CACHE_POLICY_NONE &&
           cache_policy != OS_CACHE_POLICY_WRITE_THROUGH &&
           cache_policy != OS_CACHE_POLICY_WRITE_BACK) ||
          cache_line > UINT16_MAX)
        {
          return fail_decode(ctx, OS_INVALID_ARGUMENT,
                             "/memory-windows item out of bounds");
        }

      if (cache_policy != OS_CACHE_POLICY_NONE)
        {
          if (cache_line == 0u || (cache_line & (cache_line - 1u)) != 0u)
            {
              return fail_decode(ctx, OS_ALIGNMENT_ERROR,
                                 "/memory-windows cached window requires power-of-2 cache-line-bytes");
            }
          if (size_u64 > (uint64_t)UINTPTR_MAX - cpu_u64 ||
              (cpu_u64 + size_u64) >
                (uint64_t)UINTPTR_MAX - ((uint64_t)cache_line - 1u))
            {
              return fail_decode(ctx, OS_CONFIG_CONFLICT,
                                 "/memory-windows cached window overflows cache-line alignment");
            }
        }
      else if (cache_line != 0u && (cache_line & (cache_line - 1u)) != 0u)
        {
          return fail_decode(ctx, OS_ALIGNMENT_ERROR,
                             "/memory-windows cache-line-bytes is not power-of-2");
        }

      cur_end = cpu_u64 + (size_u64 - 1u);
      for (prev = 0u; prev < w; prev++)
        {
          uint64_t prev_start = (uint64_t)wins[prev].cpu_base;
          uint64_t prev_end = prev_start + ((uint64_t)wins[prev].size - 1u);
          if (ascii_ieq(wins[prev].name, raw_name))
            {
              return fail_decode(ctx, OS_CONFIG_CONFLICT,
                                 "duplicate /memory-windows name");
            }
          if (prev_start <= cur_end && cpu_u64 <= prev_end)
            {
              return fail_decode(ctx, OS_CONFIG_CONFLICT,
                                 "overlapping /memory-windows CPU address ranges");
            }
        }

      dup_name = arena_strdup(ctx, raw_name);
      if (dup_name == NULL)
        {
          return fail_decode(ctx, OS_NO_MEMORY,
                             "config_arena exhausted copying memory window name");
        }

      wins[w].name = dup_name;
      wins[w].cpu_base = (uintptr_t)cpu_u64;
      wins[w].dma_base = (uintptr_t)dma_u64;
      wins[w].size = (size_t)size_u64;
      wins[w].master_mask = master_mask;
      wins[w].access = (uint8_t)access;
      wins[w].cache_policy = (uint8_t)cache_policy;
      wins[w].cache_line_bytes = (uint16_t)cache_line;
    }

  ctx->memory_windows = wins;
  ctx->memory_window_count = win_count;
  if (out_meta != NULL)
    {
      out_meta->memory_windows = wins;
      out_meta->memory_window_count = win_count;
    }

  return OS_RESULT_OK;
}

static os_result dtb_decode_into_pools_impl(decode_ctx *ctx,
                                            const uint8_t *blob,
                                            uint32_t blob_bytes,
                                            const os_platform_boot_desc *boot_desc,
                                            os_dtb_decoded_meta *out_meta)
{
  fdt_view view;
  fdt_node_ref root;
  fdt_node_ref providers_node;
  fdt_node_ref devices_node;
  fdt_node_ref aliases_node;
  fdt_node_ref chosen_node;
  uint32_t declared_providers = 0u;
  uint32_t declared_devices = 0u;
  uint32_t cursor;
  fdt_node_ref child;
  const char *child_name = NULL;
  const char *raw_board = NULL;
  uint32_t i;

  if ((boot_desc->device_capacity > 0u && boot_desc->devices == NULL) ||
      (boot_desc->resource_capacity > 0u && boot_desc->resource_pool == NULL) ||
      (boot_desc->config_arena_bytes > 0u && boot_desc->config_arena == NULL) ||
      (boot_desc->alias_count > 0u && boot_desc->aliases == NULL) ||
      (boot_desc->driver_count > 0u && boot_desc->drivers == NULL) ||
      (boot_desc->provider_count > 0u && boot_desc->providers == NULL) ||
      (boot_desc->family_count > 0u && boot_desc->families == NULL) ||
      (boot_desc->storage_pool_count > 0u && boot_desc->storage_pools == NULL))
    {
      return fail_decode(ctx, OS_INVALID_ARGUMENT, "invalid boot_desc pool pointers");
    }

  OS_TRY(dtb_check_and_open(ctx, blob, blob_bytes,
                            boot_desc->expected_fingerprint, NULL,
                            &view, &root));

  if (boot_desc->family_count > 0u)
    {
      if ((size_t)boot_desc->family_count > SIZE_MAX / sizeof(uint32_t))
        {
          return fail_decode(ctx, OS_NO_MEMORY, "family_count overflow");
        }
      ctx->fam_dev_used = (uint32_t *)dtb_tmp_zalloc(
          (size_t)boot_desc->family_count * sizeof(uint32_t));
      if (ctx->fam_dev_used == NULL)
        {
          return fail_decode(ctx, OS_NO_MEMORY, "out of memory allocating fam_dev_used");
        }
    }

  if (boot_desc->driver_count > 0u)
    {
      if ((size_t)boot_desc->driver_count > SIZE_MAX / sizeof(uint32_t))
        {
          return fail_decode(ctx, OS_NO_MEMORY, "driver_count overflow");
        }
      ctx->drv_priv_used = (uint32_t *)dtb_tmp_zalloc(
          (size_t)boot_desc->driver_count * sizeof(uint32_t));
      if (ctx->drv_priv_used == NULL)
        {
          return fail_decode(ctx, OS_NO_MEMORY, "out of memory allocating drv_priv_used");
        }
    }

  if (boot_desc->storage_pool_count > 0u)
    {
      if ((size_t)boot_desc->storage_pool_count > SIZE_MAX / sizeof(uint32_t))
        {
          return fail_decode(ctx, OS_NO_MEMORY, "storage_pool_count overflow");
        }
      ctx->storage_used = (uint32_t *)dtb_tmp_zalloc(
          (size_t)boot_desc->storage_pool_count * sizeof(uint32_t));
      if (ctx->storage_used == NULL)
        {
          return fail_decode(ctx, OS_NO_MEMORY, "out of memory allocating storage_used");
        }
    }

  ctx->arena_base = boot_desc->config_arena;
  ctx->arena_cap = boot_desc->config_arena_bytes;

  /* Reset mutable boot_desc pools cleanly */
  if (boot_desc->devices != NULL && boot_desc->device_capacity > 0u)
    {
      memset(boot_desc->devices, 0,
             (size_t)boot_desc->device_capacity * sizeof(os_device_desc));
    }
  if (boot_desc->resource_pool != NULL && boot_desc->resource_capacity > 0u)
    {
      memset(boot_desc->resource_pool, 0,
             (size_t)boot_desc->resource_capacity * sizeof(os_resource));
    }
  if (boot_desc->config_arena != NULL && boot_desc->config_arena_bytes > 0u)
    {
      memset(boot_desc->config_arena, 0, boot_desc->config_arena_bytes);
    }
  for (i = 0u; i < boot_desc->alias_count; i++)
    {
      boot_desc->aliases[i].target = NULL;
    }

  if (fdt_read_str_prop(&root, "board", &raw_board) && raw_board[0] != '\0')
    {
      const char *copied_board = arena_strdup(ctx, raw_board);
      if (copied_board == NULL && ctx->arena_cap > 0u)
        {
          return fail_decode(ctx, OS_NO_MEMORY, "config_arena exhausted copying board name");
        }
      if (out_meta != NULL)
        {
          out_meta->board_name = copied_board;
        }
    }

  /* 0. Decode optional /memory-windows */
  OS_TRY(decode_memory_windows_node(ctx, &root, out_meta));

  /* 1. Decode /providers */
  if (!fdt_find_child(&root, "providers", &providers_node) ||
      !fdt_read_u32_prop(&providers_node, "count", &declared_providers))
    {
      return fail_decode(ctx, OS_INVALID_ARGUMENT, "missing /providers or count");
    }

  if (fdt_count_children(&providers_node) != declared_providers)
    {
      return fail_decode(ctx, OS_INVALID_ARGUMENT, "/providers count mismatch");
    }

  if (declared_providers > 0u)
    {
      if ((size_t)declared_providers > SIZE_MAX / sizeof(decoded_provider_slot))
        {
          return fail_decode(ctx, OS_NO_MEMORY, "/providers table size overflow");
        }
      ctx->providers = (decoded_provider_slot *)dtb_tmp_zalloc(
          (size_t)declared_providers * sizeof(decoded_provider_slot));
      if (ctx->providers == NULL)
        {
          return fail_decode(ctx, OS_NO_MEMORY, "out of memory allocating providers table");
        }
      ctx->provider_cap = declared_providers;
    }

  cursor = 0u;
  while (fdt_next_child(&providers_node, &cursor, &child, &child_name))
    {
      uint32_t ph = 0u;
      uint32_t kind = 0u;
      const char *sym = NULL;
      const os_provider_entry *matched_prov = NULL;
      uint32_t p;

      if (!fdt_read_u32_prop(&child, "phandle", &ph) || ph == 0u ||
          !fdt_read_str_prop(&child, "symbol", &sym) ||
          strcmp(sym, child_name) != 0 ||
          !fdt_read_u32_prop(&child, "kind", &kind))
        {
          return fail_decode(ctx, OS_INVALID_ARGUMENT, "malformed provider node");
        }

      if (phandle_exists(ctx, ph))
        {
          return fail_decode(ctx, OS_CONFIG_CONFLICT, "duplicate provider phandle");
        }

      for (p = 0u; p < boot_desc->provider_count; p++)
        {
          if (boot_desc->providers[p].symbol != NULL &&
              strcmp(boot_desc->providers[p].symbol, sym) == 0)
            {
              matched_prov = &boot_desc->providers[p];
              break;
            }
        }

      if (matched_prov == NULL || matched_prov->provider == NULL)
        {
          return fail_decode(ctx, OS_NOT_FOUND, "provider symbol not registered in firmware");
        }
      if ((uint32_t)matched_prov->provider->kind != kind)
        {
          return fail_decode(ctx, OS_TYPE_MISMATCH, "provider resource kind mismatch");
        }

      ctx->providers[ctx->provider_count].phandle = ph;
      ctx->providers[ctx->provider_count].entry = matched_prov;
      ctx->provider_count++;
    }

  /* 2. Decode /devices (Pass 1: identity, phandle, driver, priv, family & runtime slot) */
  if (!fdt_find_child(&root, "devices", &devices_node) ||
      !fdt_read_u32_prop(&devices_node, "count", &declared_devices))
    {
      return fail_decode(ctx, OS_INVALID_ARGUMENT, "missing /devices or count");
    }

  if (fdt_count_children(&devices_node) != declared_devices)
    {
      return fail_decode(ctx, OS_INVALID_ARGUMENT, "/devices child count != count property");
    }

  if (declared_devices > boot_desc->device_capacity)
    {
      return fail_decode(ctx, OS_NO_MEMORY, "DTB device count exceeds firmware device_capacity");
    }

  if (declared_devices > 0u)
    {
      if ((size_t)declared_devices > SIZE_MAX / sizeof(decoded_device_slot))
        {
          return fail_decode(ctx, OS_NO_MEMORY, "/devices table size overflow");
        }
      ctx->devices = (decoded_device_slot *)dtb_tmp_zalloc(
          (size_t)declared_devices * sizeof(decoded_device_slot));
      if (ctx->devices == NULL)
        {
          return fail_decode(ctx, OS_NO_MEMORY, "out of memory allocating devices table");
        }
      ctx->device_cap = declared_devices;
    }

  cursor = 0u;
  while (fdt_next_child(&devices_node, &cursor, &child, &child_name))
    {
      uint32_t idx = ctx->device_count;
      os_device_desc *dev = &boot_desc->devices[idx];
      uint32_t ph = 0u;
      const char *compat = NULL;
      const char *fam_str = NULL;
      const char *drv_sym = NULL;
      uint32_t init_lvl = 0u;
      os_family_kind fam_kind = OS_FAMILY_NONE;
      const os_driver_entry *matched_drv = NULL;
      uint32_t d_idx = UINT32_MAX;
      const os_family_entry *matched_fam = NULL;
      uint32_t d;

      if (!is_valid_c_ident(child_name) ||
          !fdt_read_u32_prop(&child, "phandle", &ph) || ph == 0u ||
          !fdt_read_str_prop(&child, "compatible", &compat) || compat[0] == '\0' ||
          !fdt_read_str_prop(&child, "family", &fam_str) ||
          !parse_family_name(fam_str, &fam_kind) ||
          !fdt_read_u32_prop(&child, "init-level", &init_lvl) ||
          !valid_init_level(init_lvl))
        {
          return fail_decode(ctx, OS_INVALID_ARGUMENT, "malformed device identity properties");
        }

      if (phandle_exists(ctx, ph))
        {
          return fail_decode(ctx, OS_CONFIG_CONFLICT, "duplicate device phandle");
        }

      for (d = 0u; d < boot_desc->driver_count; d++)
        {
          if (boot_desc->drivers[d].compatible != NULL &&
              strcmp(boot_desc->drivers[d].compatible, compat) == 0)
            {
              matched_drv = &boot_desc->drivers[d];
              d_idx = d;
              break;
            }
        }

      if (matched_drv == NULL || matched_drv->driver == NULL ||
          matched_drv->driver->probe == NULL)
        {
          return fail_decode(ctx, OS_NOT_FOUND, "device compatible driver not included in firmware");
        }

      if (fdt_get_prop(&child, "driver-symbol", NULL, NULL))
        {
          if (!fdt_read_str_prop(&child, "driver-symbol", &drv_sym) ||
              matched_drv->driver->name == NULL ||
              strcmp(drv_sym, matched_drv->driver->name) != 0)
            {
              return fail_decode(ctx, OS_TYPE_MISMATCH, "device driver-symbol mismatch");
            }
        }

      if (matched_drv->driver->priv_size > 0u)
        {
          size_t psize = matched_drv->driver->priv_size;
          size_t palign = matched_drv->driver->priv_align;
          uint32_t pslot;
          size_t poff;
          uintptr_t paddr;

          if (palign == 0u || (palign & (palign - 1u)) != 0u)
            {
              return fail_decode(ctx, OS_ALIGNMENT_ERROR,
                                 "driver priv_align is zero or not power of two");
            }
          if (matched_drv->priv_pool == 0u)
            {
              return fail_decode(ctx, OS_NO_MEMORY,
                                 "driver priv_pool missing for non-zero priv_size");
            }
          if (matched_drv->priv_stride < psize)
            {
              return fail_decode(ctx, OS_CONFIG_CONFLICT,
                                 "driver priv_stride smaller than priv_size");
            }
          if ((matched_drv->priv_pool % (uintptr_t)palign) != 0u ||
              (matched_drv->priv_stride % palign) != 0u)
            {
              return fail_decode(ctx, OS_ALIGNMENT_ERROR,
                                 "driver priv_pool or priv_stride misaligned");
            }
          if (ctx->drv_priv_used[d_idx] >= matched_drv->priv_pool_cap)
            {
              return fail_decode(ctx, OS_NO_MEMORY,
                                 "driver priv_pool capacity exceeded");
            }

          pslot = ctx->drv_priv_used[d_idx]++;
          if ((size_t)pslot > SIZE_MAX / (size_t)matched_drv->priv_stride)
            {
              return fail_decode(ctx, OS_NO_MEMORY,
                                 "driver priv_pool offset overflow");
            }
          poff = (size_t)pslot * (size_t)matched_drv->priv_stride;
          paddr = matched_drv->priv_pool + (uintptr_t)poff;
          memset((uint8_t *)paddr, 0, psize);
          dev->drv_priv = paddr;
        }
      else
        {
          dev->drv_priv = 0u;
        }

      if (fam_kind != OS_FAMILY_NONE)
        {
          uint32_t f_idx = UINT32_MAX;
          uint32_t f;
          for (f = 0u; f < boot_desc->family_count; f++)
            {
              if (boot_desc->families[f].family == fam_kind)
              {
                matched_fam = &boot_desc->families[f];
                f_idx = f;
                break;
              }
            }

          if (matched_fam == NULL)
            {
              return fail_decode(ctx, OS_NOT_FOUND, "device family not included in firmware");
            }

          if (matched_fam->dev_stride > 0u)
            {
              uint32_t slot;
              if (matched_fam->dev_pool == NULL ||
                  ctx->fam_dev_used[f_idx] >= matched_fam->dev_capacity)
                {
                  return fail_decode(ctx, OS_NO_MEMORY, "family dev_pool capacity exceeded");
                }
              slot = ctx->fam_dev_used[f_idx]++;
              dev->runtime = matched_fam->dev_pool + (size_t)slot * (size_t)matched_fam->dev_stride;
              memset(dev->runtime, 0, matched_fam->dev_stride);
            }
        }

      dev->name = arena_strdup(ctx, child_name);
      dev->compatible = arena_strdup(ctx, compat);
      if (dev->name == NULL || dev->compatible == NULL)
        {
          return fail_decode(ctx, OS_NO_MEMORY, "config_arena exhausted copying device strings");
        }

      dev->family = fam_kind;
      dev->init_level = (os_init_level)init_lvl;
      dev->state = OS_DEVICE_STATE_UNPROBED;
      dev->parent = NULL;
      dev->driver = matched_drv->driver;

      ctx->devices[idx].phandle = ph;
      ctx->devices[idx].node = child;
      ctx->devices[idx].drv_entry = matched_drv;
      ctx->devices[idx].fam_entry = matched_fam;
      ctx->device_count++;
    }

  /* 3. Decode /devices (Pass 2: parent hierarchy, resources, family-config, hw-config) */
  for (i = 0u; i < ctx->device_count; i++)
    {
      os_device_desc *dev = &boot_desc->devices[i];
      const fdt_node_ref *dnode = &ctx->devices[i].node;

      if (fdt_get_prop(dnode, "parent", NULL, NULL))
        {
          uint32_t parent_ph = 0u;
          const os_device_desc *parent_dev;
          if (!fdt_read_u32_prop(dnode, "parent", &parent_ph))
            {
              return fail_decode(ctx, OS_TYPE_MISMATCH, "invalid parent phandle property");
            }
          parent_dev = resolve_device_phandle(ctx, parent_ph);
          if (parent_dev == NULL)
            {
              return fail_decode(ctx, OS_NOT_FOUND, "parent phandle does not reference a device");
            }
          if (parent_dev == dev)
            {
              return fail_decode(ctx, OS_CONFIG_CONFLICT, "device cannot be its own parent");
            }
          dev->parent = parent_dev;
        }
    }

  /* Cycle and init-level ordering check across parent links */
  for (i = 0u; i < ctx->device_count; i++)
    {
      const os_device_desc *dev = &boot_desc->devices[i];
      const os_device_desc *cur = dev->parent;
      uint32_t hops = 0u;

      if (cur != NULL && cur->init_level > dev->init_level)
        {
          return fail_decode(ctx, OS_CONFIG_CONFLICT, "parent init_level exceeds child init_level");
        }

      while (cur != NULL)
        {
          if (cur == dev || hops >= ctx->device_count)
            {
              return fail_decode(ctx, OS_CONFIG_CONFLICT, "cycle detected in device parent phandles");
            }
          cur = cur->parent;
          hops++;
        }
    }

  for (i = 0u; i < ctx->device_count; i++)
    {
      os_device_desc *dev = &boot_desc->devices[i];
      const fdt_node_ref *dnode = &ctx->devices[i].node;
      const os_driver_entry *drv_entry = ctx->devices[i].drv_entry;
      const os_family_entry *fam_entry = ctx->devices[i].fam_entry;
      fdt_node_ref res_node;
      uint32_t res_count = 0u;
      uint32_t r;

      ctx->cur_dev_family = dev->family;

      if (!fdt_find_child(dnode, "resources", &res_node) ||
          !fdt_read_u32_prop(&res_node, "count", &res_count) ||
          fdt_count_children(&res_node) != res_count)
        {
          return fail_decode(ctx, OS_INVALID_ARGUMENT, "missing or invalid device resources node");
        }

      if (res_count > boot_desc->resource_capacity - ctx->res_used)
        {
          return fail_decode(ctx, OS_NO_MEMORY, "resource_pool capacity exceeded");
        }

      dev->resources = res_count > 0u ? &boot_desc->resource_pool[ctx->res_used] : NULL;
      dev->resource_count = res_count;

      for (r = 0u; r < res_count; r++)
        {
          char rkey[24];
          fdt_node_ref ritem;
          uint32_t prov_ph = 0u;
          uint32_t rkind = 0u;
          const os_provider_entry *pe;
          uint8_t *rcfg = NULL;
          os_resource *out_res = &boot_desc->resource_pool[ctx->res_used++];

          snprintf(rkey, sizeof(rkey), "item-%u", (unsigned)r);
          if (!fdt_find_child(&res_node, rkey, &ritem) ||
              !fdt_read_u32_prop(&ritem, "provider", &prov_ph) ||
              !fdt_read_u32_prop(&ritem, "kind", &rkind))
            {
              return fail_decode(ctx, OS_INVALID_ARGUMENT, "malformed resource item-i");
            }

          pe = resolve_provider_phandle(ctx, prov_ph);
          if (pe == NULL || pe->provider == NULL)
            {
              return fail_decode(ctx, OS_NOT_FOUND, "resource provider phandle not found");
            }
          if ((uint32_t)pe->provider->kind != rkind)
            {
              return fail_decode(ctx, OS_TYPE_MISMATCH, "resource kind != provider->kind");
            }

          OS_TRY(decode_optional_or_struct_node(
              ctx, &ritem, "config",
              pe->provider->config_size, pe->provider->config_align,
              pe->cfg_fields, pe->cfg_field_count, &rcfg));

          out_res->kind = pe->provider->kind;
          out_res->provider = pe->provider;
          out_res->config = rcfg;
          out_res->config_size = (uint32_t)pe->provider->config_size;
        }

      if (fam_entry != NULL)
        {
          OS_TRY(decode_optional_or_struct_node(
              ctx, dnode, "family-config",
              fam_entry->family_config_size, fam_entry->family_config_align,
              fam_entry->family_fields, fam_entry->family_field_count,
              &dev->family_config));
        }
      else
        {
          OS_TRY(decode_optional_or_struct_node(
              ctx, dnode, "family-config",
              0u, 0u, NULL, 0u, &dev->family_config));
        }

      OS_TRY(decode_optional_or_struct_node(
          ctx, dnode, "hw-config",
          drv_entry->driver->hw_config_size, drv_entry->driver->hw_config_align,
          drv_entry->hw_fields, drv_entry->hw_field_count,
          &dev->hw_config));
    }
  ctx->cur_dev_family = OS_FAMILY_NONE;

  /* 4. Decode /aliases */
  if (!fdt_find_child(&root, "aliases", &aliases_node) ||
      fdt_count_children(&aliases_node) != 0u)
    {
      return fail_decode(ctx, OS_INVALID_ARGUMENT, "missing or invalid /aliases node");
    }

  cursor = 0u;
  {
    const char *alias_prop_name = NULL;
    const uint8_t *alias_data = NULL;
    uint32_t alias_len = 0u;
    while (fdt_next_prop(&aliases_node, &cursor, &alias_prop_name, &alias_data, &alias_len))
      {
        bool found_dev = false;
        uint32_t d;
        if (!is_clean_cstring(alias_data, alias_len))
          {
            return fail_decode(ctx, OS_TYPE_MISMATCH, "non-string alias property");
          }
        for (d = 0u; d < ctx->device_count; d++)
          {
            if (strcmp(boot_desc->devices[d].name, (const char *)alias_data) == 0)
              {
                found_dev = true;
                break;
              }
          }
        if (!found_dev)
          {
            return fail_decode(ctx, OS_NOT_FOUND, "DTB alias points to unknown device");
          }
      }
  }

  for (i = 0u; i < boot_desc->alias_count; i++)
    {
      os_alias_entry *ae = &boot_desc->aliases[i];
      const char *target_name = NULL;

      if (ae->alias == NULL || ae->alias[0] == '\0')
        {
          return fail_decode(ctx, OS_INVALID_ARGUMENT, "empty alias name in boot_desc");
        }

      if (fdt_get_prop(&aliases_node, ae->alias, NULL, NULL))
        {
          const os_device_desc *matched_target = NULL;
          uint32_t d;
          if (!fdt_read_str_prop(&aliases_node, ae->alias, &target_name))
            {
              return fail_decode(ctx, OS_TYPE_MISMATCH, "invalid alias string");
            }
          for (d = 0u; d < ctx->device_count; d++)
            {
              if (strcmp(boot_desc->devices[d].name, target_name) == 0)
                {
                  matched_target = &boot_desc->devices[d];
                  break;
                }
            }
          if (matched_target == NULL)
            {
              return fail_decode(ctx, OS_NOT_FOUND, "alias target device missing");
            }
          if (matched_target->family != ae->family)
            {
              return fail_decode(ctx, OS_TYPE_MISMATCH, "alias target family mismatch");
            }
          ae->target = matched_target;
        }
      else if (!ae->optional)
        {
          return fail_decode(ctx, OS_NOT_FOUND, "required firmware alias missing in DTB");
        }
      else
        {
          ae->target = NULL;
        }
    }

  /* 5. Decode /chosen */
  if (!fdt_find_child(&root, "chosen", &chosen_node) ||
      fdt_count_children(&chosen_node) != 0u)
    {
      return fail_decode(ctx, OS_INVALID_ARGUMENT, "missing or invalid /chosen node");
    }

  if (fdt_get_prop(&chosen_node, "console", NULL, NULL))
    {
      const char *console_name = NULL;
      const os_device_desc *console_dev = NULL;
      uint32_t d;

      if (!fdt_read_str_prop(&chosen_node, "console", &console_name))
        {
          return fail_decode(ctx, OS_TYPE_MISMATCH, "invalid chosen.console string");
        }
      for (d = 0u; d < ctx->device_count; d++)
        {
          if (strcmp(boot_desc->devices[d].name, console_name) == 0)
            {
              console_dev = &boot_desc->devices[d];
              if (fdt_get_prop(&chosen_node, "console-phandle", NULL, NULL))
                {
                  uint32_t cph = 0u;
                  if (!fdt_read_u32_prop(&chosen_node, "console-phandle", &cph) ||
                      cph != ctx->devices[d].phandle)
                    {
                      return fail_decode(ctx, OS_CONFIG_CONFLICT,
                                         "chosen.console-phandle mismatch");
                    }
                }
              break;
            }
        }
      if (console_dev == NULL)
        {
          return fail_decode(ctx, OS_NOT_FOUND, "chosen.console target device missing");
        }
      if (console_dev->family != OS_FAMILY_UART)
        {
          return fail_decode(ctx, OS_TYPE_MISMATCH,
                             "chosen.console target device is not a UART");
        }
      if (out_meta != NULL)
        {
          out_meta->chosen_console = console_dev;
        }
    }
  else if (fdt_get_prop(&chosen_node, "console-phandle", NULL, NULL))
    {
      return fail_decode(ctx, OS_CONFIG_CONFLICT,
                         "chosen.console-phandle present without chosen.console");
    }

  if (out_meta != NULL)
    {
      out_meta->device_count = ctx->device_count;
    }

  return OS_RESULT_OK;
}

os_result os_dtb_decode_into_pools(const uint8_t *blob,
                                   uint32_t blob_bytes,
                                   const os_platform_boot_desc *boot_desc,
                                   os_dtb_decoded_meta *out_meta,
                                   char *err_buf,
                                   size_t err_cap)
{
  decode_ctx *ctx;
  os_result res;

  if (err_buf != NULL && err_cap > 0u)
    {
      err_buf[0] = '\0';
    }

  if (out_meta != NULL)
    {
      memset(out_meta, 0, sizeof(*out_meta));
    }

  if (blob == NULL || boot_desc == NULL)
    {
      if (err_buf != NULL && err_cap > 0u)
        {
          snprintf(err_buf, err_cap, "NULL blob or boot_desc");
        }
      return os_plat_res(OS_INVALID_ARGUMENT);
    }

  ctx = (decode_ctx *)dtb_tmp_zalloc(sizeof(decode_ctx));
  if (ctx == NULL)
    {
      if (err_buf != NULL && err_cap > 0u)
        {
          snprintf(err_buf, err_cap, "out of memory allocating decode_ctx");
        }
      return os_plat_res(OS_NO_MEMORY);
    }

  ctx->boot_desc = boot_desc;
  ctx->err_buf = err_buf;
  ctx->err_cap = err_cap;

  res = dtb_decode_into_pools_impl(ctx, blob, blob_bytes, boot_desc, out_meta);

  dtb_tmp_free(ctx->devices);
  dtb_tmp_free(ctx->providers);
  dtb_tmp_free(ctx->storage_used);
  dtb_tmp_free(ctx->drv_priv_used);
  dtb_tmp_free(ctx->fam_dev_used);
  dtb_tmp_free(ctx);

  return res;
}
