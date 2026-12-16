#include <nuttx/config.h>
#include "dtb_decode.h"

#ifdef CONFIG_OS_DMA
#  include <drivers/typed/platform/dma_internal.h>
#endif
#include <drivers/typed/platform/platform_internal.h>

#include <stdio.h>
#include <string.h>

#define FDT_BEGIN_NODE             UINT32_C(1)
#define FDT_END_NODE               UINT32_C(2)
#define FDT_PROP                   UINT32_C(3)
#define FDT_NOP                    UINT32_C(4)
#define FDT_END                    UINT32_C(9)

#define OS_FDT_MAX_DEPTH           16u
#define OS_FDT_MAX_NODES           4096u
#define OS_FDT_MAX_PROPS_PER_NODE  128u
#define OS_DTB_MAX_SCHEMA_DEPTH    8u
#define OVERLAY_ARENA_CHUNK_MIN    UINT32_C(1024)
#define ARRAY_COUNT(a)             (sizeof(a) / sizeof((a)[0]))

typedef struct fdt_view
{
  const uint8_t *fdt;
  uint32_t       fdt_size;
  const uint8_t *struct_blk;
  uint32_t       struct_size;
  const uint8_t *strings_blk;
  uint32_t       strings_size;
} fdt_view;

typedef struct fdt_node_ref
{
  const fdt_view *view;
  uint32_t        body_pos; /* offset immediately after padded node name */
} fdt_node_ref;

typedef struct fdt_tok_info
{
  uint32_t       token;
  const char    *name;
  const uint8_t *data;
  uint32_t       len;
  uint32_t       body_pos;
} fdt_tok_info;

typedef struct fdt_walk_state
{
  uint32_t stack_body[OS_FDT_MAX_DEPTH];
  uint8_t  prop_counts[OS_FDT_MAX_DEPTH];
  uint32_t depth;
  uint32_t total_nodes;
  uint32_t root_body;
  bool     seen_root;
} fdt_walk_state;

typedef struct decoded_provider_slot
{
  uint32_t                 phandle;
  const os_provider_entry *entry;
} decoded_provider_slot;

typedef struct decoded_base_dev_slot
{
  uint32_t              phandle;
  const os_device_desc *dev;
} decoded_base_dev_slot;

typedef struct decoded_device_slot
{
  uint32_t               phandle;
  fdt_node_ref           node;
  const os_driver_entry *drv_entry;
  const os_family_entry *fam_entry;
} decoded_device_slot;

typedef struct decode_ctx
{
  bool                         is_overlay;
  const os_platform_boot_desc *boot_desc;
  const os_dtb_decoded_meta   *base_meta;
  os_overlay_bundle           *overlay;
  os_device_desc              *dst_devices;
  uint32_t                     dst_device_cap;
  os_resource                 *dst_resources;
  uint32_t                     dst_resource_cap;
  const os_memory_window      *memory_windows;
  uint32_t                     memory_window_count;
  uint8_t                     *arena_base;
  uint32_t                     arena_cap;
  uint32_t                     arena_used;
  uint32_t                     res_used;
  uint32_t                    *fam_dev_used;
  uint32_t                    *drv_priv_used;
  uint32_t                    *storage_used;
  decoded_provider_slot       *providers;
  uint32_t                     provider_count;
  decoded_base_dev_slot       *base_devs;
  uint32_t                     base_dev_count;
  decoded_device_slot         *devices;
  uint32_t                     device_count;
  uint32_t                     cur_dev_idx;
  os_family_kind               cur_dev_family;
  char                        *err_buf;
  size_t                       err_cap;
} decode_ctx;

typedef struct scalar_array_spec
{
  os_dtb_field_kind array_kind;
  os_dtb_field_kind scalar_kind;
  uint16_t          elem_size;
  uint8_t           elem_align;
  uint8_t           cell_bytes;
} scalar_array_spec;

static const scalar_array_spec k_scalar_array_specs[] =
{
  { OS_DTB_FIELD_ARRAY_U8,      OS_DTB_FIELD_U8,      1u,                          1u,                  4u },
  { OS_DTB_FIELD_ARRAY_I8,      OS_DTB_FIELD_I8,      1u,                          1u,                  4u },
  { OS_DTB_FIELD_ARRAY_U16,     OS_DTB_FIELD_U16,     2u,                          _Alignof(uint16_t),  4u },
  { OS_DTB_FIELD_ARRAY_I16,     OS_DTB_FIELD_I16,     2u,                          _Alignof(int16_t),   4u },
  { OS_DTB_FIELD_ARRAY_U32,     OS_DTB_FIELD_U32,     4u,                          _Alignof(uint32_t),  4u },
  { OS_DTB_FIELD_ARRAY_I32,     OS_DTB_FIELD_I32,     4u,                          _Alignof(int32_t),   4u },
  { OS_DTB_FIELD_ARRAY_U64,     OS_DTB_FIELD_U64,     8u,                          _Alignof(uint64_t),  8u },
  { OS_DTB_FIELD_ARRAY_I64,     OS_DTB_FIELD_I64,     8u,                          _Alignof(int64_t),   8u },
  { OS_DTB_FIELD_ARRAY_BOOL,    OS_DTB_FIELD_BOOL,    (uint16_t)sizeof(bool),      _Alignof(bool),      4u },
  { OS_DTB_FIELD_ARRAY_SIZE,    OS_DTB_FIELD_SIZE,    (uint16_t)sizeof(size_t),    _Alignof(size_t),    8u },
  { OS_DTB_FIELD_ARRAY_UINTPTR, OS_DTB_FIELD_UINTPTR, (uint16_t)sizeof(uintptr_t), _Alignof(uintptr_t), 8u }
};

static uint32_t read_be32(const uint8_t *p)
{
  return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) |
         ((uint32_t)p[2] << 8)  | (uint32_t)p[3];
}

static uint64_t read_be64(const uint8_t *p)
{
  return ((uint64_t)read_be32(p) << 32) | (uint64_t)read_be32(p + 4u);
}

static uint32_t crc32_fdt_slot(const uint8_t *blob, uint32_t total_size, uint32_t crc_offset)
{
  static const uint8_t zeros[4] = { 0u, 0u, 0u, 0u };
  uint32_t crc = UINT32_C(0xFFFFFFFF);
  uint32_t tail_len = total_size - crc_offset - 4u;

  crc = os_typed_crc32_ieee_update(crc, blob, (size_t)crc_offset);
  crc = os_typed_crc32_ieee_update(crc, zeros, 4u);
  if (tail_len > 0u)
    {
      crc = os_typed_crc32_ieee_update(crc, blob + crc_offset + 4u, (size_t)tail_len);
    }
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
          if (i + 1u >= len || b0 < 0xC2u || (s[i + 1u] & 0xC0u) != 0x80u) return false;
          i += 2u;
        }
      else if ((b0 & 0xF0u) == 0xE0u)
        {
          if (i + 2u >= len || (s[i + 1u] & 0xC0u) != 0x80u || (s[i + 2u] & 0xC0u) != 0x80u ||
              (b0 == 0xE0u && s[i + 1u] < 0xA0u) || (b0 == 0xEDu && s[i + 1u] >= 0xA0u))
            {
              return false;
            }
          i += 3u;
        }
      else if ((b0 & 0xF8u) == 0xF0u)
        {
          if (i + 3u >= len || b0 > 0xF4u ||
              (s[i + 1u] & 0xC0u) != 0x80u || (s[i + 2u] & 0xC0u) != 0x80u ||
              (s[i + 3u] & 0xC0u) != 0x80u ||
              (b0 == 0xF0u && s[i + 1u] < 0x90u) || (b0 == 0xF4u && s[i + 1u] > 0x8Fu))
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

  if (data == NULL || len == 0u || data[len - 1u] != 0u) return false;
  for (i = 0u; i + 1u < len; i++)
    {
      if (data[i] == 0u ||
          (data[i] < 0x20u && data[i] != '\t' && data[i] != '\n' && data[i] != '\r'))
        {
          return false;
        }
    }
  return valid_utf8(data, len - 1u);
}

static bool is_valid_c_ident(const char *s)
{
  size_t i;

  if (s == NULL || s[0] == '\0') return false;
  if (!((s[0] >= 'a' && s[0] <= 'z') || (s[0] >= 'A' && s[0] <= 'Z') || s[0] == '_'))
    {
      return false;
    }
  for (i = 1u; s[i] != '\0'; i++)
    {
      char c = s[i];
      if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
            (c >= '0' && c <= '9') || c == '_'))
        {
          return false;
        }
    }
  return true;
}

static bool ranges_overlap(uint64_t a0, uint64_t a1, uint64_t b0, uint64_t b1)
{
  return a0 < b1 && b0 < a1;
}

static bool is_pow2_size(size_t v)
{
  return v != 0u && (v & (v - 1u)) == 0u;
}

static os_result check_pool_span(decode_ctx *ctx, const void *base,
                                 uint32_t count, size_t elem_size, const char *msg)
{
  if (count == 0u) return OS_RESULT_OK;
  if ((size_t)count > SIZE_MAX / elem_size ||
      (uintptr_t)base > UINTPTR_MAX - (uintptr_t)((size_t)count * elem_size))
    {
      return fail_decode(ctx, OS_NO_MEMORY, msg);
    }
  return OS_RESULT_OK;
}

static os_result dtb_alloc_array(decode_ctx *ctx, uint32_t count, size_t elem_size,
                                 void **out_ptr, const char *err_msg)
{
  void *ptr;

  *out_ptr = NULL;
  if (count == 0u) return OS_RESULT_OK;
  if (elem_size == 0u || (size_t)count > SIZE_MAX / elem_size)
    {
      return fail_decode(ctx, OS_NO_MEMORY, err_msg);
    }
  ptr = os_typed_zalloc((size_t)count * elem_size);
  if (ptr == NULL) return fail_decode(ctx, OS_NO_MEMORY, err_msg);
  *out_ptr = ptr;
  return OS_RESULT_OK;
}

/* Unified bounded FDT token stepper & tree navigation */

static bool fdt_step_token(const fdt_view *v, uint32_t *io_pos,
                           uint32_t limit, fdt_tok_info *out)
{
  uint32_t pos = *io_pos;

  while (pos <= limit && (limit - pos) >= 4u)
    {
      uint32_t tok = read_be32(v->struct_blk + pos);
      pos += 4u;
      if (tok == FDT_NOP) continue;

      out->token = tok;
      out->name = NULL;
      out->data = NULL;
      out->len = 0u;
      out->body_pos = 0u;

      if (tok == FDT_BEGIN_NODE)
        {
          const char *nm = (const char *)(v->struct_blk + pos);
          uint64_t padded;
          while (pos < limit && v->struct_blk[pos] != 0u) pos++;
          if (pos >= limit) return false;
          padded = ((uint64_t)pos + 4ULL) & ~3ULL;
          if (padded > (uint64_t)limit) return false;
          out->name = nm;
          out->body_pos = (uint32_t)padded;
          *io_pos = (uint32_t)padded;
          return true;
        }

      if (tok == FDT_PROP)
        {
          uint32_t plen;
          uint32_t noff;
          uint64_t end_u64;
          uint64_t padded;
          if ((limit - pos) < 8u) return false;
          plen = read_be32(v->struct_blk + pos);
          noff = read_be32(v->struct_blk + pos + 4u);
          pos += 8u;
          end_u64 = (uint64_t)pos + (uint64_t)plen;
          padded = (end_u64 + 3ULL) & ~3ULL;
          if (end_u64 > (uint64_t)limit || padded > (uint64_t)limit ||
              noff >= v->strings_size)
            {
              return false;
            }
          out->name = (const char *)(v->strings_blk + noff);
          out->data = v->struct_blk + pos;
          out->len = plen;
          *io_pos = (uint32_t)padded;
          return true;
        }

      *io_pos = pos;
      return true;
    }

  *io_pos = pos;
  return false;
}

static uint32_t fdt_skip_node_body(const fdt_view *v, uint32_t body_pos)
{
  uint32_t pos = body_pos;
  uint32_t rel_depth = 0u;
  fdt_tok_info tok;

  while (fdt_step_token(v, &pos, v->struct_size, &tok))
    {
      if (tok.token == FDT_BEGIN_NODE) rel_depth++;
      else if (tok.token == FDT_END_NODE)
        {
          if (rel_depth == 0u) return pos;
          rel_depth--;
        }
    }
  return pos;
}

static bool fdt_has_entry_before(const fdt_view *v, uint32_t body_pos,
                                 uint32_t limit_pos, uint32_t want_tok,
                                 const char *name)
{
  uint32_t pos = body_pos;
  uint32_t rel_depth = 0u;
  fdt_tok_info tok;

  while (fdt_step_token(v, &pos, limit_pos, &tok))
    {
      if (tok.token == FDT_BEGIN_NODE)
        {
          if (rel_depth == 0u && want_tok == FDT_BEGIN_NODE &&
              strcmp(tok.name, name) == 0)
            {
              return true;
            }
          rel_depth++;
        }
      else if (tok.token == FDT_END_NODE)
        {
          if (rel_depth == 0u) break;
          rel_depth--;
        }
      else if (tok.token == FDT_PROP && rel_depth == 0u &&
               want_tok == FDT_PROP && strcmp(tok.name, name) == 0)
        {
          return true;
        }
    }
  return false;
}

static bool fdt_next_child(const fdt_node_ref *parent, uint32_t *io_cursor,
                           fdt_node_ref *out_child, const char **out_name)
{
  const fdt_view *v = parent->view;
  uint32_t pos = *io_cursor == 0u ? parent->body_pos : *io_cursor;
  fdt_tok_info tok;

  while (fdt_step_token(v, &pos, v->struct_size, &tok))
    {
      if (tok.token == FDT_BEGIN_NODE)
        {
          if (out_child != NULL)
            {
              out_child->view = v;
              out_child->body_pos = tok.body_pos;
            }
          if (out_name != NULL) *out_name = tok.name;
          *io_cursor = fdt_skip_node_body(v, tok.body_pos);
          return true;
        }
      if (tok.token == FDT_END_NODE) break;
    }

  *io_cursor = pos;
  return false;
}

static bool fdt_next_prop(const fdt_node_ref *node, uint32_t *io_cursor,
                          const char **out_name, const uint8_t **out_data,
                          uint32_t *out_len)
{
  const fdt_view *v = node->view;
  uint32_t pos = *io_cursor == 0u ? node->body_pos : *io_cursor;
  fdt_tok_info tok;

  while (fdt_step_token(v, &pos, v->struct_size, &tok))
    {
      if (tok.token == FDT_BEGIN_NODE)
        {
          pos = fdt_skip_node_body(v, tok.body_pos);
        }
      else if (tok.token == FDT_END_NODE)
        {
          break;
        }
      else if (tok.token == FDT_PROP)
        {
          if (out_name != NULL) *out_name = tok.name;
          if (out_data != NULL) *out_data = tok.data;
          if (out_len != NULL) *out_len = tok.len;
          *io_cursor = pos;
          return true;
        }
    }

  *io_cursor = pos;
  return false;
}

static bool fdt_get_prop(const fdt_node_ref *node, const char *name,
                         const uint8_t **out_data, uint32_t *out_len)
{
  uint32_t cursor = 0u;
  const char *pname = NULL;
  const uint8_t *pdata = NULL;
  uint32_t plen = 0u;

  while (fdt_next_prop(node, &cursor, &pname, &pdata, &plen))
    {
      if (strcmp(pname, name) == 0)
        {
          if (out_data != NULL) *out_data = pdata;
          if (out_len != NULL) *out_len = plen;
          return true;
        }
    }
  return false;
}

static bool fdt_find_child(const fdt_node_ref *parent, const char *child_name,
                           fdt_node_ref *out_child)
{
  uint32_t cursor = 0u;
  fdt_node_ref child;
  const char *cname = NULL;

  while (fdt_next_child(parent, &cursor, &child, &cname))
    {
      if (strcmp(cname, child_name) == 0)
        {
          if (out_child != NULL) *out_child = child;
          return true;
        }
    }
  return false;
}

static bool fdt_find_indexed_child(const fdt_node_ref *parent, uint32_t idx,
                                   fdt_node_ref *out_child)
{
  char key[24];
  snprintf(key, sizeof(key), "item-%u", (unsigned int)idx);
  return fdt_find_child(parent, key, out_child);
}

static uint32_t fdt_count_children(const fdt_node_ref *parent)
{
  uint32_t cursor = 0u;
  uint32_t count = 0u;
  while (fdt_next_child(parent, &cursor, NULL, NULL)) count++;
  return count;
}

typedef enum fdt_opt_status
{
  FDT_OPT_ABSENT = 0,
  FDT_OPT_OK,
  FDT_OPT_INVALID
} fdt_opt_status;

