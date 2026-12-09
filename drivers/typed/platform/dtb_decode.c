#include "dtb_decode.h"

#include <drivers/typed/core/internal.h>

#ifndef __NuttX__
#  include <stdatomic.h>
#endif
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

typedef struct decoded_device_slot
{
  uint32_t               phandle;
  fdt_node_ref           node;
  const os_driver_entry *drv_entry;
  const os_family_entry *fam_entry;
} decoded_device_slot;

typedef struct decode_ctx
{
  const os_platform_boot_desc *boot_desc;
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
  decoded_device_slot         *devices;
  uint32_t                     device_count;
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

#ifndef __NuttX__
static _Atomic uint32_t g_dtb_crc32_calls;

uint32_t os_dtb_host_crc32_call_count(void)
{
  return atomic_load_explicit(&g_dtb_crc32_calls, memory_order_relaxed);
}
#endif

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

#ifndef __NuttX__
  atomic_fetch_add_explicit(&g_dtb_crc32_calls, 1u, memory_order_relaxed);
#endif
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

static bool fdt_read_u32_prop(const fdt_node_ref *node, const char *name, uint32_t *out_val)
{
  const uint8_t *data = NULL;
  uint32_t len = 0u;
  if (!fdt_get_prop(node, name, &data, &len) || len != 4u) return false;
  *out_val = read_be32(data);
  return true;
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
      return fail_decode(ctx, OS_INVALID_ARGUMENT, "FDT smaller than 40B or address wraps");
    }
  if (read_be32(fdt + 0x00u) != OS_DTB_FDT_MAGIC || read_be32(fdt + 0x04u) != fdt_size)
    {
      return fail_decode(ctx, OS_INVALID_ARGUMENT, "invalid FDT header magic/size");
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
  if (!rsv_ok) return fail_decode(ctx, OS_INVALID_ARGUMENT, "unterminated FDT mem_rsvmap");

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
  return OS_RESULT_OK;
}

static os_result fdt_validate_begin_node(decode_ctx *ctx, const fdt_view *v,
                                         uint32_t *io_pos, uint32_t tok_pos,
                                         fdt_walk_state *st)
{
  uint32_t pos = *io_pos;
  uint32_t start = pos;
  uint32_t nlen;
  uint64_t padded;
  const char *raw_name;

  while (pos < v->struct_size && v->struct_blk[pos] != 0u) pos++;
  if (pos >= v->struct_size)
    {
      return fail_decode(ctx, OS_INVALID_ARGUMENT, "unterminated FDT node name");
    }

  nlen = pos - start;
  raw_name = (const char *)(v->struct_blk + start);
  if (!valid_utf8(v->struct_blk + start, nlen))
    {
      return fail_decode(ctx, OS_INVALID_ARGUMENT, "invalid UTF-8 in FDT node name");
    }

  padded = ((uint64_t)pos + 4ULL) & ~3ULL;
  if (padded > (uint64_t)v->struct_size)
    {
      return fail_decode(ctx, OS_INVALID_ARGUMENT, "FDT node name padding out of bounds");
    }
  pos = (uint32_t)padded;

  if (++st->total_nodes > OS_FDT_MAX_NODES)
    {
      return fail_decode(ctx, OS_NO_MEMORY, "FDT node count exceeds safety limit");
    }

  if (st->depth == 0u)
    {
      if (st->seen_root || nlen != 0u)
        {
          return fail_decode(ctx, OS_INVALID_ARGUMENT, "invalid FDT root node");
        }
      st->seen_root = true;
      st->root_body = pos;
    }
  else
    {
      if (nlen == 0u || st->depth >= OS_FDT_MAX_DEPTH || memchr(raw_name, '/', nlen) != NULL)
        {
          return fail_decode(ctx, OS_INVALID_ARGUMENT, "invalid FDT child node name/depth");
        }
      if (fdt_has_entry_before(v, st->stack_body[st->depth - 1u], tok_pos,
                               FDT_BEGIN_NODE, raw_name))
        {
          return fail_decode(ctx, OS_CONFIG_CONFLICT, "duplicate FDT child node");
        }
    }

  st->stack_body[st->depth] = pos;
  st->prop_counts[st->depth] = 0u;
  st->depth++;
  *io_pos = pos;
  return OS_RESULT_OK;
}

static os_result fdt_validate_prop(decode_ctx *ctx, const fdt_view *v,
                                   uint32_t *io_pos, uint32_t tok_pos,
                                   fdt_walk_state *st)
{
  uint32_t pos = *io_pos;
  uint32_t prop_len;
  uint32_t nameoff;
  uint32_t s_end;
  uint64_t end_u64;
  uint64_t padded;

  if (st->depth == 0u || (v->struct_size - pos) < 8u)
    {
      return fail_decode(ctx, OS_INVALID_ARGUMENT, "invalid FDT_PROP header");
    }

  prop_len = read_be32(v->struct_blk + pos);
  nameoff = read_be32(v->struct_blk + pos + 4u);
  pos += 8u;
  end_u64 = (uint64_t)pos + (uint64_t)prop_len;
  padded = (end_u64 + 3ULL) & ~3ULL;
  if (end_u64 > (uint64_t)v->struct_size || nameoff >= v->strings_size)
    {
      return fail_decode(ctx, OS_INVALID_ARGUMENT, "FDT_PROP out of bounds");
    }

  s_end = nameoff;
  while (s_end < v->strings_size && v->strings_blk[s_end] != 0u) s_end++;
  if (s_end >= v->strings_size || s_end == nameoff ||
      !valid_utf8(v->strings_blk + nameoff, s_end - nameoff))
    {
      return fail_decode(ctx, OS_INVALID_ARGUMENT, "invalid FDT_PROP name");
    }

  if (st->prop_counts[st->depth - 1u] >= OS_FDT_MAX_PROPS_PER_NODE)
    {
      return fail_decode(ctx, OS_NO_MEMORY, "FDT property count exceeds safety limit");
    }
  st->prop_counts[st->depth - 1u]++;

  if (fdt_has_entry_before(v, st->stack_body[st->depth - 1u], tok_pos,
                           FDT_PROP, (const char *)(v->strings_blk + nameoff)))
    {
      return fail_decode(ctx, OS_CONFIG_CONFLICT, "duplicate FDT property");
    }
  if (padded > (uint64_t)v->struct_size)
    {
      return fail_decode(ctx, OS_INVALID_ARGUMENT, "FDT_PROP padding out of bounds");
    }

  *io_pos = (uint32_t)padded;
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
      uint32_t token;

      if ((out_view->struct_size - pos) < 4u)
        {
          return fail_decode(ctx, OS_INVALID_ARGUMENT, "truncated FDT token");
        }
      token = read_be32(out_view->struct_blk + pos);
      pos += 4u;

      if (token == FDT_BEGIN_NODE)
        {
          OS_TRY(fdt_validate_begin_node(ctx, out_view, &pos, tok_pos, &st));
        }
      else if (token == FDT_END_NODE)
        {
          if (st.depth == 0u) return fail_decode(ctx, OS_INVALID_ARGUMENT, "unmatched FDT_END_NODE");
          st.depth--;
        }
      else if (token == FDT_PROP)
        {
          OS_TRY(fdt_validate_prop(ctx, out_view, &pos, tok_pos, &st));
        }
      else if (token == FDT_END)
        {
          if (st.depth != 0u || pos != out_view->struct_size)
            {
              return fail_decode(ctx, OS_INVALID_ARGUMENT, "invalid FDT_END position");
            }
          ended = true;
          break;
        }
      else if (token != FDT_NOP)
        {
          return fail_decode(ctx, OS_INVALID_ARGUMENT, "unknown FDT token");
        }
    }

  if (!ended || !st.seen_root)
    {
      return fail_decode(ctx, OS_INVALID_ARGUMENT, "missing FDT root or FDT_END");
    }

  out_root->view = out_view;
  out_root->body_pos = st.root_body;
  return OS_RESULT_OK;
}