static fdt_opt_status fdt_read_opt_u32_prop(const fdt_node_ref *node,
                                            const char *name,
                                            uint32_t *out_val)
{
  const uint8_t *data = NULL;
  uint32_t len = 0u;

  if (!fdt_get_prop(node, name, &data, &len)) return FDT_OPT_ABSENT;
  if (len != 4u) return FDT_OPT_INVALID;
  *out_val = read_be32(data);
  return FDT_OPT_OK;
}

static fdt_opt_status fdt_read_opt_str_prop(const fdt_node_ref *node,
                                            const char *name,
                                            const char **out_str)
{
  const uint8_t *data = NULL;
  uint32_t len = 0u;

  if (!fdt_get_prop(node, name, &data, &len)) return FDT_OPT_ABSENT;
  if (!is_clean_cstring(data, len)) return FDT_OPT_INVALID;
  *out_str = (const char *)data;
  return FDT_OPT_OK;
}

static bool fdt_read_u32_prop(const fdt_node_ref *node, const char *name, uint32_t *out_val)
{
  return fdt_read_opt_u32_prop(node, name, out_val) == FDT_OPT_OK;
}

static bool fdt_read_u64_prop(const fdt_node_ref *node, const char *name, uint64_t *out_val)
{
  const uint8_t *data = NULL;
  uint32_t len = 0u;
  if (!fdt_get_prop(node, name, &data, &len) || len != 8u) return false;
  *out_val = read_be64(data);
  return true;
}

static bool fdt_read_str_prop(const fdt_node_ref *node, const char *name, const char **out_str)
{
  const uint8_t *data = NULL;
  uint32_t len = 0u;
  if (!fdt_get_prop(node, name, &data, &len) || !is_clean_cstring(data, len)) return false;
  *out_str = (const char *)data;
  return true;
}

static os_result check_allowed_names(decode_ctx *ctx, const fdt_node_ref *node,
                                     bool children, const char *const *allowed,
                                     size_t count, const char *err_msg)
{
  uint32_t cursor = 0u;
  const char *name = NULL;

  while (children ? fdt_next_child(node, &cursor, NULL, &name)
                  : fdt_next_prop(node, &cursor, &name, NULL, NULL))
    {
      size_t i;
      bool ok = false;
      for (i = 0u; i < count; i++)
        {
          if (strcmp(name, allowed[i]) == 0)
            {
              ok = true;
              break;
            }
        }
      if (!ok) return fail_decode(ctx, OS_TYPE_MISMATCH, err_msg);
    }
  return OS_RESULT_OK;
}

static os_result fdt_read_counted_children(decode_ctx *ctx, const fdt_node_ref *node,
                                           uint32_t *out_count, uint16_t count_err_code,
                                           const char *prop_err, const char *count_err)
{
  static const char *const k_count_only[] = { "count" };
  uint32_t count = 0u;

  OS_TRY(check_allowed_names(ctx, node, false, k_count_only, 1u, prop_err));
  if (!fdt_read_u32_prop(node, "count", &count) || fdt_count_children(node) != count)
    {
      return fail_decode(ctx, count_err_code, count_err);
    }
  *out_count = count;
  return OS_RESULT_OK;
}

/* Strict untrusted FDT structural validation & single-pass CRC32 verification */

static os_result fdt_validate_header(decode_ctx *ctx, const uint8_t *fdt,
                                     uint32_t fdt_size, fdt_view *out_view)
{
  uint32_t off_struct;
  uint32_t off_strings;
  uint32_t off_rsvmap;
  uint32_t version;
  uint32_t last_comp;
  uint32_t size_strings;
  uint32_t size_struct;
  uint64_t rsv_pos;
  bool rsv_ok = false;

  if (fdt_size < 40u || (uintptr_t)fdt > UINTPTR_MAX - (uintptr_t)(fdt_size - 1u))
    {
      return fail_decode(ctx, OS_INVALID_ARGUMENT, "fdt: hdr");
    }
  if (read_be32(fdt + 0x00u) != OS_DTB_FDT_MAGIC || read_be32(fdt + 0x04u) != fdt_size)
    {
      return fail_decode(ctx, OS_INVALID_ARGUMENT, "fdt: hdr");
    }

  off_struct   = read_be32(fdt + 0x08u);
  off_strings  = read_be32(fdt + 0x0Cu);
  off_rsvmap   = read_be32(fdt + 0x10u);
  version      = read_be32(fdt + 0x14u);
  last_comp    = read_be32(fdt + 0x18u);
  size_strings = read_be32(fdt + 0x20u);
  size_struct  = read_be32(fdt + 0x24u);

  if (version < 17u || last_comp < 16u || last_comp > 17u || version < last_comp)
    {
      return fail_decode(ctx, OS_UNSUPPORTED, "fdt: ver");
    }
  if (off_struct < 40u || (off_struct & 3u) != 0u || (size_struct & 3u) != 0u ||
      (uint64_t)off_struct + (uint64_t)size_struct > (uint64_t)fdt_size ||
      off_strings < 40u ||
      (uint64_t)off_strings + (uint64_t)size_strings > (uint64_t)fdt_size ||
      off_rsvmap < 40u || off_rsvmap >= fdt_size || (off_rsvmap & 7u) != 0u)
    {
      return fail_decode(ctx, OS_INVALID_ARGUMENT, "fdt: bounds");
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
  if (!rsv_ok) return fail_decode(ctx, OS_INVALID_ARGUMENT, "fdt: rsvmap");

  if (ranges_overlap(off_rsvmap, rsv_pos, off_struct, (uint64_t)off_struct + size_struct) ||
      ranges_overlap(off_rsvmap, rsv_pos, off_strings, (uint64_t)off_strings + size_strings) ||
      ranges_overlap(off_struct, (uint64_t)off_struct + size_struct,
                     off_strings, (uint64_t)off_strings + size_strings))
    {
      return fail_decode(ctx, OS_INVALID_ARGUMENT, "fdt: overlap");
    }

  out_view->fdt = fdt;
  out_view->fdt_size = fdt_size;
  out_view->struct_blk = fdt + off_struct;
  out_view->struct_size = size_struct;
  out_view->strings_blk = fdt + off_strings;
  out_view->strings_size = size_strings;
  return OS_RESULT_OK;
}

static os_result fdt_validate_begin_node(decode_ctx *ctx, const fdt_view *v,
                                         const fdt_tok_info *tok,
                                         uint32_t tok_pos,
                                         fdt_walk_state *st)
{
  const char *raw_name = tok->name;
  uint32_t nlen = (uint32_t)strlen(raw_name);

  if (!valid_utf8((const uint8_t *)raw_name, nlen))
    {
      return fail_decode(ctx, OS_INVALID_ARGUMENT, "fdt: utf8");
    }
  if (++st->total_nodes > OS_FDT_MAX_NODES)
    {
      return fail_decode(ctx, OS_NO_MEMORY, "fdt: nodes");
    }

  if (st->depth == 0u)
    {
      if (st->seen_root || nlen != 0u)
        {
          return fail_decode(ctx, OS_INVALID_ARGUMENT, "fdt: root");
        }
      st->seen_root = true;
      st->root_body = tok->body_pos;
    }
  else
    {
      if (nlen == 0u || st->depth >= OS_FDT_MAX_DEPTH || memchr(raw_name, '/', nlen) != NULL)
        {
          return fail_decode(ctx, OS_INVALID_ARGUMENT, "fdt: node");
        }
      if (fdt_has_entry_before(v, st->stack_body[st->depth - 1u], tok_pos,
                               FDT_BEGIN_NODE, raw_name))
        {
          return fail_decode(ctx, OS_CONFIG_CONFLICT, "fdt: dup node");
        }
    }

  st->stack_body[st->depth] = tok->body_pos;
  st->prop_counts[st->depth] = 0u;
  st->depth++;
  return OS_RESULT_OK;
}

static os_result fdt_validate_prop(decode_ctx *ctx, const fdt_view *v,
                                   const fdt_tok_info *tok,
                                   uint32_t tok_pos,
                                   fdt_walk_state *st)
{
  uint32_t nameoff;
  uint32_t s_end;

  if (st->depth == 0u)
    {
      return fail_decode(ctx, OS_INVALID_ARGUMENT, "fdt: prop");
    }

  nameoff = (uint32_t)((const uint8_t *)tok->name - v->strings_blk);
  s_end = nameoff;
  while (s_end < v->strings_size && v->strings_blk[s_end] != 0u) s_end++;
  if (s_end >= v->strings_size || s_end == nameoff ||
      !valid_utf8(v->strings_blk + nameoff, s_end - nameoff))
    {
      return fail_decode(ctx, OS_INVALID_ARGUMENT, "fdt: prop");
    }

  if (st->prop_counts[st->depth - 1u] >= OS_FDT_MAX_PROPS_PER_NODE)
    {
      return fail_decode(ctx, OS_NO_MEMORY, "fdt: props");
    }
  st->prop_counts[st->depth - 1u]++;

  if (fdt_has_entry_before(v, st->stack_body[st->depth - 1u], tok_pos,
                           FDT_PROP, tok->name))
    {
      return fail_decode(ctx, OS_CONFIG_CONFLICT, "fdt: dup prop");
    }
  return OS_RESULT_OK;
}

static os_result fdt_validate_and_open(decode_ctx *ctx, const uint8_t *fdt,
                                       uint32_t fdt_size, fdt_view *out_view,
                                       fdt_node_ref *out_root)
{
  fdt_walk_state st;
  uint32_t pos = 0u;
  bool ended = false;

  memset(&st, 0, sizeof(st));
  OS_TRY(fdt_validate_header(ctx, fdt, fdt_size, out_view));

  while (pos < out_view->struct_size)
    {
      uint32_t tok_pos = pos;
      fdt_tok_info tok;

      if (!fdt_step_token(out_view, &pos, out_view->struct_size, &tok))
        {
          if (pos == out_view->struct_size)
            {
              break;
            }
          return fail_decode(ctx, OS_INVALID_ARGUMENT, "fdt: token");
        }

      if (tok.token == FDT_BEGIN_NODE)
        {
          OS_TRY(fdt_validate_begin_node(ctx, out_view, &tok, tok_pos, &st));
        }
      else if (tok.token == FDT_END_NODE)
        {
          if (st.depth == 0u) return fail_decode(ctx, OS_INVALID_ARGUMENT, "fdt: end");
          st.depth--;
        }
      else if (tok.token == FDT_PROP)
        {
          OS_TRY(fdt_validate_prop(ctx, out_view, &tok, tok_pos, &st));
        }
      else if (tok.token == FDT_END)
        {
          if (st.depth != 0u || pos != out_view->struct_size)
            {
              return fail_decode(ctx, OS_INVALID_ARGUMENT, "fdt: end");
            }
          ended = true;
          break;
        }
      else
        {
          return fail_decode(ctx, OS_INVALID_ARGUMENT, "fdt: token");
        }
    }

  if (!ended || !st.seen_root)
    {
      return fail_decode(ctx, OS_INVALID_ARGUMENT, "fdt: root");
    }

  out_root->view = out_view;
  out_root->body_pos = st.root_body;
  return OS_RESULT_OK;
}

static os_result dtb_check_and_open(decode_ctx *ctx, const uint8_t *blob, uint32_t max_bytes,
                                    const uint8_t expected_fp[OS_DTB_FINGERPRINT_BYTES],
                                    bool overlay_mode,
                                    uint32_t *out_boot_flags, fdt_view *out_view,
                                    fdt_node_ref *out_root)
{
  const uint8_t *crc_data = NULL;
  const uint8_t *fp_data = NULL;
  uint32_t crc_len = 0u;
  uint32_t fp_len = 0u;
  uint32_t fmt_ver = 0u;
  uint32_t total_size;

  if (out_boot_flags != NULL) *out_boot_flags = OS_BOOT_FLAG_FALLBACK_DTB;

  if (blob == NULL || (!overlay_mode && expected_fp == NULL) || max_bytes < 40u ||
      (uintptr_t)blob > UINTPTR_MAX - 39u)
    {
      return fail_decode(ctx, OS_CONFIG_CONFLICT, "fdt: hdr");
    }
  if (read_be32(blob + 0x00u) != OS_DTB_FDT_MAGIC)
    {
      return fail_decode(ctx, OS_CONFIG_CONFLICT, "fdt: magic");
    }

  total_size = read_be32(blob + 0x04u);
  if (total_size < 40u || total_size > max_bytes ||
      (uintptr_t)blob > UINTPTR_MAX - (uintptr_t)(total_size - 1u))
    {
      return fail_decode(ctx, OS_CONFIG_CONFLICT, "fdt: size");
    }

  OS_TRY(fdt_validate_and_open(ctx, blob, total_size, out_view, out_root));

  if (!fdt_get_prop(out_root, "crc32", &crc_data, &crc_len) || crc_len != 4u ||
      crc_data == NULL || (uintptr_t)crc_data < (uintptr_t)blob ||
      (size_t)((uintptr_t)crc_data - (uintptr_t)blob) > (size_t)(total_size - 4u))
    {
      return fail_decode(ctx, OS_CONFIG_CONFLICT, "dtb: crc prop");
    }

  if (crc32_fdt_slot(blob, total_size, (uint32_t)((uintptr_t)crc_data - (uintptr_t)blob)) !=
      read_be32(crc_data))
    {
      return fail_decode(ctx, OS_CONFIG_CONFLICT, "dtb: crc");
    }

  if (!fdt_read_u32_prop(out_root, "format-version", &fmt_ver) ||
      fmt_ver != OS_DTB_FORMAT_VERSION)
    {
      return fail_decode(ctx, OS_CONFIG_CONFLICT, "dtb: ver");
    }

  if (overlay_mode)
    {
      uint32_t is_ov = 0u;
      if (!fdt_read_u32_prop(out_root, "is-overlay", &is_ov) || is_ov != 1u)
        {
          return fail_decode(ctx, OS_TYPE_MISMATCH, "overlay: is-overlay");
        }
      if (fdt_get_prop(out_root, "firmware-fingerprint", NULL, NULL) ||
          fdt_get_prop(out_root, "is-derived", NULL, NULL) ||
          fdt_find_child(out_root, "memory-windows", NULL) ||
          fdt_find_child(out_root, "chosen", NULL))
        {
          return fail_decode(ctx, OS_TYPE_MISMATCH, "overlay: forbidden root");
        }
      if (out_boot_flags != NULL) *out_boot_flags = OS_BOOT_FLAG_NONE;
      return OS_RESULT_OK;
    }

  if (fdt_get_prop(out_root, "is-overlay", NULL, NULL))
    {
      return fail_decode(ctx, OS_TYPE_MISMATCH, "dtb: is-overlay rejected");
    }

  if (!fdt_get_prop(out_root, "firmware-fingerprint", &fp_data, &fp_len) ||
      fp_len != OS_DTB_FINGERPRINT_BYTES || fp_data == NULL)
    {
      return fail_decode(ctx, OS_CONFIG_CONFLICT, "dtb: fp prop");
    }

  if (memcmp(fp_data, expected_fp, OS_DTB_FINGERPRINT_BYTES) != 0)
    {
      const uint32_t mflags = OS_BOOT_FLAG_FALLBACK_DTB | OS_BOOT_FLAG_FINGERPRINT_MISMATCH;
      os_result r = fail_decode(ctx, OS_CONFIG_CONFLICT, "dtb: fp");
      if (out_boot_flags != NULL) *out_boot_flags = mflags;
      r.detail = mflags;
      return r;
    }

  if (out_boot_flags != NULL) *out_boot_flags = OS_BOOT_FLAG_NONE;
  return OS_RESULT_OK;
}

bool os_dtb_check(const uint8_t *blob, uint32_t max_bytes,
                  const uint8_t expected_fingerprint[OS_DTB_FINGERPRINT_BYTES],
                  uint32_t *out_boot_flags)
{
  fdt_view view;
  fdt_node_ref root;
  return dtb_check_and_open(NULL, blob, max_bytes, expected_fingerprint, false,
                            out_boot_flags, &view, &root).code == OS_OK;
}

bool os_dtb_valid(const uint8_t *blob, uint32_t max_bytes,
                  const uint8_t expected_fingerprint[OS_DTB_FINGERPRINT_BYTES])
{
  return os_dtb_check(blob, max_bytes, expected_fingerprint, NULL);
}

/* Overflow-safe bump & fixed-stride pool allocators */

static uint8_t *bump_alloc(uint8_t *base, uint32_t cap, uint32_t *io_used,
                           size_t size, size_t align)
{
  uintptr_t base_addr;
  uintptr_t cur_addr;
  uintptr_t align_mask;
  uintptr_t aligned_addr;
  size_t pad;
  size_t rem;

  if (base == NULL || io_used == NULL || size == 0u ||
      *io_used > cap || !is_pow2_size(align))
    {
      return NULL;
    }

  base_addr = (uintptr_t)base;
  if ((uintptr_t)cap > UINTPTR_MAX - base_addr) return NULL;

  cur_addr = base_addr + (uintptr_t)(*io_used);
  align_mask = (uintptr_t)align - 1u;
  if (cur_addr > UINTPTR_MAX - align_mask) return NULL;

  aligned_addr = (cur_addr + align_mask) & ~align_mask;
  pad = (size_t)(aligned_addr - cur_addr);
  rem = (size_t)(cap - *io_used);
  if (pad > rem || size > rem - pad || size > (size_t)(UINT32_MAX - *io_used) - pad)
    {
      return NULL;
    }

  *io_used += (uint32_t)(pad + size);
  memset((uint8_t *)aligned_addr, 0, size);
  return (uint8_t *)aligned_addr;
}

static uint8_t *overlay_arena_alloc(decode_ctx *ctx, size_t size, size_t align)
{
  os_overlay_bundle *ov = ctx->overlay;
  uint8_t *ptr = NULL;
  size_t slack;
  size_t min_cap;
  size_t cap;
  overlay_arena_chunk *chunk;

  if (ov == NULL || size == 0u || !is_pow2_size(align))
    {
      return NULL;
    }

  if (ov->arena_head != NULL)
    {
      ptr = bump_alloc(ov->arena_head->data, ov->arena_head->cap,
                       &ov->arena_head->used, size, align);
      if (ptr != NULL)
        {
          return ptr;
        }
    }

  slack = align - 1u;
  if (size > SIZE_MAX - slack)
    {
      return NULL;
    }
  min_cap = size + slack;
  cap = min_cap > (size_t)OVERLAY_ARENA_CHUNK_MIN
          ? min_cap
          : (size_t)OVERLAY_ARENA_CHUNK_MIN;
  if (cap > (size_t)UINT32_MAX || cap > SIZE_MAX - sizeof(overlay_arena_chunk))
    {
      return NULL;
    }

  chunk = (overlay_arena_chunk *)os_typed_zalloc(
    sizeof(overlay_arena_chunk) + cap);
  if (chunk == NULL)
    {
      return NULL;
    }

  chunk->next = ov->arena_head;
  chunk->cap = (uint32_t)cap;
  chunk->used = 0u;
  ov->arena_head = chunk;

  return bump_alloc(chunk->data, chunk->cap, &chunk->used, size, align);
}

static uint8_t *arena_alloc(decode_ctx *ctx, size_t size, size_t align)
{
  if (ctx->is_overlay)
    {
      return overlay_arena_alloc(ctx, size, align);
    }
  return bump_alloc(ctx->arena_base, ctx->arena_cap, &ctx->arena_used, size, align);
}

static const char *arena_strdup(decode_ctx *ctx, const char *s)
{
  size_t len;
  uint8_t *dst;

  if (s == NULL) return NULL;
  len = strlen(s) + 1u;
  dst = arena_alloc(ctx, len, 1u);
  if (dst == NULL) return NULL;
  memcpy(dst, s, len);
  return (const char *)dst;
}

static os_result pool_slot_alloc(decode_ctx *ctx, uint8_t *pool, uint32_t cap,
                                 uint32_t stride, size_t zero_size, size_t req_align,
                                 uint32_t *io_used, const char *cap_err,
                                 uint8_t **out_ptr)
{
  uint32_t slot;
  size_t off;
  uintptr_t base_addr;
  uint8_t *ptr;

  if (req_align > 0u && !is_pow2_size(req_align))
    {
      return fail_decode(ctx, OS_ALIGNMENT_ERROR, "pool: align");
    }
  if (pool == NULL) return fail_decode(ctx, OS_NO_MEMORY, cap_err);
  if ((size_t)stride < zero_size || stride == 0u)
    {
      return fail_decode(ctx, OS_CONFIG_CONFLICT, "pool: stride");
    }
  if (req_align > 0u &&
      (((uintptr_t)pool % (uintptr_t)req_align) != 0u ||
       ((size_t)stride % req_align) != 0u))
    {
      return fail_decode(ctx, OS_ALIGNMENT_ERROR, "pool: align");
    }
  if (*io_used >= cap) return fail_decode(ctx, OS_NO_MEMORY, cap_err);

  slot = *io_used;
  if ((size_t)slot > SIZE_MAX / (size_t)stride)
    {
      return fail_decode(ctx, OS_NO_MEMORY, "pool: overflow");
    }

  off = (size_t)slot * (size_t)stride;
  base_addr = (uintptr_t)pool;
  if (base_addr > UINTPTR_MAX - (uintptr_t)off ||
      (uintptr_t)stride > UINTPTR_MAX - (base_addr + (uintptr_t)off))
    {
      return fail_decode(ctx, OS_NO_MEMORY, "pool: wrap");
    }

  *io_used = slot + 1u;
  ptr = pool + off;
  memset(ptr, 0, zero_size);
  *out_ptr = ptr;
  return OS_RESULT_OK;
}

/* Symbol, phandle & device lookup helpers */

static const os_provider_entry *resolve_provider_phandle(const decode_ctx *ctx, uint32_t ph)
{
  uint32_t i;
  for (i = 0u; i < ctx->provider_count; i++)
    {
      if (ctx->providers[i].phandle == ph) return ctx->providers[i].entry;
    }
  return NULL;
}

static const os_device_desc *resolve_device_phandle_ex(const decode_ctx *ctx,
                                                       uint32_t ph,
                                                       bool *out_is_overlay,
                                                       uint32_t *out_ov_idx)
{
  uint32_t i;

  if (ctx->is_overlay)
    {
      for (i = 0u; i < ctx->base_dev_count; i++)
        {
          if (ctx->base_devs[i].phandle == ph)
            {
              if (out_is_overlay != NULL) *out_is_overlay = false;
              if (out_ov_idx != NULL) *out_ov_idx = 0u;
              return ctx->base_devs[i].dev;
            }
        }
    }

  for (i = 0u; i < ctx->device_count; i++)
    {
      if (ctx->devices[i].phandle == ph)
        {
          if (out_is_overlay != NULL) *out_is_overlay = ctx->is_overlay;
          if (out_ov_idx != NULL) *out_ov_idx = i;
          return &ctx->dst_devices[i];
        }
    }
  return NULL;
}

static const os_device_desc *find_decoded_device(const decode_ctx *ctx, const char *name,
                                                 uint32_t *out_index)
{
  uint32_t d;
  for (d = 0u; d < ctx->device_count; d++)
    {
      if (strcmp(ctx->dst_devices[d].name, name) == 0)
        {
          if (out_index != NULL) *out_index = d;
          return &ctx->dst_devices[d];
        }
    }
  return NULL;
}

static bool is_usb_function_family(os_family_kind fam)
{
  return fam == OS_FAMILY_USB_SERIAL || fam == OS_FAMILY_USB_BULK ||
         fam == OS_FAMILY_USB_MSC || fam == OS_FAMILY_USB_NET;
}

static bool overlay_order_precedes(const os_device_desc *dep, uint32_t dep_idx,
                                   const os_device_desc *cur, uint32_t cur_idx)
{
  return (dep->init_level < cur->init_level) ||
         (dep->init_level == cur->init_level && dep_idx < cur_idx);
}

static bool lookup_family_entry(const os_platform_boot_desc *bd, const char *name,
                                os_family_kind *out_kind,
                                const os_family_entry **out_entry, uint32_t *out_index)
{
  uint32_t f;

  if (strcmp(name, "none") == 0)
    {
      *out_kind = OS_FAMILY_NONE;
      *out_entry = NULL;
      *out_index = UINT32_MAX;
      return true;
    }
  for (f = 0u; f < bd->family_count; f++)
    {
      if (bd->families[f].name != NULL && strcmp(bd->families[f].name, name) == 0)
        {
          *out_kind = bd->families[f].family;
          *out_entry = &bd->families[f];
          *out_index = f;
          return true;
        }
    }
  return false;
}

static bool valid_init_level(uint32_t lvl)
{
  return lvl == OS_INIT_LEVEL_SOC_CORE || lvl == OS_INIT_LEVEL_SOC_INFRA ||
         lvl == OS_INIT_LEVEL_BUS || lvl == OS_INIT_LEVEL_EXTERNAL ||
         lvl == OS_INIT_LEVEL_FILESYSTEM || lvl == OS_INIT_LEVEL_SERVICE;
}

static const char *resource_kind_name(uint32_t kind)
{
  switch (kind)
    {
      case OS_RESOURCE_CLOCK: return "clock";
      case OS_RESOURCE_PIN:   return "pin";
      case OS_RESOURCE_IRQ:   return "irq";
      case OS_RESOURCE_DMA:   return "dma";
      default:                return NULL;
    }
}

/* CRefStorage, scalar & typed schema struct decoders */

static os_result overlay_storage_reserve_slot(decode_ctx *ctx)
{
  os_overlay_bundle *ov = ctx->overlay;
  uint32_t new_cap;
  os_overlay_storage_alloc *next;

  if (ov->storage_buf_count < ov->storage_buf_cap)
    {
      return OS_RESULT_OK;
    }

  new_cap = ov->storage_buf_cap == 0u ? 4u : ov->storage_buf_cap * 2u;
  if (new_cap <= ov->storage_buf_cap ||
      (size_t)new_cap > SIZE_MAX / sizeof(os_overlay_storage_alloc))
    {
      return fail_decode(ctx, OS_NO_MEMORY, "storage: list oom");
    }

  next = (os_overlay_storage_alloc *)os_typed_zalloc(
    (size_t)new_cap * sizeof(os_overlay_storage_alloc));
  if (next == NULL)
    {
      return fail_decode(ctx, OS_NO_MEMORY, "storage: list oom");
    }

  if (ov->storage_bufs != NULL && ov->storage_buf_count > 0u)
    {
      memcpy(next, ov->storage_bufs,
             (size_t)ov->storage_buf_count * sizeof(os_overlay_storage_alloc));
    }
  os_typed_free(ov->storage_bufs);
  ov->storage_bufs = next;
  ov->storage_buf_cap = new_cap;
  return OS_RESULT_OK;
}

static const os_memory_window *find_window_by_name(const os_memory_window *wins,
                                                   uint32_t count,
                                                   const char *name)
{
  uint32_t w;

  if (wins == NULL || name == NULL)
    {
      return NULL;
    }
  for (w = 0u; w < count; w++)
    {
      if (wins[w].name != NULL && os_typed_ascii_ieq(wins[w].name, name))
        {
          return &wins[w];
        }
    }
  return NULL;
}

static os_result allocate_overlay_storage_slice(decode_ctx *ctx,
                                                bool has_domain,
                                                const char *req_domain,
                                                uint32_t bytes,
                                                uint32_t align,
                                                uint8_t **out_ptr)
{
  uint8_t *ptr = NULL;
  bool is_dma_alloc = false;

  OS_TRY(overlay_storage_reserve_slot(ctx));

  if (has_domain)
    {
      const os_memory_window *win = NULL;
#ifdef CONFIG_OS_DMA
      const os_memory_topology *topo = os_dma_get_memory_topology();
      if (topo != NULL && topo->windows != NULL && topo->window_count > 0u)
        {
          win = find_window_by_name(topo->windows, topo->window_count, req_domain);
        }
      else
        {
          win = find_window_by_name(ctx->memory_windows,
                                    ctx->memory_window_count, req_domain);
        }
#else
      win = find_window_by_name(ctx->memory_windows,
                                ctx->memory_window_count, req_domain);
#endif
      if (win == NULL)
        {
          return fail_decode(ctx, OS_DMA_UNREACHABLE, "storage: domain");
        }
      if ((win->access & OS_MEMORY_ACCESS_RW) != OS_MEMORY_ACCESS_RW)
        {
          return fail_decode(ctx, OS_PERMISSION_DENIED, "storage: rw");
        }

#ifdef CONFIG_OS_DMA
      {
        os_result ares = os_dma_priv_alloc_in_window(win, (size_t)bytes,
                                                     (size_t)align, &ptr);
        if (ares.code != OS_OK)
          {
            return fail_decode(ctx, ares.code, "storage: dma window");
          }
        is_dma_alloc = true;
      }
#else
      ptr = (uint8_t *)os_typed_zalloc_aligned((size_t)bytes, (size_t)align);
      if (ptr == NULL)
        {
          return fail_decode(ctx, OS_NO_MEMORY, "storage: oom");
        }
      if (win->size == 0u || (uintptr_t)ptr < win->cpu_base ||
          (size_t)bytes > win->size ||
          ((uintptr_t)ptr - win->cpu_base) > (win->size - (size_t)bytes))
        {
          os_typed_free_aligned(ptr);
          return fail_decode(ctx, OS_DMA_UNREACHABLE, "storage: window");
        }
      is_dma_alloc = false;
#endif
    }
  else
    {
#ifdef CONFIG_OS_DMA
      os_result ares = os_dma_priv_alloc_tier(OS_DMA_HEAP_ONCHIP_FAST,
                                              (size_t)bytes, (size_t)align,
                                              &ptr);
      if (ares.code != OS_OK)
        {
          return fail_decode(ctx, ares.code, "storage: tier0");
        }
      is_dma_alloc = true;
#else
      ptr = (uint8_t *)os_typed_zalloc_aligned((size_t)bytes, (size_t)align);
      if (ptr == NULL)
        {
          return fail_decode(ctx, OS_NO_MEMORY, "storage: oom");
        }
      is_dma_alloc = false;
#endif
    }

  ctx->overlay->storage_bufs[ctx->overlay->storage_buf_count].ptr = ptr;
  ctx->overlay->storage_bufs[ctx->overlay->storage_buf_count].is_dma_alloc =
    is_dma_alloc;
  ctx->overlay->storage_buf_count++;
  *out_ptr = ptr;
  return OS_RESULT_OK;
}

static os_result allocate_storage_slice(decode_ctx *ctx, const fdt_node_ref *storage_node,
                                        uint8_t **out_ptr)
{
  static const char *const k_props[] = { "storage-name", "bytes", "align", "memory-domain" };
  const os_platform_boot_desc *bd = ctx->boot_desc;
  const char *storage_name = NULL;
  const char *req_domain = NULL;
  bool has_domain = false;
  uint32_t bytes = 0u;
  uint32_t align = 0u;
  int pass;

  if (fdt_count_children(storage_node) != 0u)
    {
      return fail_decode(ctx, OS_TYPE_MISMATCH, "storage: subnode");
    }
  OS_TRY(check_allowed_names(ctx, storage_node, false, k_props, ARRAY_COUNT(k_props),
                             "unexpected property in CRefStorage"));

  if (!fdt_read_str_prop(storage_node, "storage-name", &storage_name) ||
      storage_name[0] == '\0' ||
      !fdt_read_u32_prop(storage_node, "bytes", &bytes) || bytes == 0u ||
      !fdt_read_u32_prop(storage_node, "align", &align))
    {
      return fail_decode(ctx, OS_TYPE_MISMATCH, "storage: prop");
    }

  if (align == 0u) align = 1u;
  if (!is_pow2_size((size_t)align))
    {
      return fail_decode(ctx, OS_ALIGNMENT_ERROR, "storage: align");
    }

  {
    fdt_opt_status dom_st = fdt_read_opt_str_prop(storage_node, "memory-domain", &req_domain);
    if (dom_st == FDT_OPT_INVALID || (dom_st == FDT_OPT_OK && req_domain[0] == '\0'))
      {
        return fail_decode(ctx, OS_TYPE_MISMATCH, "storage: domain");
      }
    has_domain = (dom_st == FDT_OPT_OK);
  }

  if (ctx->is_overlay)
    {
      return allocate_overlay_storage_slice(ctx, has_domain, req_domain,
                                            bytes, align, out_ptr);
    }

  if (has_domain && ctx->memory_window_count > 0u)
    {
      const os_memory_window *win = find_window_by_name(
        ctx->memory_windows, ctx->memory_window_count, req_domain);
      if (win == NULL)
        {
          return fail_decode(ctx, OS_DMA_UNREACHABLE,
                             "storage: domain");
        }
      if ((win->access & OS_MEMORY_ACCESS_RW) != OS_MEMORY_ACCESS_RW)
        {
          return fail_decode(ctx, OS_PERMISSION_DENIED,
                             "storage: rw");
        }
    }

  for (pass = 0; pass < (has_domain ? 1 : 2); pass++)
    {
      uint32_t p;
      for (p = 0u; p < bd->storage_pool_count; p++)
        {
          const os_storage_pool_desc *pool = &bd->storage_pools[p];
          uint8_t *slice;

          if (pool->buffer == NULL || pool->bytes == 0u) continue;
          if (pool->family != OS_FAMILY_NONE && pool->family != ctx->cur_dev_family) continue;
          if (has_domain)
            {
              if (pool->memory_domain == NULL ||
                  !os_typed_ascii_ieq(pool->memory_domain, req_domain))
                {
                  continue;
                }
            }
          else if (pass == 0 && pool->memory_domain != NULL)
            {
              continue;
            }

          slice = bump_alloc(pool->buffer, pool->bytes, &ctx->storage_used[p],
                             (size_t)bytes, (size_t)align);
          if (slice != NULL)
            {
              *out_ptr = slice;
              return OS_RESULT_OK;
            }
        }
    }

  return fail_decode(ctx, OS_NO_MEMORY, "storage: cap");
}

static os_result decode_int32_cell(decode_ctx *ctx, bool is_signed, uint16_t strict_sz,
                                   uint16_t dst_size, const uint8_t *data,
                                   uint32_t len, uint8_t *dst)
{
  uint16_t rerr = strict_sz != 0u ? OS_INVALID_ARGUMENT : OS_TYPE_MISMATCH;
  uint32_t raw;

  if (len != 4u || (strict_sz != 0u && dst_size != strict_sz))
    {
      return fail_decode(ctx, OS_TYPE_MISMATCH, "field: int");
    }

  raw = read_be32(data);
  if (dst_size == 4u)
    {
      memcpy(dst, &raw, 4u);
      return OS_RESULT_OK;
    }

  if (!is_signed)
    {
      if (dst_size == 1u)
        {
          if (raw > UINT8_MAX) return fail_decode(ctx, rerr, "field: u8");
          dst[0] = (uint8_t)raw;
          return OS_RESULT_OK;
        }
      if (dst_size == 2u)
        {
          uint16_t u16 = (uint16_t)raw;
          if (raw > UINT16_MAX) return fail_decode(ctx, rerr, "field: u16");
          memcpy(dst, &u16, 2u);
          return OS_RESULT_OK;
        }
    }
  else
    {
      int32_t s = (int32_t)raw;
      if (dst_size == 1u)
        {
          int8_t i8 = (int8_t)s;
          if (s < INT8_MIN || s > INT8_MAX) return fail_decode(ctx, rerr, "field: i8");
          memcpy(dst, &i8, 1u);
          return OS_RESULT_OK;
        }
      if (dst_size == 2u)
        {
          int16_t i16 = (int16_t)s;
          if (s < INT16_MIN || s > INT16_MAX) return fail_decode(ctx, rerr, "field: i16");
          memcpy(dst, &i16, 2u);
          return OS_RESULT_OK;
        }
    }

  return fail_decode(ctx, OS_TYPE_MISMATCH, "field: int");
}

static os_result decode_scalar_value(decode_ctx *ctx, os_dtb_field_kind kind,
                                     uint16_t dst_size, const uint8_t *data,
                                     uint32_t len, uint8_t *dst)
{
  switch (kind)
    {
      case OS_DTB_FIELD_U8:  return decode_int32_cell(ctx, false, 1u, dst_size, data, len, dst);
      case OS_DTB_FIELD_U16: return decode_int32_cell(ctx, false, 2u, dst_size, data, len, dst);
      case OS_DTB_FIELD_U32: return decode_int32_cell(ctx, false, 0u, dst_size, data, len, dst);
      case OS_DTB_FIELD_I8:  return decode_int32_cell(ctx, true,  1u, dst_size, data, len, dst);
      case OS_DTB_FIELD_I16: return decode_int32_cell(ctx, true,  2u, dst_size, data, len, dst);
      case OS_DTB_FIELD_I32: return decode_int32_cell(ctx, true,  0u, dst_size, data, len, dst);

      case OS_DTB_FIELD_U64:
      case OS_DTB_FIELD_I64:
        {
          uint64_t v;
          if (len != 8u || dst_size != 8u) return fail_decode(ctx, OS_TYPE_MISMATCH, "field: u64 size");
          v = read_be64(data);
          memcpy(dst, &v, 8u);
          return OS_RESULT_OK;
        }

      case OS_DTB_FIELD_BOOL:
        {
          uint32_t v;
          bool b;
          if (len != 4u || dst_size != sizeof(bool)) return fail_decode(ctx, OS_TYPE_MISMATCH, "field: bool");
          v = read_be32(data);
          if (v > 1u) return fail_decode(ctx, OS_INVALID_ARGUMENT, "field: bool");
          b = (v == 1u);
          memcpy(dst, &b, sizeof(bool));
          return OS_RESULT_OK;
        }

      case OS_DTB_FIELD_SIZE:
      case OS_DTB_FIELD_UINTPTR:
        {
          bool is_sz = (kind == OS_DTB_FIELD_SIZE);
          size_t expect = is_sz ? sizeof(size_t) : sizeof(uintptr_t);
          uint64_t limit = is_sz ? (uint64_t)SIZE_MAX : (uint64_t)UINTPTR_MAX;
          uint64_t v;
          if (len != 8u || dst_size != expect) return fail_decode(ctx, OS_TYPE_MISMATCH, "field: size");
          v = read_be64(data);
          if (v > limit) return fail_decode(ctx, OS_INVALID_ARGUMENT, "field: size");
          if (is_sz)
            {
              size_t sv = (size_t)v;
              memcpy(dst, &sv, sizeof(sv));
            }
          else
            {
              uintptr_t uv = (uintptr_t)v;
              memcpy(dst, &uv, sizeof(uv));
            }
          return OS_RESULT_OK;
        }

      case OS_DTB_FIELD_STR:
        {
          const char *dup_s;
          if (!is_clean_cstring(data, len) || dst_size != sizeof(const char *))
            {
              return fail_decode(ctx, OS_TYPE_MISMATCH, "field: str");
            }
          dup_s = arena_strdup(ctx, (const char *)data);
          if (dup_s == NULL) return fail_decode(ctx, OS_NO_MEMORY, "arena: full");
          memcpy(dst, &dup_s, sizeof(const char *));
          return OS_RESULT_OK;
        }

      case OS_DTB_FIELD_REF_NODE:
        {
          const os_device_desc *target = NULL;
          if (dst_size != sizeof(const os_device_desc *))
            {
              return fail_decode(ctx, OS_TYPE_MISMATCH, "ref: node");
            }
          if (len != 0u)
            {
              bool target_is_ov = false;
              uint32_t target_ov_idx = 0u;
              if (len != 4u) return fail_decode(ctx, OS_TYPE_MISMATCH, "ref: node");
              target = resolve_device_phandle_ex(ctx, read_be32(data),
                                                 &target_is_ov, &target_ov_idx);
              if (target == NULL) return fail_decode(ctx, OS_NOT_FOUND, "ref: phandle");
              if (ctx->is_overlay && target_is_ov)
                {
                  const os_device_desc *cur_dev = &ctx->dst_devices[ctx->cur_dev_idx];
                  if (!overlay_order_precedes(target, target_ov_idx,
                                              cur_dev, ctx->cur_dev_idx))
                    {
                      return fail_decode(ctx, OS_CONFIG_CONFLICT, "ref: order");
                    }
                }
            }
          memcpy(dst, &target, sizeof(const os_device_desc *));
          return OS_RESULT_OK;
        }

      case OS_DTB_FIELD_REF_PROVIDER:
        {
          const os_provider_entry *pe;
          const os_provider *prov;
          if (len != 4u || dst_size != sizeof(const os_provider *))
            {
              return fail_decode(ctx, OS_TYPE_MISMATCH, "ref: prov");
            }
          pe = resolve_provider_phandle(ctx, read_be32(data));
          if (pe == NULL || pe->provider == NULL)
            {
              return fail_decode(ctx, OS_NOT_FOUND, "ref: prov");
            }
          prov = pe->provider;
          memcpy(dst, &prov, sizeof(const os_provider *));
          return OS_RESULT_OK;
        }

      default:
        return fail_decode(ctx, OS_TYPE_MISMATCH, "field: kind");
    }
}

static const os_dtb_field_desc *find_field_desc(const os_dtb_field_desc *fields,
                                                uint16_t field_count, const char *name)
{
  uint16_t i;
  for (i = 0u; i < field_count; i++)
    {
      if (fields[i].name != NULL && strcmp(fields[i].name, name) == 0) return &fields[i];
    }
  return NULL;
}

static const scalar_array_spec *find_scalar_array_spec(os_dtb_field_kind kind)
{
  size_t i;
  for (i = 0u; i < ARRAY_COUNT(k_scalar_array_specs); i++)
    {
      if (k_scalar_array_specs[i].array_kind == kind) return &k_scalar_array_specs[i];
    }
  return NULL;
}

static bool fdt_read_uint_prop_by_kind(const fdt_node_ref *node,
                                       const os_dtb_field_desc *f,
                                       uint64_t *out_val)
{
  uint32_t v32 = 0u;
  uint64_t v64 = 0u;

  switch (f->kind)
    {
      case OS_DTB_FIELD_U8:
        if (f->size != 1u || !fdt_read_u32_prop(node, f->name, &v32) || v32 > UINT8_MAX)
          {
            return false;
          }
        *out_val = (uint64_t)v32;
        return true;

      case OS_DTB_FIELD_U16:
        if (f->size != 2u || !fdt_read_u32_prop(node, f->name, &v32) || v32 > UINT16_MAX)
          {
            return false;
          }
        *out_val = (uint64_t)v32;
        return true;

      case OS_DTB_FIELD_U32:
        if (f->size != 4u || !fdt_read_u32_prop(node, f->name, &v32))
          {
            return false;
          }
        *out_val = (uint64_t)v32;
        return true;

      case OS_DTB_FIELD_U64:
        if (f->size != 8u || !fdt_read_u64_prop(node, f->name, &v64))
          {
            return false;
          }
        *out_val = v64;
        return true;

      case OS_DTB_FIELD_SIZE:
        if (f->size != sizeof(size_t) || !fdt_read_u64_prop(node, f->name, &v64) ||
            v64 > (uint64_t)SIZE_MAX)
          {
            return false;
          }
        *out_val = v64;
        return true;

      default:
        return false;
    }
}

static os_result verify_array_companion_count(decode_ctx *ctx, const fdt_node_ref *node,
                                              const os_dtb_field_desc *fields,
                                              uint16_t field_count, uint16_t arr_idx,
                                              uint32_t decoded_count)
{
  uint16_t cidx1 = fields[arr_idx].count_field_idx_plus1;
  uint16_t cidx;
  uint64_t declared = 0u;

  if (cidx1 == 0u)
    {
      return OS_RESULT_OK;
    }
  cidx = (uint16_t)(cidx1 - 1u);
  if (cidx >= field_count || cidx == arr_idx || fields[cidx].name == NULL ||
      !fdt_read_uint_prop_by_kind(node, &fields[cidx], &declared) ||
      declared != (uint64_t)decoded_count)
    {
      return fail_decode(ctx, OS_CONFIG_CONFLICT,
                         "array: count");
    }
  return OS_RESULT_OK;
}

static os_result decode_struct_fields(decode_ctx *ctx, const fdt_node_ref *struct_node,
                                      const os_dtb_field_desc *fields, uint16_t field_count,
                                      uint8_t *struct_out, size_t struct_size, uint32_t depth);

static os_result decode_struct_array_field(decode_ctx *ctx, const fdt_node_ref *subnode,
                                           const os_dtb_field_desc *f, uint8_t *dst,
                                           uint32_t depth, uint32_t *out_count)
{
  uint32_t arr_count = 0u;
  uint8_t *arr_buf;
  uint32_t idx;

  if (f->size != sizeof(uint8_t *) || f->subfields == NULL ||
      f->subfield_count == 0u || f->elem_size == 0u || f->max_count == 0u)
    {
      return fail_decode(ctx, OS_TYPE_MISMATCH, "array: schema");
    }

  OS_TRY(fdt_read_counted_children(ctx, subnode, &arr_count, OS_TYPE_MISMATCH,
                                   "unexpected property in ARRAY subnode",
                                   "ARRAY count invalid or mismatched"));
  if (arr_count == 0u) return fail_decode(ctx, OS_TYPE_MISMATCH, "array: count");
  if (arr_count > f->max_count) return fail_decode(ctx, OS_NO_MEMORY, "array: max");
  if ((size_t)arr_count > SIZE_MAX / (size_t)f->elem_size)
    {
      return fail_decode(ctx, OS_NO_MEMORY, "array: overflow");
    }

  arr_buf = arena_alloc(ctx, (size_t)arr_count * (size_t)f->elem_size, 8u);
  if (arr_buf == NULL) return fail_decode(ctx, OS_NO_MEMORY, "arena: full");

  for (idx = 0u; idx < arr_count; idx++)
    {
      fdt_node_ref item_node;
      if (!fdt_find_indexed_child(subnode, idx, &item_node))
        {
          return fail_decode(ctx, OS_TYPE_MISMATCH, "array: item");
        }
      OS_TRY(decode_struct_fields(ctx, &item_node, f->subfields, f->subfield_count,
                                  arr_buf + (size_t)idx * (size_t)f->elem_size,
                                  f->elem_size, depth + 1u));
    }

  memcpy(dst, &arr_buf, sizeof(uint8_t *));
  *out_count = arr_count;
  return OS_RESULT_OK;
}

static os_result decode_scalar_array_field(decode_ctx *ctx, const scalar_array_spec *spec,
                                           const os_dtb_field_desc *f, const uint8_t *pdata,
                                           uint32_t plen, uint8_t *dst, uint32_t *out_count)
{
  uint32_t arr_count;
  uint8_t *arr_buf = NULL;
  uint32_t idx;

  if (f->size != sizeof(uint8_t *) || f->subfields != NULL ||
      f->subfield_count != 0u || f->elem_size != spec->elem_size)
    {
      return fail_decode(ctx, OS_TYPE_MISMATCH, "array: schema");
    }
  if ((plen % (uint32_t)spec->cell_bytes) != 0u)
    {
      return fail_decode(ctx, OS_TYPE_MISMATCH, "array: align");
    }

  arr_count = plen / (uint32_t)spec->cell_bytes;
  if (arr_count > (uint32_t)f->max_count)
    {
      return fail_decode(ctx, OS_NO_MEMORY, "array: max");
    }

  if (arr_count > 0u)
    {
      if ((size_t)arr_count > SIZE_MAX / (size_t)spec->elem_size)
        {
          return fail_decode(ctx, OS_NO_MEMORY, "array: overflow");
        }
      arr_buf = arena_alloc(ctx, (size_t)arr_count * (size_t)spec->elem_size,
                            (size_t)spec->elem_align);
      if (arr_buf == NULL)
        {
          return fail_decode(ctx, OS_NO_MEMORY, "arena: full");
        }
      for (idx = 0u; idx < arr_count; idx++)
        {
          OS_TRY(decode_scalar_value(ctx, spec->scalar_kind, spec->elem_size,
                                     pdata + (size_t)idx * (size_t)spec->cell_bytes,
                                     (uint32_t)spec->cell_bytes,
                                     arr_buf + (size_t)idx * (size_t)spec->elem_size));
        }
    }

  memcpy(dst, &arr_buf, sizeof(uint8_t *));
  *out_count = arr_count;
  return OS_RESULT_OK;
}

static os_result decode_one_struct_field(decode_ctx *ctx, const fdt_node_ref *struct_node,
                                         const os_dtb_field_desc *fields, uint16_t field_count,
                                         uint16_t field_idx, uint8_t *dst, uint32_t depth)
{
  const os_dtb_field_desc *f = &fields[field_idx];
  const uint8_t *pdata = NULL;
  uint32_t plen = 0u;
  fdt_node_ref subnode;
  bool has_prop = fdt_get_prop(struct_node, f->name, &pdata, &plen);
  bool has_subnode = fdt_find_child(struct_node, f->name, &subnode);
  const scalar_array_spec *sarr;

  if (has_prop && has_subnode)
    {
      return fail_decode(ctx, OS_CONFIG_CONFLICT, "field: dup");
    }

  if (f->kind == OS_DTB_FIELD_STRUCT)
    {
      if (!has_subnode || f->subfields == NULL || f->elem_size != f->size)
        {
          return fail_decode(ctx, OS_TYPE_MISMATCH, "cfg: subnode");
        }
      return decode_struct_fields(ctx, &subnode, f->subfields, f->subfield_count,
                                  dst, f->size, depth + 1u);
    }

  if (f->kind == OS_DTB_FIELD_PTR_OR_NULL)
    {
      uint8_t *nested = NULL;
      if (f->size != sizeof(uintptr_t))
        {
          return fail_decode(ctx, OS_CONFIG_CONFLICT, "field: ptr");
        }
      if (has_prop)
        {
          if (plen != 0u) return fail_decode(ctx, OS_TYPE_MISMATCH, "field: ptr");
        }
      else if (has_subnode && f->subfields != NULL && f->elem_size > 0u)
        {
          size_t align = _Alignof(max_align_t) > 8u ? 8u : _Alignof(max_align_t);
          nested = arena_alloc(ctx, f->elem_size, align);
          if (nested == NULL) return fail_decode(ctx, OS_NO_MEMORY, "arena: full");
          OS_TRY(decode_struct_fields(ctx, &subnode, f->subfields, f->subfield_count,
                                      nested, f->elem_size, depth + 1u));
        }
      else
        {
          return fail_decode(ctx, OS_TYPE_MISMATCH, "field: ptr");
        }
      memcpy(dst, &nested, sizeof(uint8_t *));
      return OS_RESULT_OK;
    }

  if (f->kind == OS_DTB_FIELD_REF_STORAGE)
    {
      uint8_t *slice_ptr = NULL;
      if (f->size != sizeof(uint8_t *))
        {
          return fail_decode(ctx, OS_CONFIG_CONFLICT, "storage: field");
        }
      if (has_prop)
        {
          if (plen != 0u) return fail_decode(ctx, OS_TYPE_MISMATCH, "storage: prop");
        }
      else if (has_subnode)
        {
          OS_TRY(allocate_storage_slice(ctx, &subnode, &slice_ptr));
        }
      else
        {
          return fail_decode(ctx, OS_TYPE_MISMATCH, "storage: field");
        }
      memcpy(dst, &slice_ptr, sizeof(uint8_t *));
      return OS_RESULT_OK;
    }

  if (f->kind == OS_DTB_FIELD_ARRAY)
    {
      uint32_t arr_count = 0u;
      if (!has_subnode) return fail_decode(ctx, OS_TYPE_MISMATCH, "array: missing");
      OS_TRY(decode_struct_array_field(ctx, &subnode, f, dst, depth, &arr_count));
      return verify_array_companion_count(ctx, struct_node, fields, field_count,
                                          field_idx, arr_count);
    }

  sarr = find_scalar_array_spec(f->kind);
  if (sarr != NULL)
    {
      uint32_t arr_count = 0u;
      if (!has_prop) return fail_decode(ctx, OS_TYPE_MISMATCH, "array: missing");
      OS_TRY(decode_scalar_array_field(ctx, sarr, f, pdata, plen, dst, &arr_count));
      return verify_array_companion_count(ctx, struct_node, fields, field_count,
                                          field_idx, arr_count);
    }

  if (f->kind == OS_DTB_FIELD_BYTES)
    {
      os_dtb_bytes out_bytes = { NULL, 0u };
      if (!has_prop) return fail_decode(ctx, OS_TYPE_MISMATCH, "bytes: missing");
      if (f->size != sizeof(os_dtb_bytes))
        {
          return fail_decode(ctx, OS_CONFIG_CONFLICT, "bytes: field");
        }
      if (plen > OS_DTB_BYTES_MAX_LEN || (f->max_count > 0u && plen > (uint32_t)f->max_count))
        {
          return fail_decode(ctx, OS_INVALID_ARGUMENT, "bytes: limit");
        }
      if (plen > 0u)
        {
          uint8_t *copy_buf = arena_alloc(ctx, (size_t)plen, 4u);
          if (copy_buf == NULL) return fail_decode(ctx, OS_NO_MEMORY, "arena: full");
          memcpy(copy_buf, pdata, (size_t)plen);
          out_bytes.data = copy_buf;
          out_bytes.len = plen;
        }
      memcpy(dst, &out_bytes, sizeof(os_dtb_bytes));
      return OS_RESULT_OK;
    }

  if (!has_prop) return fail_decode(ctx, OS_TYPE_MISMATCH, "field: missing");
  return decode_scalar_value(ctx, f->kind, f->size, pdata, plen, dst);
}

static os_result decode_struct_fields(decode_ctx *ctx, const fdt_node_ref *struct_node,
                                      const os_dtb_field_desc *fields, uint16_t field_count,
                                      uint8_t *struct_out, size_t struct_size, uint32_t depth)
{
  uint32_t cursor;
  const char *item_name = NULL;
  uint16_t i;

  if (depth > OS_DTB_MAX_SCHEMA_DEPTH)
    {
      return fail_decode(ctx, OS_CONFIG_CONFLICT, "cfg: depth");
    }
  if (field_count > 0u && (fields == NULL || struct_out == NULL))
    {
      return fail_decode(ctx, OS_CONFIG_CONFLICT, "cfg: table");
    }

  for (i = 0u; i < field_count; i++)
    {
      const os_dtb_field_desc *f = &fields[i];
      if (f->name == NULL || f->size == 0u ||
          (size_t)f->offset > struct_size || (size_t)f->size > struct_size - (size_t)f->offset)
        {
          return fail_decode(ctx, OS_CONFIG_CONFLICT, "field: bounds");
        }
    }

  cursor = 0u;
  while (fdt_next_prop(struct_node, &cursor, &item_name, NULL, NULL))
    {
      if (find_field_desc(fields, field_count, item_name) == NULL)
        {
          return fail_decode(ctx, OS_TYPE_MISMATCH, "cfg: unk prop");
        }
    }

  cursor = 0u;
  while (fdt_next_child(struct_node, &cursor, NULL, &item_name))
    {
      if (find_field_desc(fields, field_count, item_name) == NULL)
        {
          return fail_decode(ctx, OS_TYPE_MISMATCH, "cfg: unk node");
        }
    }

  for (i = 0u; i < field_count; i++)
    {
      OS_TRY(decode_one_struct_field(ctx, struct_node, fields, field_count, i,
                                     struct_out + fields[i].offset, depth));
    }
  return OS_RESULT_OK;
}

static os_result decode_optional_or_struct_node(decode_ctx *ctx, const fdt_node_ref *parent_node,
                                                const char *child_name, size_t cfg_size,
                                                size_t cfg_align, const os_dtb_field_desc *fields,
                                                uint16_t field_count, uint8_t **out_cfg)
{
  const uint8_t *pdata = NULL;
  uint32_t plen = 0u;
  fdt_node_ref sub;
  bool has_prop = fdt_get_prop(parent_node, child_name, &pdata, &plen);
  bool has_sub = fdt_find_child(parent_node, child_name, &sub);
  uint8_t *buf;

  *out_cfg = NULL;
  if (has_prop && has_sub)
    {
      return fail_decode(ctx, OS_CONFIG_CONFLICT, "cfg: dup");
    }

  if (cfg_size == 0u)
    {
      uint32_t pcur = 0u;
      if ((has_prop && plen == 0u) ||
          (!has_prop && !has_sub && field_count == 0u) ||
          (has_sub && field_count == 0u && fdt_count_children(&sub) == 0u &&
           !fdt_next_prop(&sub, &pcur, NULL, NULL, NULL)))
        {
          return OS_RESULT_OK;
        }
      return fail_decode(ctx, OS_TYPE_MISMATCH, "cfg: non-empty");
    }

  if (!has_sub) return fail_decode(ctx, OS_TYPE_MISMATCH, "cfg: missing");

  buf = arena_alloc(ctx, cfg_size, is_pow2_size(cfg_align) ? cfg_align : 8u);
  if (buf == NULL)
    {
      return fail_decode(ctx, OS_NO_MEMORY, "arena: full");
    }
  OS_TRY(decode_struct_fields(ctx, &sub, fields, field_count, buf, cfg_size, 0u));
  *out_cfg = buf;
  return OS_RESULT_OK;
}

/* Stage 0: pool validation/reset, root metadata & /memory-windows */

static os_result dtb_validate_boot_desc_pools(decode_ctx *ctx, const os_platform_boot_desc *bd)
{
  if ((bd->device_capacity > 0u && bd->devices == NULL) ||
      (bd->resource_capacity > 0u && bd->resource_pool == NULL) ||
      (bd->config_arena_bytes > 0u && bd->config_arena == NULL) ||
      (bd->alias_count > 0u && bd->aliases == NULL) ||
      (bd->driver_count > 0u && bd->drivers == NULL) ||
      (bd->provider_count > 0u && bd->providers == NULL) ||
      (bd->family_count > 0u && bd->families == NULL) ||
      (bd->storage_pool_count > 0u && bd->storage_pools == NULL))
    {
      return fail_decode(ctx, OS_INVALID_ARGUMENT, "pool: ptr");
    }

  OS_TRY(check_pool_span(ctx, bd->devices, bd->device_capacity,
                         sizeof(os_device_desc), "devices pool address wrap"));
  OS_TRY(check_pool_span(ctx, bd->resource_pool, bd->resource_capacity,
                         sizeof(os_resource), "resource_pool address wrap"));
  OS_TRY(check_pool_span(ctx, bd->config_arena, bd->config_arena_bytes,
                         1u, "config_arena address wrap"));
  return check_pool_span(ctx, bd->aliases, bd->alias_count,
                         sizeof(os_alias_entry), "aliases pool address wrap");
}

static os_result dtb_init_and_reset_pools(decode_ctx *ctx, const os_platform_boot_desc *bd)
{
  void *tmp = NULL;
  uint32_t i;

  OS_TRY(dtb_alloc_array(ctx, bd->family_count, sizeof(uint32_t), &tmp, "fam_dev_used OOM"));
  ctx->fam_dev_used = (uint32_t *)tmp;
  OS_TRY(dtb_alloc_array(ctx, bd->driver_count, sizeof(uint32_t), &tmp, "drv_priv_used OOM"));
  ctx->drv_priv_used = (uint32_t *)tmp;
  OS_TRY(dtb_alloc_array(ctx, bd->storage_pool_count, sizeof(uint32_t), &tmp, "storage_used OOM"));
  ctx->storage_used = (uint32_t *)tmp;

  ctx->arena_base = bd->config_arena;
  ctx->arena_cap = bd->config_arena_bytes;

  if (bd->device_capacity > 0u)
    {
      memset(bd->devices, 0, (size_t)bd->device_capacity * sizeof(os_device_desc));
    }
  if (bd->resource_capacity > 0u)
    {
      memset(bd->resource_pool, 0, (size_t)bd->resource_capacity * sizeof(os_resource));
    }
  if (bd->config_arena_bytes > 0u) memset(bd->config_arena, 0, bd->config_arena_bytes);
  for (i = 0u; i < bd->alias_count; i++) bd->aliases[i].target = NULL;
  return OS_RESULT_OK;
}

static os_result copy_opt_root_str(decode_ctx *ctx, const fdt_node_ref *root,
                                   const char *prop, const char **out_dst)
{
  const char *raw = NULL;
  fdt_opt_status st = fdt_read_opt_str_prop(root, prop, &raw);

  if (st == FDT_OPT_INVALID)
    {
      return fail_decode(ctx, OS_TYPE_MISMATCH, "dtb: root str");
    }
  if (st == FDT_OPT_OK && raw[0] != '\0')
    {
      const char *copied = arena_strdup(ctx, raw);
      if (copied == NULL && ctx->arena_cap > 0u)
        {
          return fail_decode(ctx, OS_NO_MEMORY, "arena: full");
        }
      if (out_dst != NULL)
        {
          *out_dst = copied;
        }
    }
  return OS_RESULT_OK;
}

static os_result decode_root_metadata(decode_ctx *ctx, const fdt_node_ref *root,
                                      os_dtb_decoded_meta *out_meta)
{
  static const char *const k_props[] =
  {
    "format-version", "crc32", "firmware-fingerprint", "clock-hash",
    "compatible", "board", "part", "architecture", "is-derived"
  };
  static const char *const k_children[] =
  {
    "memory-windows", "chosen", "aliases", "providers", "devices"
  };
  const uint8_t *ch_data = NULL;
  uint32_t ch_len = 0u;

  OS_TRY(check_allowed_names(ctx, root, false, k_props, ARRAY_COUNT(k_props),
                             "unexpected property in DTB root node"));
  OS_TRY(check_allowed_names(ctx, root, true, k_children, ARRAY_COUNT(k_children),
                             "unexpected subnode in DTB root node"));

  OS_TRY(copy_opt_root_str(ctx, root, "board",
                           out_meta != NULL ? &out_meta->board_name : NULL));
  OS_TRY(copy_opt_root_str(ctx, root, "part",
                           out_meta != NULL ? &out_meta->part : NULL));
  OS_TRY(copy_opt_root_str(ctx, root, "architecture",
                           out_meta != NULL ? &out_meta->architecture : NULL));

  if (fdt_get_prop(root, "clock-hash", &ch_data, &ch_len))
    {
      if (ch_len != OS_DTB_CLOCK_HASH_BYTES || ch_data == NULL)
        {
          return fail_decode(ctx, OS_TYPE_MISMATCH, "dtb: clock-hash");
        }
      if (out_meta != NULL)
        {
          memcpy(out_meta->clock_hash, ch_data, OS_DTB_CLOCK_HASH_BYTES);
          out_meta->has_clock_hash = true;
        }
    }
  return OS_RESULT_OK;
}

static os_result check_overlay_root_str_match(decode_ctx *ctx,
                                              const fdt_node_ref *root,
                                              const char *prop,
                                              const char *base_val)
{
  const char *ov_val = NULL;
  fdt_opt_status st = fdt_read_opt_str_prop(root, prop, &ov_val);

  if (st == FDT_OPT_INVALID)
    {
      return fail_decode(ctx, OS_TYPE_MISMATCH, "overlay: root str");
    }
  if (base_val != NULL && base_val[0] != '\0')
    {
      if (st != FDT_OPT_OK || strcmp(ov_val, base_val) != 0)
        {
          return fail_decode(ctx, OS_TYPE_MISMATCH, "overlay: identity mismatch");
        }
    }
  return OS_RESULT_OK;
}

static os_result decode_overlay_root_metadata(decode_ctx *ctx,
                                              const fdt_node_ref *root)
{
  static const char *const k_props[] =
  {
    "format-version", "crc32", "is-overlay", "clock-hash",
    "compatible", "board", "part", "architecture"
  };
  static const char *const k_children[] =
  {
    "providers", "base-devices", "devices", "aliases"
  };
  const os_dtb_decoded_meta *bm = ctx->base_meta;
  const uint8_t *ch_data = NULL;
  uint32_t ch_len = 0u;
  bool has_ch;

  OS_TRY(check_allowed_names(ctx, root, false, k_props, ARRAY_COUNT(k_props),
                             "unexpected property in overlay DTB root"));
  OS_TRY(check_allowed_names(ctx, root, true, k_children, ARRAY_COUNT(k_children),
                             "unexpected subnode in overlay DTB root"));

  OS_TRY(check_overlay_root_str_match(ctx, root, "board", bm->board_name));
  OS_TRY(check_overlay_root_str_match(ctx, root, "part", bm->part));
  OS_TRY(check_overlay_root_str_match(ctx, root, "architecture", bm->architecture));

  has_ch = fdt_get_prop(root, "clock-hash", &ch_data, &ch_len);
  if (has_ch && (ch_len != OS_DTB_CLOCK_HASH_BYTES || ch_data == NULL))
    {
      return fail_decode(ctx, OS_TYPE_MISMATCH, "overlay: clock-hash");
    }
  if (bm->has_clock_hash)
    {
      if (!has_ch || memcmp(ch_data, bm->clock_hash, OS_DTB_CLOCK_HASH_BYTES) != 0)
        {
          return fail_decode(ctx, OS_TYPE_MISMATCH, "overlay: clock-hash mismatch");
        }
    }
  return OS_RESULT_OK;
}

static os_result decode_one_memory_window(decode_ctx *ctx, const fdt_node_ref *mw_node,
                                          os_memory_window *wins, uint32_t w)
{
  static const char *const k_props[] =
  {
    "name", "cpu-base", "dma-base", "size",
    "master-mask", "access", "cache-policy", "cache-line-bytes"
  };
  fdt_node_ref witem;
  const char *raw_name = NULL;
  const char *dup_name;
  uint64_t cpu_u64 = 0u;
  uint64_t dma_u64 = 0u;
  uint64_t size_u64 = 0u;
  uint64_t master_mask = 0u;
  uint32_t access = 0u;
  uint32_t cache_policy = 0u;
  uint32_t cache_line = 0u;
  uint32_t prev;
  os_result wres;

  if (!fdt_find_indexed_child(mw_node, w, &witem) || fdt_count_children(&witem) != 0u)
    {
      return fail_decode(ctx, OS_INVALID_ARGUMENT, "memwin: item");
    }
  OS_TRY(check_allowed_names(ctx, &witem, false, k_props, ARRAY_COUNT(k_props),
                             "unexpected property in /memory-windows item"));

  if (!fdt_read_str_prop(&witem, "name", &raw_name) || raw_name[0] == '\0' ||
      !fdt_read_u64_prop(&witem, "cpu-base", &cpu_u64) ||
      !fdt_read_u64_prop(&witem, "dma-base", &dma_u64) ||
      !fdt_read_u64_prop(&witem, "size", &size_u64) ||
      !fdt_read_u64_prop(&witem, "master-mask", &master_mask) ||
      !fdt_read_u32_prop(&witem, "access", &access) ||
      !fdt_read_u32_prop(&witem, "cache-policy", &cache_policy) ||
      !fdt_read_u32_prop(&witem, "cache-line-bytes", &cache_line))
    {
      return fail_decode(ctx, OS_TYPE_MISMATCH, "memwin: prop");
    }

  if (size_u64 == 0u || size_u64 > (uint64_t)SIZE_MAX ||
      cpu_u64 > (uint64_t)UINTPTR_MAX || (size_u64 - 1u) > (uint64_t)UINTPTR_MAX - cpu_u64 ||
      dma_u64 > (uint64_t)UINTPTR_MAX || (size_u64 - 1u) > (uint64_t)UINTPTR_MAX - dma_u64 ||
      access == 0u || access > UINT8_MAX ||
      cache_policy > UINT8_MAX || cache_line > UINT16_MAX)
    {
      return fail_decode(ctx, OS_INVALID_ARGUMENT, "memwin: bounds");
    }

  wres = os_typed_validate_window_policy_fields(
    (uintptr_t)cpu_u64, (size_t)size_u64, (uint8_t)access,
    (uint8_t)cache_policy, cache_line, OS_DOMAIN_PLATFORM);
  if (wres.code != OS_OK)
    {
      return fail_decode(ctx, wres.code, "memwin: policy");
    }

  for (prev = 0u; prev < w; prev++)
    {
      if (os_typed_ascii_ieq(wins[prev].name, raw_name))
        {
          return fail_decode(ctx, OS_CONFIG_CONFLICT, "memwin: dup");
        }
      if (os_typed_spans_overlap(wins[prev].cpu_base, wins[prev].size,
                                 (uintptr_t)cpu_u64, (size_t)size_u64))
        {
          return fail_decode(ctx, OS_CONFIG_CONFLICT, "memwin: overlap");
        }
    }

  dup_name = arena_strdup(ctx, raw_name);
  if (dup_name == NULL) return fail_decode(ctx, OS_NO_MEMORY, "arena: full");

  wins[w].name = dup_name;
  wins[w].cpu_base = (uintptr_t)cpu_u64;
  wins[w].dma_base = (uintptr_t)dma_u64;
  wins[w].size = (size_t)size_u64;
  wins[w].master_mask = master_mask;
  wins[w].access = (uint8_t)access;
  wins[w].cache_policy = (uint8_t)cache_policy;
  wins[w].cache_line_bytes = (uint16_t)cache_line;
  return OS_RESULT_OK;
}

static os_result decode_memory_windows_node(decode_ctx *ctx, const fdt_node_ref *root,
                                            os_dtb_decoded_meta *out_meta)
{
  fdt_node_ref mw_node;
  uint32_t win_count = 0u;
  os_memory_window *wins = NULL;
  uint32_t w;

  ctx->memory_windows = ctx->boot_desc->memory_windows;
  ctx->memory_window_count = ctx->boot_desc->memory_window_count;
  if (out_meta != NULL)
    {
      out_meta->memory_windows = ctx->memory_windows;
      out_meta->memory_window_count = ctx->memory_window_count;
    }

  if (!fdt_find_child(root, "memory-windows", &mw_node)) return OS_RESULT_OK;

  OS_TRY(fdt_read_counted_children(ctx, &mw_node, &win_count, OS_INVALID_ARGUMENT,
                                   "unexpected property in /memory-windows",
                                   "missing or mismatched /memory-windows count"));

  if (win_count > 0u)
    {
      if ((size_t)win_count > SIZE_MAX / sizeof(os_memory_window))
        {
          return fail_decode(ctx, OS_NO_MEMORY, "memwin: size");
        }
      wins = (os_memory_window *)arena_alloc(
        ctx, (size_t)win_count * sizeof(os_memory_window), _Alignof(os_memory_window));
      if (wins == NULL)
        {
          return fail_decode(ctx, OS_NO_MEMORY, "arena: full");
        }
      for (w = 0u; w < win_count; w++)
        {
          OS_TRY(decode_one_memory_window(ctx, &mw_node, wins, w));
        }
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

/* Stages 1..5: /providers, /devices (Pass 1 & 2), /aliases, /chosen */

static os_result decode_providers_node(decode_ctx *ctx, const fdt_node_ref *root)
{
  static const char *const k_props[] = { "phandle", "symbol", "resource-kind", "kind" };
  const os_platform_boot_desc *bd = ctx->boot_desc;
  fdt_node_ref providers_node;
  fdt_node_ref child;
  const char *child_name = NULL;
  uint32_t declared = 0u;
  uint32_t cursor = 0u;
  void *tmp = NULL;

  if (!fdt_find_child(root, "providers", &providers_node))
    {
      return fail_decode(ctx, OS_INVALID_ARGUMENT, "dtb: /providers");
    }
  OS_TRY(fdt_read_counted_children(ctx, &providers_node, &declared, OS_INVALID_ARGUMENT,
                                   "unexpected property in /providers",
                                   "missing or mismatched /providers count"));
  OS_TRY(dtb_alloc_array(ctx, declared, sizeof(decoded_provider_slot), &tmp, "providers OOM"));
  ctx->providers = (decoded_provider_slot *)tmp;

  while (fdt_next_child(&providers_node, &cursor, &child, &child_name))
    {
      uint32_t ph = 0u;
      uint32_t kind = 0u;
      const char *sym = NULL;
      const os_provider_entry *matched = NULL;
      uint32_t p;

      if (fdt_count_children(&child) != 0u)
        {
          return fail_decode(ctx, OS_TYPE_MISMATCH, "prov: subnode");
        }
      OS_TRY(check_allowed_names(ctx, &child, false, k_props, ARRAY_COUNT(k_props),
                                 "unexpected property in /providers entry"));

      if (!fdt_read_u32_prop(&child, "phandle", &ph) || ph == 0u ||
          !fdt_read_str_prop(&child, "symbol", &sym) || strcmp(sym, child_name) != 0 ||
          !fdt_read_u32_prop(&child, "kind", &kind))
        {
          return fail_decode(ctx, OS_INVALID_ARGUMENT, "prov: bad");
        }

      {
        const char *rk_str = NULL;
        fdt_opt_status rk_st = fdt_read_opt_str_prop(&child, "resource-kind", &rk_str);
        if (rk_st != FDT_OPT_ABSENT)
          {
            const char *expect = resource_kind_name(kind);
            if (rk_st == FDT_OPT_INVALID || expect == NULL || strcmp(rk_str, expect) != 0)
              {
                return fail_decode(ctx, OS_TYPE_MISMATCH, "prov: kind");
              }
          }
      }

      if (resolve_provider_phandle(ctx, ph) != NULL ||
          resolve_device_phandle_ex(ctx, ph, NULL, NULL) != NULL)
        {
          return fail_decode(ctx, OS_CONFIG_CONFLICT, "prov: dup ph");
        }

      for (p = 0u; p < bd->provider_count; p++)
        {
          if (bd->providers[p].symbol != NULL && strcmp(bd->providers[p].symbol, sym) == 0)
            {
              matched = &bd->providers[p];
              break;
            }
        }

      if (matched == NULL || matched->provider == NULL)
        {
          return fail_decode(ctx, OS_NOT_FOUND, "prov: missing");
        }
      if ((uint32_t)matched->provider->kind != kind)
        {
          return fail_decode(ctx, OS_TYPE_MISMATCH, "prov: kind");
        }

      ctx->providers[ctx->provider_count].phandle = ph;
      ctx->providers[ctx->provider_count].entry = matched;
      ctx->provider_count++;
    }
  return OS_RESULT_OK;
}

static const os_device_desc *find_base_device_by_name(const decode_ctx *ctx,
                                                      const char *name)
{
  uint32_t b;

  if (ctx->boot_desc == NULL || ctx->boot_desc->devices == NULL ||
      ctx->base_meta == NULL)
    {
      return NULL;
    }

  for (b = 0u; b < ctx->base_meta->device_count; b++)
    {
      const os_device_desc *bdev = &ctx->boot_desc->devices[b];
      if (bdev->name != NULL && strcmp(bdev->name, name) == 0)
        {
          return bdev;
        }
    }
  return NULL;
}

static os_result decode_base_devices_node(decode_ctx *ctx, const fdt_node_ref *root)
{
  static const char *const k_props[] = { "phandle", "family", "compatible" };
  fdt_node_ref bd_node;
  fdt_node_ref child;
  const char *child_name = NULL;
  uint32_t declared = 0u;
  uint32_t cursor = 0u;
  void *tmp = NULL;

  if (!fdt_find_child(root, "base-devices", &bd_node))
    {
      return OS_RESULT_OK;
    }

  OS_TRY(fdt_read_counted_children(ctx, &bd_node, &declared, OS_INVALID_ARGUMENT,
                                   "unexpected property in /base-devices",
                                   "missing or mismatched /base-devices count"));
  OS_TRY(dtb_alloc_array(ctx, declared, sizeof(decoded_base_dev_slot),
                         &tmp, "base-devices OOM"));
  ctx->base_devs = (decoded_base_dev_slot *)tmp;

  while (fdt_next_child(&bd_node, &cursor, &child, &child_name))
    {
      uint32_t ph = 0u;
      const char *fam_str = NULL;
      const char *compat = NULL;
      os_family_kind fam_kind = OS_FAMILY_NONE;
      const os_family_entry *fam_entry = NULL;
      uint32_t fam_idx = UINT32_MAX;
      const os_device_desc *bdev;

      if (fdt_count_children(&child) != 0u)
        {
          return fail_decode(ctx, OS_TYPE_MISMATCH, "base-dev: subnode");
        }
      OS_TRY(check_allowed_names(ctx, &child, false, k_props, ARRAY_COUNT(k_props),
                                 "unexpected property in /base-devices entry"));

      if (!is_valid_c_ident(child_name) ||
          !fdt_read_u32_prop(&child, "phandle", &ph) || ph == 0u ||
          !fdt_read_str_prop(&child, "family", &fam_str) || fam_str[0] == '\0' ||
          !fdt_read_str_prop(&child, "compatible", &compat) || compat[0] == '\0')
        {
          return fail_decode(ctx, OS_INVALID_ARGUMENT, "base-dev: bad");
        }

      if (resolve_provider_phandle(ctx, ph) != NULL ||
          resolve_device_phandle_ex(ctx, ph, NULL, NULL) != NULL)
        {
          return fail_decode(ctx, OS_CONFIG_CONFLICT, "base-dev: dup ph");
        }

      bdev = find_base_device_by_name(ctx, child_name);
      if (bdev == NULL)
        {
          return fail_decode(ctx, OS_NOT_FOUND, "base-dev: missing");
        }
      if (os_device_state_load_acq(bdev) != OS_DEVICE_STATE_READY)
        {
          return fail_decode(ctx, OS_UNAVAILABLE, "base-dev: not ready");
        }
      if (!lookup_family_entry(ctx->boot_desc, fam_str, &fam_kind,
                               &fam_entry, &fam_idx) ||
          bdev->family != fam_kind)
        {
          return fail_decode(ctx, OS_TYPE_MISMATCH, "base-dev: fam");
        }
      if (bdev->compatible == NULL || strcmp(bdev->compatible, compat) != 0)
        {
          return fail_decode(ctx, OS_TYPE_MISMATCH, "base-dev: compat");
        }

      ctx->base_devs[ctx->base_dev_count].phandle = ph;
      ctx->base_devs[ctx->base_dev_count].dev = bdev;
      ctx->base_dev_count++;
    }
  return OS_RESULT_OK;
}

static os_result decode_one_device_identity(decode_ctx *ctx, const fdt_node_ref *child,
                                            const char *child_name)
{
  static const char *const k_props[] =
  {
    "phandle", "compatible", "family", "driver-symbol",
    "init-level", "parent", "family-config", "hw-config"
  };
  static const char *const k_children[] = { "resources", "family-config", "hw-config" };
  const os_platform_boot_desc *bd = ctx->boot_desc;
  uint32_t idx = ctx->device_count;
  os_device_desc *dev = &ctx->dst_devices[idx];
  uint32_t ph = 0u;
  uint32_t init_lvl = 0u;
  const char *compat = NULL;
  const char *fam_str = NULL;
  os_family_kind fam_kind = OS_FAMILY_NONE;
  const os_driver_entry *matched_drv = NULL;
  const os_family_entry *matched_fam = NULL;
  uint32_t d_idx = UINT32_MAX;
  uint32_t f_idx = UINT32_MAX;
  uint32_t d;

  OS_TRY(check_allowed_names(ctx, child, false, k_props, ARRAY_COUNT(k_props),
                             "unexpected property in /devices entry"));
  OS_TRY(check_allowed_names(ctx, child, true, k_children, ARRAY_COUNT(k_children),
                             "unexpected subnode in /devices entry"));

  if (!is_valid_c_ident(child_name) ||
      !fdt_read_u32_prop(child, "phandle", &ph) || ph == 0u ||
      !fdt_read_str_prop(child, "compatible", &compat) || compat[0] == '\0' ||
      !fdt_read_str_prop(child, "family", &fam_str) || fam_str[0] == '\0' ||
      !fdt_read_u32_prop(child, "init-level", &init_lvl) || !valid_init_level(init_lvl))
    {
      return fail_decode(ctx, OS_INVALID_ARGUMENT, "dev: id");
    }

  if (ctx->is_overlay)
    {
      if (init_lvl <= (uint32_t)OS_INIT_LEVEL_SOC_CORE)
        {
          return fail_decode(ctx, OS_TYPE_MISMATCH, "overlay: init-level");
        }
      if (find_base_device_by_name(ctx, child_name) != NULL)
        {
          return fail_decode(ctx, OS_CONFIG_CONFLICT, "overlay: dup base name");
        }
    }

  if (resolve_provider_phandle(ctx, ph) != NULL ||
      resolve_device_phandle_ex(ctx, ph, NULL, NULL) != NULL)
    {
      return fail_decode(ctx, OS_CONFIG_CONFLICT, "dev: dup ph");
    }

  for (d = 0u; d < bd->driver_count; d++)
    {
      if (bd->drivers[d].compatible != NULL && strcmp(bd->drivers[d].compatible, compat) == 0)
        {
          matched_drv = &bd->drivers[d];
          d_idx = d;
          break;
        }
    }

  if (matched_drv == NULL || matched_drv->driver == NULL || matched_drv->driver->probe == NULL)
    {
      return fail_decode(ctx, OS_NOT_FOUND, "dev: drv");
    }

  if (ctx->is_overlay &&
      (matched_drv->driver->flags & OS_DRIVER_FLAG_NO_OVERLAY) != 0u)
    {
      return fail_decode(ctx, OS_TYPE_MISMATCH, "overlay: no-overlay driver");
    }

  {
    const char *drv_sym = NULL;
    fdt_opt_status ds_st = fdt_read_opt_str_prop(child, "driver-symbol", &drv_sym);
    if (ds_st != FDT_OPT_ABSENT &&
        (ds_st == FDT_OPT_INVALID || matched_drv->driver->name == NULL ||
         strcmp(drv_sym, matched_drv->driver->name) != 0))
      {
        return fail_decode(ctx, OS_TYPE_MISMATCH, "dev: drv");
      }
  }

  if (!lookup_family_entry(bd, fam_str, &fam_kind, &matched_fam, &f_idx))
    {
      return fail_decode(ctx, OS_NOT_FOUND, "dev: fam");
    }
  if (matched_drv->family != fam_kind)
    {
      return fail_decode(ctx, OS_TYPE_MISMATCH, "dev: drv/fam");
    }

  if (matched_drv->driver->priv_size > 0u)
    {
      uint8_t *pptr = NULL;
      if (!is_pow2_size(matched_drv->driver->priv_align))
        {
          return fail_decode(ctx, OS_ALIGNMENT_ERROR, "pool: align");
        }
      if (ctx->is_overlay)
        {
          pptr = arena_alloc(ctx, matched_drv->driver->priv_size,
                             matched_drv->driver->priv_align);
          if (pptr == NULL)
            {
              return fail_decode(ctx, OS_NO_MEMORY, "overlay: priv oom");
            }
        }
      else
        {
          OS_TRY(pool_slot_alloc(ctx, matched_drv->priv_pool, matched_drv->priv_pool_cap,
                                 matched_drv->priv_stride, matched_drv->driver->priv_size,
                                 matched_drv->driver->priv_align, &ctx->drv_priv_used[d_idx],
                                 "driver priv_pool capacity exceeded", &pptr));
        }
      dev->drv_priv = (uintptr_t)pptr;
    }

  if (matched_fam != NULL && matched_fam->dev_stride > 0u)
    {
      if (!is_pow2_size((size_t)matched_fam->dev_align))
        {
          return fail_decode(ctx, OS_ALIGNMENT_ERROR, "pool: align");
        }
      if (ctx->is_overlay)
        {
          dev->runtime = arena_alloc(ctx, (size_t)matched_fam->dev_stride,
                                     (size_t)matched_fam->dev_align);
          if (dev->runtime == NULL)
            {
              return fail_decode(ctx, OS_NO_MEMORY, "overlay: runtime oom");
            }
        }
      else
        {
          OS_TRY(pool_slot_alloc(ctx, matched_fam->dev_pool, matched_fam->dev_capacity,
                                 matched_fam->dev_stride, (size_t)matched_fam->dev_stride,
                                 matched_fam->dev_align, &ctx->fam_dev_used[f_idx],
                                 "family dev_pool capacity exceeded", &dev->runtime));
        }
    }

  dev->name = arena_strdup(ctx, child_name);
  dev->compatible = arena_strdup(ctx, compat);
  if (dev->name == NULL || dev->compatible == NULL)
    {
      return fail_decode(ctx, OS_NO_MEMORY, "arena: full");
    }

  dev->family = fam_kind;
  dev->init_level = (os_init_level)init_lvl;
  dev->state = OS_DEVICE_STATE_UNPROBED;
  dev->driver = matched_drv->driver;

  ctx->devices[idx].phandle = ph;
  ctx->devices[idx].node = *child;
  ctx->devices[idx].drv_entry = matched_drv;
  ctx->devices[idx].fam_entry = matched_fam;
  ctx->device_count++;
  return OS_RESULT_OK;
}

static os_result decode_devices_pass1(decode_ctx *ctx, const fdt_node_ref *root)
{
  fdt_node_ref devices_node;
  fdt_node_ref child;
  const char *child_name = NULL;
  uint32_t declared = 0u;
  uint32_t cursor = 0u;
  void *tmp = NULL;

  if (!fdt_find_child(root, "devices", &devices_node))
    {
      return fail_decode(ctx, OS_INVALID_ARGUMENT, "dtb: /devices");
    }
  OS_TRY(fdt_read_counted_children(ctx, &devices_node, &declared, OS_INVALID_ARGUMENT,
                                   "unexpected property in /devices",
                                   "/devices child count != count property"));
  if (ctx->is_overlay)
    {
      if (declared == 0u)
        {
          return fail_decode(ctx, OS_INVALID_ARGUMENT, "overlay: empty /devices");
        }
      if (declared > OS_PLATFORM_OVERLAY_MAX_DEVICES)
        {
          return fail_decode(ctx, OS_NO_MEMORY, "overlay: dev cap");
        }
      OS_TRY(dtb_alloc_array(ctx, declared, sizeof(os_device_desc),
                             &tmp, "overlay devices OOM"));
      ctx->overlay->devices = (os_device_desc *)tmp;
      ctx->overlay->device_count = declared;
      ctx->dst_devices = ctx->overlay->devices;
      ctx->dst_device_cap = declared;
      tmp = NULL;
    }
  else if (declared > ctx->dst_device_cap)
    {
      return fail_decode(ctx, OS_NO_MEMORY, "dev: cap");
    }

  OS_TRY(dtb_alloc_array(ctx, declared, sizeof(decoded_device_slot), &tmp, "devices OOM"));
  ctx->devices = (decoded_device_slot *)tmp;

  while (fdt_next_child(&devices_node, &cursor, &child, &child_name))
    {
      OS_TRY(decode_one_device_identity(ctx, &child, child_name));
    }
  return OS_RESULT_OK;
}

static os_result allocate_overlay_resources_pool(decode_ctx *ctx)
{
  uint32_t total = 0u;
  uint32_t i;
  void *tmp = NULL;

  for (i = 0u; i < ctx->device_count; i++)
    {
      fdt_node_ref res_node;
      uint32_t rcnt = 0u;

      if (!fdt_find_child(&ctx->devices[i].node, "resources", &res_node))
        {
          return fail_decode(ctx, OS_INVALID_ARGUMENT, "res: missing");
        }
      OS_TRY(fdt_read_counted_children(ctx, &res_node, &rcnt, OS_INVALID_ARGUMENT,
                                       "unexpected property in resources node",
                                       "invalid device resources count"));
      if (rcnt > UINT32_MAX - total)
        {
          return fail_decode(ctx, OS_NO_MEMORY, "res: overflow");
        }
      total += rcnt;
    }

  OS_TRY(dtb_alloc_array(ctx, total, sizeof(os_resource), &tmp, "overlay resources OOM"));
  ctx->overlay->resources = (os_resource *)tmp;
  ctx->overlay->resource_count = total;
  ctx->dst_resources = ctx->overlay->resources;
  ctx->dst_resource_cap = total;
  return OS_RESULT_OK;
}

static os_result decode_device_resources(decode_ctx *ctx, const fdt_node_ref *dnode,
                                         os_device_desc *dev)
{
  static const char *const k_props[] = { "provider", "kind", "config" };
  static const char *const k_children[] = { "config" };
  fdt_node_ref res_node;
  uint32_t res_count = 0u;
  uint32_t irq_res_count = 0u;
  uint32_t r;

  if (!fdt_find_child(dnode, "resources", &res_node))
    {
      return fail_decode(ctx, OS_INVALID_ARGUMENT, "res: missing");
    }
  OS_TRY(fdt_read_counted_children(ctx, &res_node, &res_count, OS_INVALID_ARGUMENT,
                                   "unexpected property in resources node",
                                   "invalid device resources count"));
  if (res_count > ctx->dst_resource_cap - ctx->res_used)
    {
      return fail_decode(ctx, OS_NO_MEMORY, "res: cap");
    }

  dev->resources = res_count > 0u ? &ctx->dst_resources[ctx->res_used] : NULL;
  dev->resource_count = res_count;

  for (r = 0u; r < res_count; r++)
    {
      fdt_node_ref ritem;
      uint32_t prov_ph = 0u;
      uint32_t rkind = 0u;
      const os_provider_entry *pe;
      uint8_t *rcfg = NULL;
      os_resource *out_res = &ctx->dst_resources[ctx->res_used++];

      if (!fdt_find_indexed_child(&res_node, r, &ritem))
        {
          return fail_decode(ctx, OS_INVALID_ARGUMENT, "res: item");
        }
      OS_TRY(check_allowed_names(ctx, &ritem, false, k_props, ARRAY_COUNT(k_props),
                                 "unexpected property in resources/item-i"));
      OS_TRY(check_allowed_names(ctx, &ritem, true, k_children, ARRAY_COUNT(k_children),
                                 "unexpected subnode in resources/item-i"));

      if (!fdt_read_u32_prop(&ritem, "provider", &prov_ph) ||
          !fdt_read_u32_prop(&ritem, "kind", &rkind))
        {
          return fail_decode(ctx, OS_INVALID_ARGUMENT, "res: item");
        }

      pe = resolve_provider_phandle(ctx, prov_ph);
      if (pe == NULL || pe->provider == NULL)
        {
          return fail_decode(ctx, OS_NOT_FOUND, "res: prov");
        }
      if ((uint32_t)pe->provider->kind != rkind)
        {
          return fail_decode(ctx, OS_TYPE_MISMATCH, "res: kind");
        }

      OS_TRY(decode_optional_or_struct_node(ctx, &ritem, "config",
                                            pe->provider->config_size, pe->provider->config_align,
                                            pe->cfg_fields, pe->cfg_field_count, &rcfg));
      out_res->kind = pe->provider->kind;
      out_res->provider = pe->provider;
      out_res->config = rcfg;
      out_res->config_size = (uint32_t)pe->provider->config_size;
      if (out_res->kind == OS_RESOURCE_IRQ)
        {
          uint8_t max_irqs = dev->driver != NULL ? dev->driver->max_irqs : 0u;
          irq_res_count++;
          if (irq_res_count > (uint32_t)max_irqs)
            {
              return fail_decode(ctx, OS_CONFIG_CONFLICT, "dtb: irq count");
            }
        }
      if (ctx->is_overlay && out_res->kind == OS_RESOURCE_DMA)
        {
          if (ctx->overlay->dma_resource_count == UINT32_MAX)
            {
              return fail_decode(ctx, OS_NO_MEMORY, "overlay: dma count overflow");
            }
          ctx->overlay->dma_resource_count++;
        }
    }
  return OS_RESULT_OK;
}

static os_result decode_devices_pass2(decode_ctx *ctx)
{
  uint32_t i;

  if (ctx->is_overlay)
    {
      OS_TRY(allocate_overlay_resources_pool(ctx));
    }

  for (i = 0u; i < ctx->device_count; i++)
    {
      os_device_desc *dev = &ctx->dst_devices[i];
      const fdt_node_ref *dnode = &ctx->devices[i].node;
      {
        uint32_t parent_ph = 0u;
        fdt_opt_status pst = fdt_read_opt_u32_prop(dnode, "parent", &parent_ph);
        if (pst != FDT_OPT_ABSENT)
          {
            const os_device_desc *parent_dev;
            bool parent_is_ov = false;
            uint32_t parent_ov_idx = 0u;
            if (pst == FDT_OPT_INVALID)
              {
                return fail_decode(ctx, OS_TYPE_MISMATCH, "parent: ph");
              }
            parent_dev = resolve_device_phandle_ex(ctx, parent_ph,
                                                   &parent_is_ov, &parent_ov_idx);
            if (parent_dev == NULL)
              {
                return fail_decode(ctx, OS_NOT_FOUND, "parent: ph");
              }
            if (parent_dev == dev)
              {
                return fail_decode(ctx, OS_CONFIG_CONFLICT, "parent: self");
              }
            if (ctx->is_overlay)
              {
                if (parent_is_ov)
                  {
                    if (!overlay_order_precedes(parent_dev, parent_ov_idx, dev, i))
                      {
                        return fail_decode(ctx, OS_CONFIG_CONFLICT, "parent: order");
                      }
                  }
                else
                  {
                    if (parent_dev->init_level > dev->init_level)
                      {
                        return fail_decode(ctx, OS_CONFIG_CONFLICT, "parent: level");
                      }
                    if (is_usb_function_family(dev->family))
                      {
                        return fail_decode(ctx, OS_CONFIG_CONFLICT, "usb: base parent");
                      }
                  }
              }
            dev->parent = parent_dev;
          }
      }
    }

  if (!ctx->is_overlay)
    {
      for (i = 0u; i < ctx->device_count; i++)
        {
          const os_device_desc *dev = &ctx->dst_devices[i];
          const os_device_desc *cur = dev->parent;
          uint32_t hops = 0u;

          if (cur != NULL && cur->init_level > dev->init_level)
            {
              return fail_decode(ctx, OS_CONFIG_CONFLICT, "parent: level");
            }
          while (cur != NULL)
            {
              if (cur == dev || hops >= ctx->device_count)
                {
                  return fail_decode(ctx, OS_CONFIG_CONFLICT, "parent: cycle");
                }
              cur = cur->parent;
              hops++;
            }
        }
    }

  for (i = 0u; i < ctx->device_count; i++)
    {
      os_device_desc *dev = &ctx->dst_devices[i];
      const fdt_node_ref *dnode = &ctx->devices[i].node;
      const os_driver_entry *drv = ctx->devices[i].drv_entry;
      const os_family_entry *fam = ctx->devices[i].fam_entry;

      ctx->cur_dev_idx = i;
      ctx->cur_dev_family = dev->family;
      OS_TRY(decode_device_resources(ctx, dnode, dev));
      OS_TRY(decode_optional_or_struct_node(
        ctx, dnode, "family-config",
        fam != NULL ? fam->family_config_size : 0u,
        fam != NULL ? fam->family_config_align : 0u,
        fam != NULL ? fam->family_fields : NULL,
        fam != NULL ? fam->family_field_count : 0u,
        &dev->family_config));
      OS_TRY(decode_optional_or_struct_node(
        ctx, dnode, "hw-config",
        drv->driver->hw_config_size, drv->driver->hw_config_align,
        drv->hw_fields, drv->hw_field_count, &dev->hw_config));
    }

  ctx->cur_dev_family = OS_FAMILY_NONE;
  return OS_RESULT_OK;
}

static os_result decode_aliases_node(decode_ctx *ctx, const fdt_node_ref *root)
{
  const os_platform_boot_desc *bd = ctx->boot_desc;
  fdt_node_ref aliases_node;
  const uint8_t *alias_data = NULL;
  uint32_t alias_len = 0u;
  uint32_t cursor = 0u;
  uint32_t i;

  if (!fdt_find_child(root, "aliases", &aliases_node) || fdt_count_children(&aliases_node) != 0u)
    {
      return fail_decode(ctx, OS_INVALID_ARGUMENT, "dtb: /aliases");
    }

  while (fdt_next_prop(&aliases_node, &cursor, NULL, &alias_data, &alias_len))
    {
      if (!is_clean_cstring(alias_data, alias_len))
        {
          return fail_decode(ctx, OS_TYPE_MISMATCH, "alias: str");
        }
      if (find_decoded_device(ctx, (const char *)alias_data, NULL) == NULL)
        {
          return fail_decode(ctx, OS_NOT_FOUND, "alias: target");
        }
    }

  for (i = 0u; i < bd->alias_count; i++)
    {
      os_alias_entry *ae = &bd->aliases[i];
      const char *target_name = NULL;

      if (ae->alias == NULL || ae->alias[0] == '\0')
        {
          return fail_decode(ctx, OS_INVALID_ARGUMENT, "alias: empty");
        }
      {
        fdt_opt_status ast = fdt_read_opt_str_prop(&aliases_node, ae->alias, &target_name);
        if (ast != FDT_OPT_ABSENT)
          {
            const os_device_desc *target;
            if (ast == FDT_OPT_INVALID)
              {
                return fail_decode(ctx, OS_TYPE_MISMATCH, "alias: str");
              }
            target = find_decoded_device(ctx, target_name, NULL);
            if (target == NULL) return fail_decode(ctx, OS_NOT_FOUND, "alias: target");
            if (target->family != ae->family)
              {
                return fail_decode(ctx, OS_TYPE_MISMATCH, "alias: fam");
              }
            if (ae->compatible != NULL && ae->compatible[0] != '\0' &&
                (target->compatible == NULL ||
                 strcmp(target->compatible, ae->compatible) != 0))
              {
                return fail_decode(ctx, OS_TYPE_MISMATCH, "alias: compat");
              }
            ae->target = target;
          }
        else if (!ae->optional)
          {
            return fail_decode(ctx, OS_NOT_FOUND, "alias: required");
          }
        else
          {
            ae->target = NULL;
          }
      }
    }
  return OS_RESULT_OK;
}

static os_result decode_chosen_node(decode_ctx *ctx, const fdt_node_ref *root,
                                    os_dtb_decoded_meta *out_meta)
{
  static const char *const k_props[] = { "console", "console-phandle" };
  fdt_node_ref chosen_node;

  if (!fdt_find_child(root, "chosen", &chosen_node) || fdt_count_children(&chosen_node) != 0u)
    {
      return fail_decode(ctx, OS_INVALID_ARGUMENT, "dtb: /chosen");
    }
  OS_TRY(check_allowed_names(ctx, &chosen_node, false, k_props, ARRAY_COUNT(k_props),
                             "unexpected property in /chosen"));

  {
    const char *console_name = NULL;
    fdt_opt_status cst = fdt_read_opt_str_prop(&chosen_node, "console", &console_name);
    if (cst != FDT_OPT_ABSENT)
      {
        const os_device_desc *console_dev;
        const os_family_entry *console_fam;
        uint32_t dev_idx = 0u;
        uint32_t cph = 0u;
        fdt_opt_status ph_st;

        if (cst == FDT_OPT_INVALID)
          {
            return fail_decode(ctx, OS_TYPE_MISMATCH, "chosen: str");
          }
        console_dev = find_decoded_device(ctx, console_name, &dev_idx);
        if (console_dev == NULL)
          {
            return fail_decode(ctx, OS_NOT_FOUND, "chosen: dev");
          }
        ph_st = fdt_read_opt_u32_prop(&chosen_node, "console-phandle", &cph);
        if (ph_st != FDT_OPT_ABSENT &&
            (ph_st == FDT_OPT_INVALID || cph != ctx->devices[dev_idx].phandle))
          {
            return fail_decode(ctx, OS_CONFIG_CONFLICT, "chosen: phandle");
          }
        console_fam = ctx->devices[dev_idx].fam_entry;
        if (console_fam == NULL || (console_fam->flags & OS_FAMILY_FLAG_CONSOLE_CAPABLE) == 0u ||
            console_fam->console_ops == NULL)
          {
            return fail_decode(ctx, OS_TYPE_MISMATCH,
                               "chosen: fam");
          }
        if (out_meta != NULL) out_meta->chosen_console = console_dev;
      }
    else if (fdt_get_prop(&chosen_node, "console-phandle", NULL, NULL))
      {
        return fail_decode(ctx, OS_CONFIG_CONFLICT,
                           "chosen: phandle");
      }
  }
  return OS_RESULT_OK;
}

static os_result dtb_decode_into_pools_impl(decode_ctx *ctx, const uint8_t *blob,
                                            uint32_t blob_bytes,
                                            const os_platform_boot_desc *boot_desc,
                                            os_dtb_decoded_meta *out_meta)
{
  fdt_view view;
  fdt_node_ref root;

  ctx->dst_devices = boot_desc->devices;
  ctx->dst_device_cap = boot_desc->device_capacity;
  ctx->dst_resources = boot_desc->resource_pool;
  ctx->dst_resource_cap = boot_desc->resource_capacity;

  OS_TRY(dtb_validate_boot_desc_pools(ctx, boot_desc));
  OS_TRY(dtb_check_and_open(ctx, blob, blob_bytes, boot_desc->expected_fingerprint,
                            false, NULL, &view, &root));
  OS_TRY(dtb_init_and_reset_pools(ctx, boot_desc));
  OS_TRY(decode_root_metadata(ctx, &root, out_meta));
  OS_TRY(decode_memory_windows_node(ctx, &root, out_meta));
  OS_TRY(decode_providers_node(ctx, &root));
  OS_TRY(decode_devices_pass1(ctx, &root));
  OS_TRY(decode_devices_pass2(ctx));
  OS_TRY(decode_aliases_node(ctx, &root));
  OS_TRY(decode_chosen_node(ctx, &root, out_meta));

  if (out_meta != NULL) out_meta->device_count = ctx->device_count;
  return OS_RESULT_OK;
}

static bool is_valid_alias_name(const char *s)
{
  const unsigned char *p;

  if (s == NULL || s[0] == '\0')
    {
      return false;
    }

  for (p = (const unsigned char *)s; *p != '\0'; p++)
    {
      if (*p < 0x21u || *p > 0x7Eu || *p == (unsigned char)'/')
        {
          return false;
        }
    }

  return true;
}

static os_result decode_overlay_aliases_node(decode_ctx *ctx,
                                             const fdt_node_ref *root)
{
  const os_platform_boot_desc *bd = ctx->boot_desc;
  fdt_node_ref aliases_node;
  uint32_t cursor = 0u;
  uint32_t bind_cnt = 0u;
  uint32_t new_cnt = 0u;
  const char *aname = NULL;
  const uint8_t *adata = NULL;
  uint32_t alen = 0u;
  void *tmp = NULL;

  if (!fdt_find_child(root, "aliases", &aliases_node))
    {
      return OS_RESULT_OK;
    }
  if (fdt_count_children(&aliases_node) != 0u)
    {
      return fail_decode(ctx, OS_INVALID_ARGUMENT, "overlay: /aliases subnode");
    }

  while (fdt_next_prop(&aliases_node, &cursor, &aname, &adata, &alen))
    {
      bool found_base = false;
      uint32_t b;

      if (!is_valid_alias_name(aname))
        {
          return fail_decode(ctx, OS_INVALID_ARGUMENT, "overlay alias: name");
        }
      if (!is_clean_cstring(adata, alen))
        {
          return fail_decode(ctx, OS_TYPE_MISMATCH, "overlay alias: str");
        }
      for (b = 0u; b < bd->alias_count; b++)
        {
          if (bd->aliases[b].alias != NULL &&
              strcmp(bd->aliases[b].alias, aname) == 0)
            {
              found_base = true;
              break;
            }
        }
      if (found_base) bind_cnt++;
      else new_cnt++;
    }

  OS_TRY(dtb_alloc_array(ctx, bind_cnt, sizeof(os_overlay_base_alias_bind),
                         &tmp, "overlay alias binds OOM"));
  ctx->overlay->base_alias_binds = (os_overlay_base_alias_bind *)tmp;
  tmp = NULL;

  OS_TRY(dtb_alloc_array(ctx, new_cnt, sizeof(os_alias_entry),
                         &tmp, "overlay aliases OOM"));
  ctx->overlay->aliases = (os_alias_entry *)tmp;

  cursor = 0u;
  bind_cnt = 0u;
  new_cnt = 0u;
  while (fdt_next_prop(&aliases_node, &cursor, &aname, &adata, &alen))
    {
      const os_device_desc *target = find_decoded_device(
        ctx, (const char *)adata, NULL);
      bool found_base = false;
      uint32_t b;

      if (target == NULL)
        {
          return fail_decode(ctx, OS_NOT_FOUND, "overlay alias: target");
        }

      for (b = 0u; b < bd->alias_count; b++)
        {
          const os_alias_entry *ae = &bd->aliases[b];
          if (ae->alias != NULL && strcmp(ae->alias, aname) == 0)
            {
              if (ae->target != NULL || !ae->optional)
                {
                  return fail_decode(ctx, OS_CONFIG_CONFLICT, "overlay alias: bound");
                }
              if (target->family != ae->family)
                {
                  return fail_decode(ctx, OS_TYPE_MISMATCH, "overlay alias: fam");
                }
              if (ae->compatible != NULL && ae->compatible[0] != '\0' &&
                  (target->compatible == NULL ||
                   strcmp(target->compatible, ae->compatible) != 0))
                {
                  return fail_decode(ctx, OS_TYPE_MISMATCH, "overlay alias: compat");
                }
              ctx->overlay->base_alias_binds[bind_cnt].base_index = b;
              ctx->overlay->base_alias_binds[bind_cnt].target = target;
              bind_cnt++;
              found_base = true;
              break;
            }
        }

      if (!found_base)
        {
          const os_device_desc *other;
          const char *dup_alias;
          os_alias_entry *entry;

          if (find_base_device_by_name(ctx, aname) != NULL)
            {
              return fail_decode(ctx, OS_CONFIG_CONFLICT, "overlay alias: base dev");
            }
          other = find_decoded_device(ctx, aname, NULL);
          if (other != NULL && other != target)
            {
              return fail_decode(ctx, OS_CONFIG_CONFLICT, "overlay alias: dev name");
            }
          dup_alias = arena_strdup(ctx, aname);
          if (dup_alias == NULL)
            {
              return fail_decode(ctx, OS_NO_MEMORY, "overlay: arena oom");
            }
          entry = &ctx->overlay->aliases[new_cnt++];
          entry->alias = dup_alias;
          entry->family = target->family;
          entry->optional = true;
          entry->target = target;
          entry->compatible = (target->family == OS_FAMILY_NONE)
                                ? target->compatible
                                : NULL;
        }
    }

  ctx->overlay->base_alias_bind_count = bind_cnt;
  ctx->overlay->alias_count = new_cnt;
  return OS_RESULT_OK;
}

static os_result validate_overlay_dev_base_alias_collisions(decode_ctx *ctx)
{
  const os_platform_boot_desc *bd = ctx->boot_desc;
  const os_overlay_bundle *ov = ctx->overlay;
  uint32_t i;

  if (bd->aliases == NULL || bd->alias_count == 0u)
    {
      return OS_RESULT_OK;
    }

  for (i = 0u; i < ctx->device_count; i++)
    {
      const os_device_desc *ov_dev = &ctx->dst_devices[i];
      uint32_t b;

      if (ov_dev->name == NULL)
        {
          continue;
        }

      for (b = 0u; b < bd->alias_count; b++)
        {
          const os_alias_entry *ae = &bd->aliases[b];

          if (ae->alias != NULL && strcmp(ae->alias, ov_dev->name) == 0)
            {
              bool self_bound = false;

              if (ae->target == NULL && ov->base_alias_binds != NULL)
                {
                  uint32_t k;

                  for (k = 0u; k < ov->base_alias_bind_count; k++)
                    {
                      if (ov->base_alias_binds[k].base_index == b &&
                          ov->base_alias_binds[k].target == ov_dev)
                        {
                          self_bound = true;
                          break;
                        }
                    }
                }

              if (!self_bound)
                {
                  return fail_decode(ctx, OS_CONFIG_CONFLICT,
                                     "overlay: dev/base alias");
                }
            }
        }
    }

  return OS_RESULT_OK;
}

static bool resource_conflicts_with_device(const os_resource *res,
                                           const os_device_desc *peer)
{
  uint32_t pr;

  if (peer == NULL || peer->resources == NULL)
    {
      return false;
    }
  for (pr = 0u; pr < peer->resource_count; pr++)
    {
      const os_resource *pres = &peer->resources[pr];
      if (pres->provider == res->provider &&
          res->provider->conflicts(res->provider, pres->config, res->config))
        {
          return true;
        }
    }
  return false;
}

static uintptr_t device_exclusive_mmio(const os_device_desc *dev)
{
  if (dev == NULL || dev->driver == NULL ||
      dev->driver->exclusive_mmio_base == NULL)
    {
      return 0u;
    }
  return dev->driver->exclusive_mmio_base(dev->hw_config);
}

static os_result validate_overlay_conflicts(decode_ctx *ctx)
{
  const os_device_desc *base_devs = ctx->boot_desc->devices;
  uint32_t base_cnt = ctx->base_meta->device_count;
  const os_device_desc *ov_devs = ctx->overlay->devices;
  uint32_t ov_cnt = ctx->overlay->device_count;
  uint32_t i;

  /* Layer 3: provider->validate_config and provider->conflicts
   * (intra-device r_a < r_b, cross-overlay j < i, and READY base devices).
   */
  for (i = 0u; i < ov_cnt; i++)
    {
      const os_device_desc *dev = &ov_devs[i];
      uint32_t r;

      for (r = 0u; r < dev->resource_count; r++)
        {
          const os_resource *res = &dev->resources[r];
          uint32_t ra;
          uint32_t j;
          uint32_t b;

          if (res->provider == NULL)
            {
              continue;
            }
          if (res->provider->validate_config != NULL &&
              !res->provider->validate_config(res->provider, res->config))
            {
              return fail_decode(ctx, OS_INVALID_ARGUMENT,
                                 "overlay: invalid provider config");
            }
          if (res->provider->conflicts == NULL)
            {
              continue;
            }

          for (ra = 0u; ra < r; ra++)
            {
              const os_resource *prev = &dev->resources[ra];
              if (prev->provider == res->provider &&
                  res->provider->conflicts(res->provider,
                                           prev->config, res->config))
                {
                  return fail_decode(ctx, OS_CONFIG_CONFLICT,
                                     "overlay: intra-dev resource conflict");
                }
            }

          for (j = 0u; j < i; j++)
            {
              if (resource_conflicts_with_device(res, &ov_devs[j]))
                {
                  return fail_decode(ctx, OS_CONFIG_CONFLICT,
                                     "overlay: resource conflict");
                }
            }

          if (base_devs != NULL)
            {
              for (b = 0u; b < base_cnt; b++)
                {
                  if (os_device_state_load_acq(&base_devs[b]) ==
                        OS_DEVICE_STATE_READY &&
                      resource_conflicts_with_device(res, &base_devs[b]))
                    {
                      return fail_decode(ctx, OS_CONFIG_CONFLICT,
                                         "overlay: base resource conflict");
                    }
                }
            }
        }
    }

  /* Layer 4: cross-driver exclusive MMIO controller base check. */
  for (i = 0u; i < ov_cnt; i++)
    {
      uintptr_t mmio = device_exclusive_mmio(&ov_devs[i]);
      uint32_t j;
      uint32_t b;

      if (mmio == 0u)
        {
          continue;
        }
      for (j = 0u; j < i; j++)
        {
          if (device_exclusive_mmio(&ov_devs[j]) == mmio)
            {
              return fail_decode(ctx, OS_CONFIG_CONFLICT,
                                 "overlay: mmio conflict");
            }
        }
      if (base_devs != NULL)
        {
          for (b = 0u; b < base_cnt; b++)
            {
              if (os_device_state_load_acq(&base_devs[b]) ==
                    OS_DEVICE_STATE_READY &&
                  device_exclusive_mmio(&base_devs[b]) == mmio)
                {
                  return fail_decode(ctx, OS_CONFIG_CONFLICT,
                                     "overlay: base mmio conflict");
                }
            }
        }
    }

  return OS_RESULT_OK;
}

static os_result dtb_decode_overlay_impl(decode_ctx *ctx, const uint8_t *blob,
                                         uint32_t blob_bytes)
{
  fdt_view view;
  fdt_node_ref root;

  ctx->memory_windows = ctx->boot_desc->memory_windows;
  ctx->memory_window_count = ctx->boot_desc->memory_window_count;

  OS_TRY(dtb_check_and_open(ctx, blob, blob_bytes, NULL, true,
                            NULL, &view, &root));
  OS_TRY(decode_overlay_root_metadata(ctx, &root));
  OS_TRY(decode_providers_node(ctx, &root));
  OS_TRY(decode_base_devices_node(ctx, &root));
  OS_TRY(decode_devices_pass1(ctx, &root));
  OS_TRY(decode_devices_pass2(ctx));
  OS_TRY(decode_overlay_aliases_node(ctx, &root));
  OS_TRY(validate_overlay_dev_base_alias_collisions(ctx));
  OS_TRY(validate_overlay_conflicts(ctx));
  return OS_RESULT_OK;
}

void os_overlay_bundle_free(os_overlay_bundle *bundle)
{
  if (bundle == NULL)
    {
      return;
    }

  while (bundle->storage_buf_count > 0u)
    {
      os_overlay_storage_alloc *sb =
        &bundle->storage_bufs[--bundle->storage_buf_count];
      if (sb->ptr == NULL)
        {
          continue;
        }
#ifdef CONFIG_OS_DMA
      if (sb->is_dma_alloc)
        {
          (void)os_dma_free(sb->ptr);
        }
      else
#endif
        {
          os_typed_free_aligned(sb->ptr);
        }
    }

  os_typed_free(bundle->storage_bufs);
  while (bundle->arena_head != NULL)
    {
      overlay_arena_chunk *next = bundle->arena_head->next;
      os_typed_free(bundle->arena_head);
      bundle->arena_head = next;
    }
  os_typed_free(bundle->base_alias_binds);
  os_typed_free(bundle->aliases);
  os_typed_free(bundle->resources);
  os_typed_free(bundle->devices);
  os_typed_free(bundle);
}

os_result os_dtb_decode_overlay(const uint8_t *blob, uint32_t blob_bytes,
                                const os_platform_boot_desc *base_boot_desc,
                                const os_dtb_decoded_meta *base_meta,
                                os_overlay_bundle **out_bundle,
                                char *err_buf, size_t err_cap)
{
  decode_ctx *ctx;
  os_overlay_bundle *bundle;
  os_result res;

  if (err_buf != NULL && err_cap > 0u) err_buf[0] = '\0';
  if (out_bundle != NULL) *out_bundle = NULL;

  if (blob == NULL || base_boot_desc == NULL || base_meta == NULL ||
      out_bundle == NULL)
    {
      if (err_buf != NULL && err_cap > 0u)
        {
          snprintf(err_buf, err_cap, "overlay: null arg");
        }
      return os_plat_res(OS_INVALID_ARGUMENT);
    }

  ctx = (decode_ctx *)os_typed_zalloc(sizeof(decode_ctx));
  bundle = (os_overlay_bundle *)os_typed_zalloc(sizeof(os_overlay_bundle));
  if (ctx == NULL || bundle == NULL)
    {
      os_typed_free(ctx);
      os_typed_free(bundle);
      if (err_buf != NULL && err_cap > 0u)
        {
          snprintf(err_buf, err_cap, "overlay: oom");
        }
      return os_plat_res(OS_NO_MEMORY);
    }

  ctx->is_overlay = true;
  ctx->boot_desc = base_boot_desc;
  ctx->base_meta = base_meta;
  ctx->overlay = bundle;
  ctx->err_buf = err_buf;
  ctx->err_cap = err_cap;

  res = dtb_decode_overlay_impl(ctx, blob, blob_bytes);

  os_typed_free(ctx->devices);
  os_typed_free(ctx->base_devs);
  os_typed_free(ctx->providers);
  os_typed_free(ctx);

  if (res.code != OS_OK)
    {
      os_overlay_bundle_free(bundle);
      return res;
    }

  *out_bundle = bundle;
  return OS_RESULT_OK;
}

os_result os_dtb_decode_into_pools(const uint8_t *blob, uint32_t blob_bytes,
                                   const os_platform_boot_desc *boot_desc,
                                   os_dtb_decoded_meta *out_meta,
                                   char *err_buf, size_t err_cap)
{
  decode_ctx *ctx;
  os_result res;

  if (err_buf != NULL && err_cap > 0u) err_buf[0] = '\0';
  if (out_meta != NULL) memset(out_meta, 0, sizeof(*out_meta));

  if (blob == NULL || boot_desc == NULL)
    {
      if (err_buf != NULL && err_cap > 0u) snprintf(err_buf, err_cap, "dtb: null arg");
      return os_plat_res(OS_INVALID_ARGUMENT);
    }

  ctx = (decode_ctx *)os_typed_zalloc(sizeof(decode_ctx));
  if (ctx == NULL)
    {
      if (err_buf != NULL && err_cap > 0u)
        {
          snprintf(err_buf, err_cap, "dtb: oom");
        }
      return os_plat_res(OS_NO_MEMORY);
    }

  ctx->boot_desc = boot_desc;
  ctx->err_buf = err_buf;
  ctx->err_cap = err_cap;

  res = dtb_decode_into_pools_impl(ctx, blob, blob_bytes, boot_desc, out_meta);

  os_typed_free(ctx->devices);
  os_typed_free(ctx->providers);
  os_typed_free(ctx->storage_used);
  os_typed_free(ctx->drv_priv_used);
  os_typed_free(ctx->fam_dev_used);
  os_typed_free(ctx);
  return res;
}