static os_result dtb_check_and_open(decode_ctx *ctx, const uint8_t *blob, uint32_t max_bytes,
                                    const uint8_t expected_fp[OS_DTB_FINGERPRINT_BYTES],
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

  if (blob == NULL || expected_fp == NULL || max_bytes < 40u ||
      (uintptr_t)blob > UINTPTR_MAX - 39u)
    {
      return fail_decode(ctx, OS_CONFIG_CONFLICT, "DTB buffer smaller than 40-byte FDT header");
    }
  if (read_be32(blob + 0x00u) != OS_DTB_FDT_MAGIC)
    {
      return fail_decode(ctx, OS_CONFIG_CONFLICT, "invalid FDT magic");
    }

  total_size = read_be32(blob + 0x04u);
  if (total_size < 40u || total_size > max_bytes ||
      (uintptr_t)blob > UINTPTR_MAX - (uintptr_t)(total_size - 1u))
    {
      return fail_decode(ctx, OS_CONFIG_CONFLICT, "FDT totalsize out of partition bounds");
    }

  OS_TRY(fdt_validate_and_open(ctx, blob, total_size, out_view, out_root));

  if (!fdt_get_prop(out_root, "crc32", &crc_data, &crc_len) || crc_len != 4u ||
      crc_data == NULL || (uintptr_t)crc_data < (uintptr_t)blob ||
      (size_t)((uintptr_t)crc_data - (uintptr_t)blob) > (size_t)(total_size - 4u))
    {
      return fail_decode(ctx, OS_CONFIG_CONFLICT, "missing or invalid root crc32 property");
    }

  if (crc32_fdt_slot(blob, total_size, (uint32_t)((uintptr_t)crc_data - (uintptr_t)blob)) !=
      read_be32(crc_data))
    {
      return fail_decode(ctx, OS_CONFIG_CONFLICT, "DTB CRC32 mismatch");
    }

  if (!fdt_read_u32_prop(out_root, "format-version", &fmt_ver) ||
      fmt_ver != OS_DTB_FORMAT_VERSION)
    {
      return fail_decode(ctx, OS_CONFIG_CONFLICT, "unsupported DTB format-version");
    }

  if (!fdt_get_prop(out_root, "firmware-fingerprint", &fp_data, &fp_len) ||
      fp_len != OS_DTB_FINGERPRINT_BYTES || fp_data == NULL)
    {
      return fail_decode(ctx, OS_CONFIG_CONFLICT, "missing or invalid root firmware-fingerprint");
    }

  if (memcmp(fp_data, expected_fp, OS_DTB_FINGERPRINT_BYTES) != 0)
    {
      const uint32_t mflags = OS_BOOT_FLAG_FALLBACK_DTB | OS_BOOT_FLAG_FINGERPRINT_MISMATCH;
      os_result r = fail_decode(ctx, OS_CONFIG_CONFLICT, "DTB firmware-fingerprint mismatch");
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
  return dtb_check_and_open(NULL, blob, max_bytes, expected_fingerprint,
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

static uint8_t *arena_alloc(decode_ctx *ctx, size_t size, size_t align)
{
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
      return fail_decode(ctx, OS_ALIGNMENT_ERROR, "pool align is zero or not power of two");
    }
  if (pool == NULL) return fail_decode(ctx, OS_NO_MEMORY, cap_err);
  if ((size_t)stride < zero_size || stride == 0u)
    {
      return fail_decode(ctx, OS_CONFIG_CONFLICT, "pool stride smaller than element size");
    }
  if (req_align > 0u &&
      (((uintptr_t)pool % (uintptr_t)req_align) != 0u ||
       ((size_t)stride % req_align) != 0u))
    {
      return fail_decode(ctx, OS_ALIGNMENT_ERROR, "pool base or stride misaligned");
    }
  if (*io_used >= cap) return fail_decode(ctx, OS_NO_MEMORY, cap_err);

  slot = *io_used;
  if ((size_t)slot > SIZE_MAX / (size_t)stride)
    {
      return fail_decode(ctx, OS_NO_MEMORY, "pool offset overflow");
    }

  off = (size_t)slot * (size_t)stride;
  base_addr = (uintptr_t)pool;
  if (base_addr > UINTPTR_MAX - (uintptr_t)off ||
      (uintptr_t)stride > UINTPTR_MAX - (base_addr + (uintptr_t)off))
    {
      return fail_decode(ctx, OS_NO_MEMORY, "pool address wrap");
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

static os_device_desc *resolve_device_phandle(const decode_ctx *ctx, uint32_t ph)
{
  uint32_t i;
  for (i = 0u; i < ctx->device_count; i++)
    {
      if (ctx->devices[i].phandle == ph) return &ctx->boot_desc->devices[i];
    }
  return NULL;
}

static const os_device_desc *find_decoded_device(const decode_ctx *ctx, const char *name,
                                                 uint32_t *out_index)
{
  uint32_t d;
  for (d = 0u; d < ctx->device_count; d++)
    {
      if (strcmp(ctx->boot_desc->devices[d].name, name) == 0)
        {
          if (out_index != NULL) *out_index = d;
          return &ctx->boot_desc->devices[d];
        }
    }
  return NULL;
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
      return fail_decode(ctx, OS_TYPE_MISMATCH, "CRefStorage must not have subnodes");
    }
  OS_TRY(check_allowed_names(ctx, storage_node, false, k_props, ARRAY_COUNT(k_props),
                             "unexpected property in CRefStorage"));

  if (!fdt_read_str_prop(storage_node, "storage-name", &storage_name) ||
      storage_name[0] == '\0' ||
      !fdt_read_u32_prop(storage_node, "bytes", &bytes) || bytes == 0u ||
      !fdt_read_u32_prop(storage_node, "align", &align))
    {
      return fail_decode(ctx, OS_TYPE_MISMATCH, "malformed CRefStorage properties");
    }

  if (align == 0u) align = 1u;
  if (!is_pow2_size((size_t)align))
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
      bool found = false;
      uint32_t w;
      for (w = 0u; w < ctx->memory_window_count; w++)
        {
          const os_memory_window *win = &ctx->memory_windows[w];
          if (win->name != NULL && os_typed_ascii_ieq(win->name, req_domain))
            {
              if ((win->access & OS_MEMORY_ACCESS_RW) != OS_MEMORY_ACCESS_RW)
                {
                  return fail_decode(ctx, OS_PERMISSION_DENIED,
                                     "CRefStorage domain is not read-write");
                }
              found = true;
              break;
            }
        }
      if (!found)
        {
          return fail_decode(ctx, OS_DMA_UNREACHABLE,
                             "CRefStorage memory-domain missing in memory_windows");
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

  return fail_decode(ctx, OS_NO_MEMORY, "CRefStorage exceeds firmware storage pool capacity");
}

static os_result decode_int32_cell(decode_ctx *ctx, bool is_signed, uint16_t strict_sz,
                                   uint16_t dst_size, const uint8_t *data,
                                   uint32_t len, uint8_t *dst)
{
  uint16_t rerr = strict_sz != 0u ? OS_INVALID_ARGUMENT : OS_TYPE_MISMATCH;
  uint32_t raw;

  if (len != 4u || (strict_sz != 0u && dst_size != strict_sz))
    {
      return fail_decode(ctx, OS_TYPE_MISMATCH, "integer scalar size/length mismatch");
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
          if (raw > UINT8_MAX) return fail_decode(ctx, rerr, "U8 value out of range");
          dst[0] = (uint8_t)raw;
          return OS_RESULT_OK;
        }
      if (dst_size == 2u)
        {
          uint16_t u16 = (uint16_t)raw;
          if (raw > UINT16_MAX) return fail_decode(ctx, rerr, "U16 value out of range");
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
          if (s < INT8_MIN || s > INT8_MAX) return fail_decode(ctx, rerr, "I8 out of range");
          memcpy(dst, &i8, 1u);
          return OS_RESULT_OK;
        }
      if (dst_size == 2u)
        {
          int16_t i16 = (int16_t)s;
          if (s < INT16_MIN || s > INT16_MAX) return fail_decode(ctx, rerr, "I16 out of range");
          memcpy(dst, &i16, 2u);
          return OS_RESULT_OK;
        }
    }

  return fail_decode(ctx, OS_TYPE_MISMATCH, "integer target field size mismatch");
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
          if (len != 8u || dst_size != 8u) return fail_decode(ctx, OS_TYPE_MISMATCH, "64b size mismatch");
          v = read_be64(data);
          memcpy(dst, &v, 8u);
          return OS_RESULT_OK;
        }

      case OS_DTB_FIELD_BOOL:
        {
          uint32_t v;
          bool b;
          if (len != 4u || dst_size != sizeof(bool)) return fail_decode(ctx, OS_TYPE_MISMATCH, "BOOL mismatch");
          v = read_be32(data);
          if (v > 1u) return fail_decode(ctx, OS_INVALID_ARGUMENT, "BOOL value must be 0 or 1");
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
          if (len != 8u || dst_size != expect) return fail_decode(ctx, OS_TYPE_MISMATCH, "SIZE/UINTPTR mismatch");
          v = read_be64(data);
          if (v > limit) return fail_decode(ctx, OS_INVALID_ARGUMENT, "SIZE/UINTPTR overflow");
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
              return fail_decode(ctx, OS_TYPE_MISMATCH, "STR invalid cstring or field size");
            }
          dup_s = arena_strdup(ctx, (const char *)data);
          if (dup_s == NULL) return fail_decode(ctx, OS_NO_MEMORY, "config_arena exhausted copying string");
          memcpy(dst, &dup_s, sizeof(const char *));
          return OS_RESULT_OK;
        }

      case OS_DTB_FIELD_REF_NODE:
        {
          const os_device_desc *target = NULL;
          if (dst_size != sizeof(const os_device_desc *))
            {
              return fail_decode(ctx, OS_TYPE_MISMATCH, "REF_NODE field size mismatch");
            }
          if (len != 0u)
            {
              if (len != 4u) return fail_decode(ctx, OS_TYPE_MISMATCH, "REF_NODE length mismatch");
              target = resolve_device_phandle(ctx, read_be32(data));
              if (target == NULL) return fail_decode(ctx, OS_NOT_FOUND, "REF_NODE target phandle not found");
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
              return fail_decode(ctx, OS_TYPE_MISMATCH, "REF_PROVIDER size/length mismatch");
            }
          pe = resolve_provider_phandle(ctx, read_be32(data));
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

static bool is_array_field_kind(os_dtb_field_kind kind)
{
  return kind == OS_DTB_FIELD_ARRAY || find_scalar_array_spec(kind) != NULL;
}

static uint8_t array_count_match_rank(const char *arr_name, const char *cnt_name,
                                      uint16_t total_arrays)
{
  size_t alen;
  size_t clen;
  size_t slen;

  if (arr_name == NULL || cnt_name == NULL) return 0u;
  if (strcmp(cnt_name, "count") == 0) return total_arrays == 1u ? 1u : 0u;

  clen = strlen(cnt_name);
  if (clen <= 6u || strcmp(cnt_name + (clen - 6u), "_count") != 0) return 0u;

  slen = clen - 6u;
  alen = strlen(arr_name);

  /* Rank 2: exact stem or English plural (-s, -es, -ies/-y) */
  if ((alen == slen && memcmp(arr_name, cnt_name, slen) == 0) ||
      (alen == slen + 1u && memcmp(arr_name, cnt_name, slen) == 0 && arr_name[slen] == 's') ||
      (alen == slen + 2u && memcmp(arr_name, cnt_name, slen) == 0 &&
       strcmp(arr_name + slen, "es") == 0) ||
      (slen >= 1u && cnt_name[slen - 1u] == 'y' && alen == slen + 2u &&
       memcmp(arr_name, cnt_name, slen - 1u) == 0 &&
       strcmp(arr_name + slen - 1u, "ies") == 0))
    {
      return 2u;
    }

  /* Rank 1: single trailing unit token (u8_items <-> u8_count, tx_fifo_words <-> tx_fifo_count) */
  if (alen > slen + 1u && memcmp(arr_name, cnt_name, slen) == 0 &&
      arr_name[slen] == '_' && strchr(arr_name + slen + 1u, '_') == NULL)
    {
      return 1u;
    }
  return 0u;
}

static os_result verify_array_companion_count(decode_ctx *ctx, const fdt_node_ref *node,
                                              const os_dtb_field_desc *fields,
                                              uint16_t field_count, uint16_t arr_idx,
                                              uint32_t decoded_count, uint16_t total_arrays)
{
  const char *arr_name = fields[arr_idx].name;
  uint16_t j;

  for (j = 0u; j < field_count; j++)
    {
      uint8_t rank;
      uint16_t k;
      bool superseded = false;
      uint32_t declared = 0u;

      if (j == arr_idx || fields[j].kind != OS_DTB_FIELD_U32 ||
          fields[j].size != sizeof(uint32_t))
        {
          continue;
        }
      rank = array_count_match_rank(arr_name, fields[j].name, total_arrays);
      if (rank == 0u) continue;
      for (k = 0u; k < field_count; k++)
        {
          if (k != arr_idx && is_array_field_kind(fields[k].kind) &&
              array_count_match_rank(fields[k].name, fields[j].name, total_arrays) > rank)
            {
              superseded = true;
              break;
            }
        }
      if (!superseded && fdt_read_u32_prop(node, fields[j].name, &declared) &&
          declared != decoded_count)
        {
          return fail_decode(ctx, OS_CONFIG_CONFLICT,
                             "ARRAY count field does not match decoded element count");
        }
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
      return fail_decode(ctx, OS_TYPE_MISMATCH, "invalid struct ARRAY schema descriptor");
    }

  OS_TRY(fdt_read_counted_children(ctx, subnode, &arr_count, OS_TYPE_MISMATCH,
                                   "unexpected property in ARRAY subnode",
                                   "ARRAY count invalid or mismatched"));
  if (arr_count == 0u) return fail_decode(ctx, OS_TYPE_MISMATCH, "ARRAY count must be > 0");
  if (arr_count > f->max_count) return fail_decode(ctx, OS_NO_MEMORY, "ARRAY exceeds max_count");
  if ((size_t)arr_count > SIZE_MAX / (size_t)f->elem_size)
    {
      return fail_decode(ctx, OS_NO_MEMORY, "ARRAY byte size overflow");
    }

  arr_buf = arena_alloc(ctx, (size_t)arr_count * (size_t)f->elem_size, 8u);
  if (arr_buf == NULL) return fail_decode(ctx, OS_NO_MEMORY, "config_arena exhausted on ARRAY");

  for (idx = 0u; idx < arr_count; idx++)
    {
      fdt_node_ref item_node;
      if (!fdt_find_indexed_child(subnode, idx, &item_node))
        {
          return fail_decode(ctx, OS_TYPE_MISMATCH, "missing ARRAY item-i subnode");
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
      return fail_decode(ctx, OS_TYPE_MISMATCH, "invalid scalar ARRAY schema descriptor");
    }
  if ((plen % (uint32_t)spec->cell_bytes) != 0u)
    {
      return fail_decode(ctx, OS_TYPE_MISMATCH, "scalar ARRAY byte length misaligned");
    }

  arr_count = plen / (uint32_t)spec->cell_bytes;
  if (arr_count > (uint32_t)f->max_count)
    {
      return fail_decode(ctx, OS_NO_MEMORY, "scalar ARRAY count exceeds max_count");
    }

  if (arr_count > 0u)
    {
      if ((size_t)arr_count > SIZE_MAX / (size_t)spec->elem_size)
        {
          return fail_decode(ctx, OS_NO_MEMORY, "scalar ARRAY byte size overflow");
        }
      arr_buf = arena_alloc(ctx, (size_t)arr_count * (size_t)spec->elem_size,
                            (size_t)spec->elem_align);
      if (arr_buf == NULL)
        {
          return fail_decode(ctx, OS_NO_MEMORY, "config_arena exhausted on scalar ARRAY");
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
                                         uint16_t field_idx, uint16_t total_arrays,
                                         uint8_t *dst, uint32_t depth)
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
      return fail_decode(ctx, OS_CONFIG_CONFLICT, "field present as both property and subnode");
    }

  if (f->kind == OS_DTB_FIELD_STRUCT)
    {
      if (!has_subnode || f->subfields == NULL || f->elem_size != f->size)
        {
          return fail_decode(ctx, OS_TYPE_MISMATCH, "missing or invalid nested CStruct subnode");
        }
      return decode_struct_fields(ctx, &subnode, f->subfields, f->subfield_count,
                                  dst, f->size, depth + 1u);
    }

  if (f->kind == OS_DTB_FIELD_PTR_OR_NULL)
    {
      uint8_t *nested = NULL;
      if (f->size != sizeof(uintptr_t))
        {
          return fail_decode(ctx, OS_CONFIG_CONFLICT, "PTR_OR_NULL field is not pointer-sized");
        }
      if (has_prop)
        {
          if (plen != 0u) return fail_decode(ctx, OS_TYPE_MISMATCH, "PTR_OR_NULL prop not empty");
        }
      else if (has_subnode && f->subfields != NULL && f->elem_size > 0u)
        {
          size_t align = _Alignof(max_align_t) > 8u ? 8u : _Alignof(max_align_t);
          nested = arena_alloc(ctx, f->elem_size, align);
          if (nested == NULL) return fail_decode(ctx, OS_NO_MEMORY, "config_arena exhausted");
          OS_TRY(decode_struct_fields(ctx, &subnode, f->subfields, f->subfield_count,
                                      nested, f->elem_size, depth + 1u));
        }
      else
        {
          return fail_decode(ctx, OS_TYPE_MISMATCH, "invalid or missing PTR_OR_NULL field");
        }
      memcpy(dst, &nested, sizeof(uint8_t *));
      return OS_RESULT_OK;
    }

  if (f->kind == OS_DTB_FIELD_REF_STORAGE)
    {
      uint8_t *slice_ptr = NULL;
      if (f->size != sizeof(uint8_t *))
        {
          return fail_decode(ctx, OS_CONFIG_CONFLICT, "REF_STORAGE field is not pointer-sized");
        }
      if (has_prop)
        {
          if (plen != 0u) return fail_decode(ctx, OS_TYPE_MISMATCH, "REF_STORAGE prop not empty");
        }
      else if (has_subnode)
        {
          OS_TRY(allocate_storage_slice(ctx, &subnode, &slice_ptr));
        }
      else
        {
          return fail_decode(ctx, OS_TYPE_MISMATCH, "missing or invalid REF_STORAGE field");
        }
      memcpy(dst, &slice_ptr, sizeof(uint8_t *));
      return OS_RESULT_OK;
    }

  if (f->kind == OS_DTB_FIELD_ARRAY)
    {
      uint32_t arr_count = 0u;
      if (!has_subnode) return fail_decode(ctx, OS_TYPE_MISMATCH, "missing struct ARRAY subnode");
      OS_TRY(decode_struct_array_field(ctx, &subnode, f, dst, depth, &arr_count));
      return verify_array_companion_count(ctx, struct_node, fields, field_count,
                                          field_idx, arr_count, total_arrays);
    }

  sarr = find_scalar_array_spec(f->kind);
  if (sarr != NULL)
    {
      uint32_t arr_count = 0u;
      if (!has_prop) return fail_decode(ctx, OS_TYPE_MISMATCH, "missing scalar ARRAY property");
      OS_TRY(decode_scalar_array_field(ctx, sarr, f, pdata, plen, dst, &arr_count));
      return verify_array_companion_count(ctx, struct_node, fields, field_count,
                                          field_idx, arr_count, total_arrays);
    }

  if (f->kind == OS_DTB_FIELD_BYTES)
    {
      os_dtb_bytes out_bytes = { NULL, 0u };
      if (!has_prop) return fail_decode(ctx, OS_TYPE_MISMATCH, "missing BYTES property in struct");
      if (f->size != sizeof(os_dtb_bytes))
        {
          return fail_decode(ctx, OS_CONFIG_CONFLICT, "BYTES field size != sizeof(os_dtb_bytes)");
        }
      if (plen > OS_DTB_BYTES_MAX_LEN || (f->max_count > 0u && plen > (uint32_t)f->max_count))
        {
          return fail_decode(ctx, OS_INVALID_ARGUMENT, "BYTES property exceeds limit");
        }
      if (plen > 0u)
        {
          uint8_t *copy_buf = arena_alloc(ctx, (size_t)plen, 4u);
          if (copy_buf == NULL) return fail_decode(ctx, OS_NO_MEMORY, "config_arena exhausted on BYTES");
          memcpy(copy_buf, pdata, (size_t)plen);
          out_bytes.data = copy_buf;
          out_bytes.len = plen;
        }
      memcpy(dst, &out_bytes, sizeof(os_dtb_bytes));
      return OS_RESULT_OK;
    }

  if (!has_prop) return fail_decode(ctx, OS_TYPE_MISMATCH, "missing scalar property in struct");
  return decode_scalar_value(ctx, f->kind, f->size, pdata, plen, dst);
}

static os_result decode_struct_fields(decode_ctx *ctx, const fdt_node_ref *struct_node,
                                      const os_dtb_field_desc *fields, uint16_t field_count,
                                      uint8_t *struct_out, size_t struct_size, uint32_t depth)
{
  uint32_t cursor;
  const char *item_name = NULL;
  uint16_t total_arrays = 0u;
  uint16_t i;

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
          (size_t)f->offset > struct_size || (size_t)f->size > struct_size - (size_t)f->offset)
        {
          return fail_decode(ctx, OS_CONFIG_CONFLICT, "field offset/size exceeds target struct");
        }
      if (is_array_field_kind(f->kind)) total_arrays++;
    }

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
      OS_TRY(decode_one_struct_field(ctx, struct_node, fields, field_count, i,
                                     total_arrays, struct_out + fields[i].offset, depth));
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
      return fail_decode(ctx, OS_CONFIG_CONFLICT, "config node present as both prop and subnode");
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
      return fail_decode(ctx, OS_TYPE_MISMATCH, "unexpected non-empty config for 0-byte schema");
    }

  if (has_prop && plen == 0u && field_count == 0u) return OS_RESULT_OK;
  if (!has_sub) return fail_decode(ctx, OS_TYPE_MISMATCH, "missing required config subnode");

  buf = arena_alloc(ctx, cfg_size, is_pow2_size(cfg_align) ? cfg_align : 8u);
  if (buf == NULL)
    {
      return fail_decode(ctx, OS_NO_MEMORY, "config_arena exhausted allocating config struct");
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
      return fail_decode(ctx, OS_INVALID_ARGUMENT, "invalid boot_desc pool pointers");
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

static os_result decode_root_metadata(decode_ctx *ctx, const fdt_node_ref *root,
                                      os_dtb_decoded_meta *out_meta)
{
  static const char *const k_props[] =
  {
    "format-version", "crc32", "firmware-fingerprint", "compatible",
    "board", "part", "architecture", "is-derived"
  };
  static const char *const k_children[] =
  {
    "memory-windows", "chosen", "aliases", "providers", "devices"
  };
  const char *raw_board = NULL;

  OS_TRY(check_allowed_names(ctx, root, false, k_props, ARRAY_COUNT(k_props),
                             "unexpected property in DTB root node"));
  OS_TRY(check_allowed_names(ctx, root, true, k_children, ARRAY_COUNT(k_children),
                             "unexpected subnode in DTB root node"));

  if (fdt_read_str_prop(root, "board", &raw_board) && raw_board[0] != '\0')
    {
      const char *copied = arena_strdup(ctx, raw_board);
      if (copied == NULL && ctx->arena_cap > 0u)
        {
          return fail_decode(ctx, OS_NO_MEMORY, "config_arena exhausted copying board name");
        }
      if (out_meta != NULL) out_meta->board_name = copied;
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
  uint64_t cur_end;
  uint32_t prev;

  if (!fdt_find_indexed_child(mw_node, w, &witem) || fdt_count_children(&witem) != 0u)
    {
      return fail_decode(ctx, OS_INVALID_ARGUMENT, "missing or invalid /memory-windows item-i");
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
      return fail_decode(ctx, OS_TYPE_MISMATCH, "malformed /memory-windows item properties");
    }

  if (size_u64 == 0u || size_u64 > (uint64_t)SIZE_MAX ||
      cpu_u64 > (uint64_t)UINTPTR_MAX || (size_u64 - 1u) > (uint64_t)UINTPTR_MAX - cpu_u64 ||
      dma_u64 > (uint64_t)UINTPTR_MAX || (size_u64 - 1u) > (uint64_t)UINTPTR_MAX - dma_u64 ||
      access == 0u ||
      (access & ~(uint32_t)(OS_MEMORY_ACCESS_RW | OS_MEMORY_ACCESS_EXECUTE)) != 0u ||
      (cache_policy != OS_CACHE_POLICY_NONE &&
       cache_policy != OS_CACHE_POLICY_WRITE_THROUGH &&
       cache_policy != OS_CACHE_POLICY_WRITE_BACK) ||
      cache_line > UINT16_MAX)
    {
      return fail_decode(ctx, OS_INVALID_ARGUMENT, "/memory-windows item out of bounds");
    }

  if (cache_policy != OS_CACHE_POLICY_NONE)
    {
      if (!is_pow2_size((size_t)cache_line))
        {
          return fail_decode(ctx, OS_ALIGNMENT_ERROR,
                             "/memory-windows cached window requires power-of-2 cache-line");
        }
      if (size_u64 > (uint64_t)UINTPTR_MAX - cpu_u64 ||
          (cpu_u64 + size_u64) > (uint64_t)UINTPTR_MAX - ((uint64_t)cache_line - 1u))
        {
          return fail_decode(ctx, OS_CONFIG_CONFLICT,
                             "/memory-windows cached window overflows cache-line alignment");
        }
    }
  else if (cache_line != 0u && !is_pow2_size((size_t)cache_line))
    {
      return fail_decode(ctx, OS_ALIGNMENT_ERROR, "/memory-windows cache-line not power-of-2");
    }

  cur_end = cpu_u64 + (size_u64 - 1u);
  for (prev = 0u; prev < w; prev++)
    {
      uint64_t prev_start = (uint64_t)wins[prev].cpu_base;
      uint64_t prev_end = prev_start + ((uint64_t)wins[prev].size - 1u);
      if (os_typed_ascii_ieq(wins[prev].name, raw_name))
        {
          return fail_decode(ctx, OS_CONFIG_CONFLICT, "duplicate /memory-windows name");
        }
      if (prev_start <= cur_end && cpu_u64 <= prev_end)
        {
          return fail_decode(ctx, OS_CONFIG_CONFLICT, "overlapping /memory-windows CPU ranges");
        }
    }

  dup_name = arena_strdup(ctx, raw_name);
  if (dup_name == NULL) return fail_decode(ctx, OS_NO_MEMORY, "config_arena exhausted on win name");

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
          return fail_decode(ctx, OS_NO_MEMORY, "/memory-windows byte size overflow");
        }
      wins = (os_memory_window *)arena_alloc(
        ctx, (size_t)win_count * sizeof(os_memory_window), _Alignof(os_memory_window));
      if (wins == NULL)
        {
          return fail_decode(ctx, OS_NO_MEMORY, "config_arena exhausted on /memory-windows");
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
      return fail_decode(ctx, OS_INVALID_ARGUMENT, "missing /providers node");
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
          return fail_decode(ctx, OS_TYPE_MISMATCH, "unexpected subnode in /providers entry");
        }
      OS_TRY(check_allowed_names(ctx, &child, false, k_props, ARRAY_COUNT(k_props),
                                 "unexpected property in /providers entry"));

      if (!fdt_read_u32_prop(&child, "phandle", &ph) || ph == 0u ||
          !fdt_read_str_prop(&child, "symbol", &sym) || strcmp(sym, child_name) != 0 ||
          !fdt_read_u32_prop(&child, "kind", &kind))
        {
          return fail_decode(ctx, OS_INVALID_ARGUMENT, "malformed provider node");
        }

      if (fdt_get_prop(&child, "resource-kind", NULL, NULL))
        {
          const char *rk_str = NULL;
          const char *expect = resource_kind_name(kind);
          if (expect == NULL || !fdt_read_str_prop(&child, "resource-kind", &rk_str) ||
              strcmp(rk_str, expect) != 0)
            {
              return fail_decode(ctx, OS_TYPE_MISMATCH, "provider resource-kind mismatch");
            }
        }

      if (resolve_provider_phandle(ctx, ph) != NULL || resolve_device_phandle(ctx, ph) != NULL)
        {
          return fail_decode(ctx, OS_CONFIG_CONFLICT, "duplicate provider phandle");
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
          return fail_decode(ctx, OS_NOT_FOUND, "provider symbol not registered in firmware");
        }
      if ((uint32_t)matched->provider->kind != kind)
        {
          return fail_decode(ctx, OS_TYPE_MISMATCH, "provider resource kind mismatch");
        }

      ctx->providers[ctx->provider_count].phandle = ph;
      ctx->providers[ctx->provider_count].entry = matched;
      ctx->provider_count++;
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
  os_device_desc *dev = &bd->devices[idx];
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
      return fail_decode(ctx, OS_INVALID_ARGUMENT, "malformed device identity properties");
    }

  if (resolve_provider_phandle(ctx, ph) != NULL || resolve_device_phandle(ctx, ph) != NULL)
    {
      return fail_decode(ctx, OS_CONFIG_CONFLICT, "duplicate device phandle");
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
      return fail_decode(ctx, OS_NOT_FOUND, "device compatible driver not included in firmware");
    }

  if (fdt_get_prop(child, "driver-symbol", NULL, NULL))
    {
      const char *drv_sym = NULL;
      if (!fdt_read_str_prop(child, "driver-symbol", &drv_sym) ||
          matched_drv->driver->name == NULL || strcmp(drv_sym, matched_drv->driver->name) != 0)
        {
          return fail_decode(ctx, OS_TYPE_MISMATCH, "device driver-symbol mismatch");
        }
    }

  if (matched_drv->driver->priv_size > 0u)
    {
      uint8_t *pptr = NULL;
      if (matched_drv->driver->priv_align == 0u)
        {
          return fail_decode(ctx, OS_ALIGNMENT_ERROR, "driver priv_align is zero");
        }
      OS_TRY(pool_slot_alloc(ctx, matched_drv->priv_pool, matched_drv->priv_pool_cap,
                             matched_drv->priv_stride, matched_drv->driver->priv_size,
                             matched_drv->driver->priv_align, &ctx->drv_priv_used[d_idx],
                             "driver priv_pool capacity exceeded", &pptr));
      dev->drv_priv = (uintptr_t)pptr;
    }

  if (!lookup_family_entry(bd, fam_str, &fam_kind, &matched_fam, &f_idx))
    {
      return fail_decode(ctx, OS_NOT_FOUND, "device family not included in firmware");
    }
  if (matched_fam != NULL && matched_fam->dev_stride > 0u)
    {
      OS_TRY(pool_slot_alloc(ctx, matched_fam->dev_pool, matched_fam->dev_capacity,
                             matched_fam->dev_stride, (size_t)matched_fam->dev_stride, 0u,
                             &ctx->fam_dev_used[f_idx],
                             "family dev_pool capacity exceeded", &dev->runtime));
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
      return fail_decode(ctx, OS_INVALID_ARGUMENT, "missing /devices node");
    }
  OS_TRY(fdt_read_counted_children(ctx, &devices_node, &declared, OS_INVALID_ARGUMENT,
                                   "unexpected property in /devices",
                                   "/devices child count != count property"));
  if (declared > ctx->boot_desc->device_capacity)
    {
      return fail_decode(ctx, OS_NO_MEMORY, "DTB device count exceeds firmware device_capacity");
    }

  OS_TRY(dtb_alloc_array(ctx, declared, sizeof(decoded_device_slot), &tmp, "devices OOM"));
  ctx->devices = (decoded_device_slot *)tmp;

  while (fdt_next_child(&devices_node, &cursor, &child, &child_name))
    {
      OS_TRY(decode_one_device_identity(ctx, &child, child_name));
    }
  return OS_RESULT_OK;
}

static os_result decode_device_resources(decode_ctx *ctx, const fdt_node_ref *dnode,
                                         os_device_desc *dev)
{
  static const char *const k_props[] = { "provider", "kind", "config" };
  static const char *const k_children[] = { "config" };
  const os_platform_boot_desc *bd = ctx->boot_desc;
  fdt_node_ref res_node;
  uint32_t res_count = 0u;
  uint32_t r;

  if (!fdt_find_child(dnode, "resources", &res_node))
    {
      return fail_decode(ctx, OS_INVALID_ARGUMENT, "missing device resources node");
    }
  OS_TRY(fdt_read_counted_children(ctx, &res_node, &res_count, OS_INVALID_ARGUMENT,
                                   "unexpected property in resources node",
                                   "invalid device resources count"));
  if (res_count > bd->resource_capacity - ctx->res_used)
    {
      return fail_decode(ctx, OS_NO_MEMORY, "resource_pool capacity exceeded");
    }

  dev->resources = res_count > 0u ? &bd->resource_pool[ctx->res_used] : NULL;
  dev->resource_count = res_count;

  for (r = 0u; r < res_count; r++)
    {
      fdt_node_ref ritem;
      uint32_t prov_ph = 0u;
      uint32_t rkind = 0u;
      const os_provider_entry *pe;
      uint8_t *rcfg = NULL;
      os_resource *out_res = &bd->resource_pool[ctx->res_used++];

      if (!fdt_find_indexed_child(&res_node, r, &ritem))
        {
          return fail_decode(ctx, OS_INVALID_ARGUMENT, "missing resource item-i");
        }
      OS_TRY(check_allowed_names(ctx, &ritem, false, k_props, ARRAY_COUNT(k_props),
                                 "unexpected property in resources/item-i"));
      OS_TRY(check_allowed_names(ctx, &ritem, true, k_children, ARRAY_COUNT(k_children),
                                 "unexpected subnode in resources/item-i"));

      if (!fdt_read_u32_prop(&ritem, "provider", &prov_ph) ||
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

      OS_TRY(decode_optional_or_struct_node(ctx, &ritem, "config",
                                            pe->provider->config_size, pe->provider->config_align,
                                            pe->cfg_fields, pe->cfg_field_count, &rcfg));
      out_res->kind = pe->provider->kind;
      out_res->provider = pe->provider;
      out_res->config = rcfg;
      out_res->config_size = (uint32_t)pe->provider->config_size;
    }
  return OS_RESULT_OK;
}

static os_result decode_devices_pass2(decode_ctx *ctx)
{
  const os_platform_boot_desc *bd = ctx->boot_desc;
  uint32_t i;

  for (i = 0u; i < ctx->device_count; i++)
    {
      os_device_desc *dev = &bd->devices[i];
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

  for (i = 0u; i < ctx->device_count; i++)
    {
      const os_device_desc *dev = &bd->devices[i];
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
              return fail_decode(ctx, OS_CONFIG_CONFLICT, "cycle in device parent phandles");
            }
          cur = cur->parent;
          hops++;
        }
    }

  for (i = 0u; i < ctx->device_count; i++)
    {
      os_device_desc *dev = &bd->devices[i];
      const fdt_node_ref *dnode = &ctx->devices[i].node;
      const os_driver_entry *drv = ctx->devices[i].drv_entry;
      const os_family_entry *fam = ctx->devices[i].fam_entry;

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
      return fail_decode(ctx, OS_INVALID_ARGUMENT, "missing or invalid /aliases node");
    }

  while (fdt_next_prop(&aliases_node, &cursor, NULL, &alias_data, &alias_len))
    {
      if (!is_clean_cstring(alias_data, alias_len))
        {
          return fail_decode(ctx, OS_TYPE_MISMATCH, "non-string alias property");
        }
      if (find_decoded_device(ctx, (const char *)alias_data, NULL) == NULL)
        {
          return fail_decode(ctx, OS_NOT_FOUND, "DTB alias points to unknown device");
        }
    }

  for (i = 0u; i < bd->alias_count; i++)
    {
      os_alias_entry *ae = &bd->aliases[i];
      const char *target_name = NULL;

      if (ae->alias == NULL || ae->alias[0] == '\0')
        {
          return fail_decode(ctx, OS_INVALID_ARGUMENT, "empty alias name in boot_desc");
        }
      if (fdt_get_prop(&aliases_node, ae->alias, NULL, NULL))
        {
          const os_device_desc *target;
          if (!fdt_read_str_prop(&aliases_node, ae->alias, &target_name))
            {
              return fail_decode(ctx, OS_TYPE_MISMATCH, "invalid alias string");
            }
          target = find_decoded_device(ctx, target_name, NULL);
          if (target == NULL) return fail_decode(ctx, OS_NOT_FOUND, "alias target device missing");
          if (target->family != ae->family)
            {
              return fail_decode(ctx, OS_TYPE_MISMATCH, "alias target family mismatch");
            }
          ae->target = target;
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
  return OS_RESULT_OK;
}

static os_result decode_chosen_node(decode_ctx *ctx, const fdt_node_ref *root,
                                    os_dtb_decoded_meta *out_meta)
{
  static const char *const k_props[] = { "console", "console-phandle" };
  fdt_node_ref chosen_node;

  if (!fdt_find_child(root, "chosen", &chosen_node) || fdt_count_children(&chosen_node) != 0u)
    {
      return fail_decode(ctx, OS_INVALID_ARGUMENT, "missing or invalid /chosen node");
    }
  OS_TRY(check_allowed_names(ctx, &chosen_node, false, k_props, ARRAY_COUNT(k_props),
                             "unexpected property in /chosen"));

  if (fdt_get_prop(&chosen_node, "console", NULL, NULL))
    {
      const char *console_name = NULL;
      const os_device_desc *console_dev;
      const os_family_entry *console_fam;
      uint32_t dev_idx = 0u;

      if (!fdt_read_str_prop(&chosen_node, "console", &console_name))
        {
          return fail_decode(ctx, OS_TYPE_MISMATCH, "invalid chosen.console string");
        }
      console_dev = find_decoded_device(ctx, console_name, &dev_idx);
      if (console_dev == NULL)
        {
          return fail_decode(ctx, OS_NOT_FOUND, "chosen.console target device missing");
        }
      if (fdt_get_prop(&chosen_node, "console-phandle", NULL, NULL))
        {
          uint32_t cph = 0u;
          if (!fdt_read_u32_prop(&chosen_node, "console-phandle", &cph) ||
              cph != ctx->devices[dev_idx].phandle)
            {
              return fail_decode(ctx, OS_CONFIG_CONFLICT, "chosen.console-phandle mismatch");
            }
        }
      console_fam = ctx->devices[dev_idx].fam_entry;
      if (console_fam == NULL || (console_fam->flags & OS_FAMILY_FLAG_CONSOLE_CAPABLE) == 0u ||
          console_fam->console_ops == NULL)
        {
          return fail_decode(ctx, OS_TYPE_MISMATCH,
                             "chosen.console target device family is not console-capable");
        }
      if (out_meta != NULL) out_meta->chosen_console = console_dev;
    }
  else if (fdt_get_prop(&chosen_node, "console-phandle", NULL, NULL))
    {
      return fail_decode(ctx, OS_CONFIG_CONFLICT,
                         "chosen.console-phandle present without chosen.console");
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

  OS_TRY(dtb_validate_boot_desc_pools(ctx, boot_desc));
  OS_TRY(dtb_check_and_open(ctx, blob, blob_bytes, boot_desc->expected_fingerprint,
                            NULL, &view, &root));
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
      if (err_buf != NULL && err_cap > 0u) snprintf(err_buf, err_cap, "NULL blob or boot_desc");
      return os_plat_res(OS_INVALID_ARGUMENT);
    }

  ctx = (decode_ctx *)os_typed_zalloc(sizeof(decode_ctx));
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

  os_typed_free(ctx->devices);
  os_typed_free(ctx->providers);
  os_typed_free(ctx->storage_used);
  os_typed_free(ctx->drv_priv_used);
  os_typed_free(ctx->fam_dev_used);
  os_typed_free(ctx);
  return res;
}
