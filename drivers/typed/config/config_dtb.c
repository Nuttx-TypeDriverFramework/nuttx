/* Standard FDT v17 framing and projection-aware input probe.
 *
 * This probe is deliberately separate from LoadStatic: a DTB is not a C
 * aggregate, and a successful probe is not a decoded platform snapshot.
 */
#include <nuttx/typed/platform.h>
#include <nuttx/typed/resource.h>
#include <nuttx/kmalloc.h>
#include <generated/typed/typed_source_projection.h>
#include <generated/typed/product_profile.h>

#include <stdint.h>
#include <stddef.h>
#include <string.h>

#include "internal.h"

#define FDT_MAGIC UINT32_C(0xd00dfeed)
#define FDT_BEGIN_NODE 1u
#define FDT_END_NODE 2u
#define FDT_PROP 3u
#define FDT_NOP 4u
#define FDT_END 9u
#define FDT_HEADER_BYTES 40u
#define FDT_MAX_DEPTH 16u

struct dtb_view
{
  const uint8_t *bytes;
  uint32_t length;
  uint32_t structure;
  uint32_t structure_end;
  uint32_t strings;
  uint32_t strings_end;
};

struct dtb_node
{
  uint32_t name;
  uint32_t name_length;
  uint32_t body;
  uint32_t end;
  uint32_t next;
};

struct dtb_property
{
  const char *name;
  const uint8_t *value;
  uint32_t length;
};

static os_result dtb_result(uint32_t code, uint32_t detail)
{
  os_result result = { code, OS_DOMAIN_PLATFORM, 0, detail };
  return result;
}

static uint32_t dtb_be32(const uint8_t *bytes)
{
  return ((uint32_t)bytes[0] << 24) | ((uint32_t)bytes[1] << 16) |
         ((uint32_t)bytes[2] << 8) | bytes[3];
}

static int dtb_range(uint32_t offset, uint32_t size, uint32_t limit)
{
  return offset <= limit && size <= limit - offset;
}

static uint32_t dtb_align4(uint32_t value)
{
  return (value + 3u) & ~UINT32_C(3);
}

static int dtb_cstring(const uint8_t *bytes, uint32_t first,
                       uint32_t end, uint32_t *length)
{
  uint32_t cursor;
  if (first >= end)
    {
      return 0;
    }

  for (cursor = first; cursor < end; cursor++)
    {
      if (bytes[cursor] == 0)
        {
          *length = cursor - first;
          return 1;
        }
    }

  return 0;
}

static int dtb_property_at(const struct dtb_view *view, uint32_t offset,
                           struct dtb_property *property, uint32_t *next)
{
  uint32_t length;
  uint32_t name_offset;
  uint32_t name_length;
  uint32_t data;
  if (!dtb_range(offset, 12, view->structure_end) ||
      dtb_be32(view->bytes + offset) != FDT_PROP)
    {
      return 0;
    }

  length = dtb_be32(view->bytes + offset + 4);
  name_offset = dtb_be32(view->bytes + offset + 8);
  if (name_offset >= view->strings_end - view->strings ||
      !dtb_cstring(view->bytes, view->strings + name_offset,
                   view->strings_end, &name_length) || name_length == 0 ||
      offset > UINT32_MAX - 12u)
    {
      return 0;
    }

  data = offset + 12;
  if (!dtb_range(data, length, view->structure_end) ||
      data > UINT32_MAX - 3u || length > UINT32_MAX - data - 3u)
    {
      return 0;
    }

  *next = dtb_align4(data + length);
  if (*next > view->structure_end)
    {
      return 0;
    }

  property->name = (const char *)(view->bytes + view->strings + name_offset);
  property->value = view->bytes + data;
  property->length = length;
  return 1;
}

static int dtb_node_at(const struct dtb_view *view, uint32_t offset,
                       uint32_t depth, struct dtb_node *node)
{
  uint32_t cursor;
  uint32_t name_length;
  if (depth > FDT_MAX_DEPTH ||
      !dtb_range(offset, 4, view->structure_end) ||
      dtb_be32(view->bytes + offset) != FDT_BEGIN_NODE ||
      !dtb_cstring(view->bytes, offset + 4, view->structure_end,
                   &name_length) || name_length > UINT32_MAX - offset - 8u)
    {
      return 0;
    }

  node->name = offset + 4;
  node->name_length = name_length;
  node->body = dtb_align4(offset + 5 + name_length);
  if (node->body > view->structure_end)
    {
      return 0;
    }

  cursor = node->body;
  while (dtb_range(cursor, 4, view->structure_end))
    {
      uint32_t token = dtb_be32(view->bytes + cursor);
      if (token == FDT_END_NODE)
        {
          node->end = cursor;
          node->next = cursor + 4;
          return 1;
        }
      else if (token == FDT_PROP)
        {
          struct dtb_property property;
          if (!dtb_property_at(view, cursor, &property, &cursor))
            {
              return 0;
            }
        }
      else if (token == FDT_BEGIN_NODE)
        {
          struct dtb_node child;
          if (!dtb_node_at(view, cursor, depth + 1, &child))
            {
              return 0;
            }

          cursor = child.next;
        }
      else if (token == FDT_NOP)
        {
          cursor += 4;
        }
      else
        {
          return 0;
        }
    }

  return 0;
}

/* Direct children and properties only; nested records are never mistaken for
 * their parent's fields. The caller owns interpretation of each value.
 */
static int dtb_find_property(const struct dtb_view *view,
                             const struct dtb_node *node,
                             const char *name, struct dtb_property *found,
                             uint32_t *matches)
{
  uint32_t cursor = node->body;
  *matches = 0;
  while (cursor < node->end)
    {
      uint32_t token = dtb_be32(view->bytes + cursor);
      if (token == FDT_PROP)
        {
          struct dtb_property property;
          if (!dtb_property_at(view, cursor, &property, &cursor))
            {
              return 0;
            }

          if (strcmp(property.name, name) == 0)
            {
              *found = property;
              (*matches)++;
            }
        }
      else if (token == FDT_BEGIN_NODE)
        {
          struct dtb_node child;
          if (!dtb_node_at(view, cursor, 1, &child))
            {
              return 0;
            }

          cursor = child.next;
        }
      else if (token == FDT_NOP)
        {
          cursor += 4;
        }
      else
        {
          return 0;
        }
    }

  return 1;
}

static int dtb_find_child(const struct dtb_view *view,
                          const struct dtb_node *parent,
                          const char *name, struct dtb_node *found,
                          uint32_t *matches)
{
  uint32_t cursor = parent->body;
  size_t name_length = strlen(name);
  *matches = 0;
  while (cursor < parent->end)
    {
      uint32_t token = dtb_be32(view->bytes + cursor);
      if (token == FDT_BEGIN_NODE)
        {
          struct dtb_node child;
          if (!dtb_node_at(view, cursor, 1, &child))
            {
              return 0;
            }

          if (child.name_length == name_length &&
              memcmp(view->bytes + child.name, name, name_length) == 0)
            {
              *found = child;
              (*matches)++;
            }

          cursor = child.next;
        }
      else if (token == FDT_PROP)
        {
          struct dtb_property property;
          if (!dtb_property_at(view, cursor, &property, &cursor))
            {
              return 0;
            }
        }
      else if (token == FDT_NOP)
        {
          cursor += 4;
        }
      else
        {
          return 0;
        }
    }

  return 1;
}

static int dtb_name_is_entry(const uint8_t *name, uint32_t length,
                             uint32_t index);

static int dtb_entry_at(const struct dtb_view *view,
                        const struct dtb_node *table, uint32_t target,
                        struct dtb_node *out)
{
  uint32_t cursor = table->body;
  uint32_t index = 0;
  while (cursor < table->end)
    {
      if (dtb_be32(view->bytes + cursor) == FDT_NOP)
        {
          cursor += 4;
          continue;
        }

      if (!dtb_node_at(view, cursor, 2, out) ||
          !dtb_name_is_entry(view->bytes + out->name,
                             out->name_length, index))
        {
          return 0;
        }

      if (index == target)
        {
          return 1;
        }

      index++;
      cursor = out->next;
    }

  return 0;
}

static int dtb_header(const uint8_t *bytes, uint32_t length,
                      struct dtb_view *view, struct dtb_node *root)
{
  uint32_t total;
  uint32_t reserve;
  uint32_t cursor;
  if (bytes == NULL || length < FDT_HEADER_BYTES ||
      dtb_be32(bytes) != FDT_MAGIC)
    {
      return 0;
    }

  total = dtb_be32(bytes + 4);
  view->structure = dtb_be32(bytes + 8);
  view->strings = dtb_be32(bytes + 12);
  reserve = dtb_be32(bytes + 16);
  if (total > length || total < FDT_HEADER_BYTES ||
      dtb_be32(bytes + 20) != 17 || dtb_be32(bytes + 24) != 16 ||
      (view->structure & 3u) != 0 || (view->strings & 3u) != 0 ||
      (reserve & 7u) != 0 ||
      !dtb_range(view->structure, dtb_be32(bytes + 36), total) ||
      !dtb_range(view->strings, dtb_be32(bytes + 32), total) ||
      !dtb_range(reserve, 16, total))
    {
      return 0;
    }

  view->bytes = bytes;
  view->length = total;
  view->structure_end = view->structure + dtb_be32(bytes + 36);
  view->strings_end = view->strings + dtb_be32(bytes + 32);
  if ((view->structure < view->strings_end &&
       view->strings < view->structure_end) ||
      (reserve < view->structure_end &&
       view->structure < reserve + 16) ||
      (reserve < view->strings_end &&
       view->strings < reserve + 16))
    {
      return 0;
    }

  /* The first codec version has no independent DT memory reservations. */
  for (cursor = reserve; cursor < reserve + 16; cursor++)
    {
      if (bytes[cursor] != 0)
        {
          return 0;
        }
    }

  if (!dtb_node_at(view, view->structure, 0, root) ||
      root->name_length != 0 ||
      !dtb_range(root->next, 4, view->structure_end) ||
      dtb_be32(bytes + root->next) != FDT_END ||
      root->next + 4 != view->structure_end)
    {
      return 0;
    }

  return 1;
}

static int dtb_utf8(const uint8_t *bytes, uint32_t length);

static int dtb_field_property(const struct os_typed_source_field *field,
                              const struct dtb_property *property)
{
  uint32_t value;
  if (field->value_kind == OS_TYPED_VALUE_UTF8)
    {
      uint32_t i;
      if (property->length < 2 ||
          property->value[property->length - 1] != 0)
        {
          return 0;
        }

      for (i = 0; i + 1 < property->length; i++)
        {
          if (property->value[i] == 0)
            {
              return 0;
            }
        }

      return dtb_utf8(property->value, property->length - 1);
    }

  if (field->value_kind != OS_TYPED_VALUE_UNSIGNED &&
      field->value_kind != OS_TYPED_VALUE_SIGNED &&
      field->value_kind != OS_TYPED_VALUE_BOOL &&
      field->value_kind != OS_TYPED_VALUE_ENUM &&
      field->value_kind != OS_TYPED_VALUE_RUNTIME_ONLY)
    {
      return 0;
    }

  if (field->canonical_width == 8)
    {
      return property->length == 8;
    }

  if (property->length != 4 ||
      (field->canonical_width != 1 && field->canonical_width != 2 &&
       field->canonical_width != 4))
    {
      return 0;
    }

  value = dtb_be32(property->value);
  if (field->value_kind == OS_TYPED_VALUE_BOOL)
    {
      return value <= 1;
    }

  if (field->canonical_width == 1)
    {
      return field->value_kind == OS_TYPED_VALUE_SIGNED ?
             (value <= INT8_MAX || value >= UINT32_C(0xffffff80)) :
             value <= UINT8_MAX;
    }

  if (field->canonical_width == 2)
    {
      return field->value_kind == OS_TYPED_VALUE_SIGNED ?
             (value <= INT16_MAX || value >= UINT32_C(0xffff8000)) :
             value <= UINT16_MAX;
    }

  return 1;
}

static int dtb_utf8(const uint8_t *bytes, uint32_t length)
{
  uint32_t i = 0;
  while (i < length)
    {
      uint32_t code;
      uint32_t more;
      uint8_t first = bytes[i++];
      if (first < 0x80)
        {
          if (first == 0)
            {
              return 0;
            }

          continue;
        }

      if (first >= 0xc2 && first <= 0xdf)
        {
          code = first & 0x1f;
          more = 1;
        }
      else if (first >= 0xe0 && first <= 0xef)
        {
          code = first & 0x0f;
          more = 2;
        }
      else if (first >= 0xf0 && first <= 0xf4)
        {
          code = first & 0x07;
          more = 3;
        }
      else
        {
          return 0;
        }

      if (more > length - i)
        {
          return 0;
        }

      while (more-- != 0)
        {
          uint8_t next = bytes[i++];
          if ((next & 0xc0) != 0x80)
            {
              return 0;
            }

          code = (code << 6) | (next & 0x3f);
        }

      if (code < 0x80 || (code < 0x800 && first >= 0xe0) ||
          (code < 0x10000 && first >= 0xf0) ||
          (code >= 0xd800 && code <= 0xdfff) || code > 0x10ffff)
        {
          return 0;
        }
    }

  return 1;
}

static int dtb_name_is_entry(const uint8_t *name, uint32_t length,
                             uint32_t index)
{
  char digits[11];
  uint32_t count = 0;
  uint32_t i;
  if (length < 7 || memcmp(name, "entry-", 6) != 0)
    {
      return 0;
    }

  do
    {
      digits[count++] = (char)('0' + index % 10u);
      index /= 10u;
    }
  while (index != 0);
  if (length != count + 6)
    {
      return 0;
    }

  for (i = 0; i < count; i++)
    {
      if (name[6 + i] != (uint8_t)digits[count - i - 1])
        {
          return 0;
        }
    }

  return 1;
}

static int dtb_validate_record(const struct dtb_view *view,
                               const struct dtb_node *node,
                               const struct os_typed_source_record *record,
                               uint32_t depth,
                               const struct os_typed_source_catalog_view *catalog);

static int dtb_record_is_wire(const struct os_typed_source_record *record,
                              const char *name)
{
  os_typed_source_key key;
  uint32_t span;
  return os_typed_generated_wire_table(name, &key, &span).code == OS_OK &&
         record->namespace_binding_id == key.namespace_binding_id &&
         record->record_id == key.record_id;
}

static int dtb_validate_list(const struct dtb_view *view,
                             const struct dtb_node *node,
                             const struct os_typed_source_field *field,
                             uint32_t depth,
                             const struct os_typed_source_catalog_view *catalog)
{
  const struct os_typed_source_record *element = NULL;
  uint32_t cursor = node->body;
  uint32_t index = 0;
  if (field->element_record_id != 0)
    {
      os_typed_source_key key = { field->element_namespace_binding_id,
                                  field->element_record_id };
      element = os_typed_source_record_find_in(catalog, key);
      if (element == NULL)
        {
          return 0;
        }
    }

  while (cursor < node->end)
    {
      uint32_t token = dtb_be32(view->bytes + cursor);
      if (token == FDT_NOP)
        {
          cursor += 4;
          continue;
        }

      if (token != FDT_BEGIN_NODE || index == UINT32_MAX)
        {
          return 0;
        }

      struct dtb_node entry;
      if (!dtb_node_at(view, cursor, depth + 1, &entry) ||
          !dtb_name_is_entry(view->bytes + entry.name,
                             entry.name_length, index))
        {
          return 0;
        }

      if (element != NULL)
        {
          if (!dtb_validate_record(view, &entry, element, depth + 1,
                                   catalog))
            {
              return 0;
            }
        }
      else
        {
          struct dtb_property primitive;
          uint32_t matches;
          uint32_t primitive_cursor;
          if (field->element_dtb_property == NULL ||
              !dtb_find_property(view, &entry,
                                 field->element_dtb_property,
                                 &primitive, &matches) || matches != 1 ||
              primitive.length != (field->element_size == 8 ? 8u : 4u))
            {
              return 0;
            }

          primitive_cursor = entry.body;
          while (primitive_cursor < entry.end)
            {
              struct dtb_property actual;
              if (dtb_be32(view->bytes + primitive_cursor) == FDT_NOP)
                {
                  primitive_cursor += 4;
                  continue;
                }

              if (!dtb_property_at(view, primitive_cursor, &actual,
                                   &primitive_cursor) ||
                  strcmp(actual.name, field->element_dtb_property) != 0)
                {
                  return 0;
                }
            }
        }

      index++;
      cursor = entry.next;
    }

  return index != 0 &&
         (field->maximum_count == 0 || index <= field->maximum_count);
}

static int dtb_validate_record(const struct dtb_view *view,
                               const struct dtb_node *node,
                               const struct os_typed_source_record *record,
                               uint32_t depth,
                               const struct os_typed_source_catalog_view *catalog)
{
  uint32_t i;
  if (record == NULL || depth > FDT_MAX_DEPTH ||
      (record->field_count != 0 &&
       os_typed_source_field_at(catalog, record,
                                record->field_count - 1) == NULL))
    {
      return 0;
    }

  for (i = 0; i < record->field_count; i++)
    {
      const struct os_typed_source_field *field =
          os_typed_source_field_at(catalog, record, i);
      struct dtb_property property;
      uint32_t matches;
      if (field->dtb_mode == OS_TYPED_DTB_ABI)
        {
          if (!dtb_find_property(view, node, "schema-major", &property,
                                 &matches) || matches != 1 ||
              property.length != 4 || dtb_be32(property.value) != 1 ||
              !dtb_find_property(view, node, "schema-minor", &property,
                                 &matches) || matches != 1 ||
              property.length != 4 || dtb_be32(property.value) != 0)
            {
              return 0;
            }
        }
      else if (field->dtb_mode == OS_TYPED_DTB_PROPERTY)
        {
          if (field->dtb_property == NULL ||
              !dtb_find_property(view, node, field->dtb_property,
                                 &property, &matches) || matches > 1 ||
              (matches == 0 &&
               (field->flags & OS_TYPED_FIELD_REQUIRED) != 0) ||
              (matches == 1 && !dtb_field_property(field, &property)))
            {
              return 0;
            }
        }
      else if (field->dtb_mode == OS_TYPED_DTB_NODE)
        {
          uint32_t cursor = node->body;
          uint32_t found = 0;
          if (field->dtb_property == NULL)
            {
              return 0;
            }

          while (cursor < node->end)
            {
              uint32_t token = dtb_be32(view->bytes + cursor);
              if (token == FDT_BEGIN_NODE)
                {
                  struct dtb_node child;
                  if (!dtb_node_at(view, cursor, depth + 1, &child))
                    {
                      return 0;
                    }

                  if (strlen(field->dtb_property) == child.name_length &&
                      memcmp(view->bytes + child.name, field->dtb_property,
                             child.name_length) == 0)
                    {
                      const struct os_typed_source_record *nested;
                      found++;
                      os_typed_source_key key =
                          { field->element_namespace_binding_id,
                            field->element_record_id };
                      nested = os_typed_source_record_find_in(catalog, key);
                      if (field->value_kind == OS_TYPED_VALUE_LIST ?
                          !dtb_validate_list(view, &child, field,
                                             depth + 1, catalog) :
                          !dtb_validate_record(view, &child, nested,
                                               depth + 1, catalog))
                        {
                          return 0;
                        }
                    }

                  cursor = child.next;
                }
              else if (token == FDT_PROP)
                {
                  struct dtb_property ignored;
                  if (!dtb_property_at(view, cursor, &ignored, &cursor))
                    {
                      return 0;
                    }
                }
              else if (token == FDT_NOP)
                {
                  cursor += 4;
                }
              else
                {
                  return 0;
                }
            }

          if (found > 1 || (found == 0 &&
              (field->flags & OS_TYPED_FIELD_REQUIRED) != 0))
            {
              return 0;
            }
        }
      else if (field->dtb_mode != OS_TYPED_DTB_DERIVED)
        {
          return 0;
        }
    }

  {
    uint32_t cursor = node->body;
    while (cursor < node->end)
      {
        uint32_t token = dtb_be32(view->bytes + cursor);
        const char *name;
        uint32_t name_length;
        int known = 0;
        if (token == FDT_NOP)
          {
            cursor += 4;
            continue;
          }

        if (token == FDT_PROP)
          {
            struct dtb_property property;
            if (!dtb_property_at(view, cursor, &property, &cursor))
              {
                return 0;
              }

            name = property.name;
            name_length = (uint32_t)strlen(name);
            if ((strcmp(name, "schema-major") == 0 ||
                 strcmp(name, "schema-minor") == 0) &&
                record->field_count != 0 &&
                os_typed_source_field_at(catalog, record, 0)->dtb_mode ==
                    OS_TYPED_DTB_ABI)
              {
                known = 1;
              }

            if (dtb_record_is_wire(record, "description") &&
                strcmp(name, "compatible") == 0)
              {
                known = 1;
              }
          }
        else if (token == FDT_BEGIN_NODE)
          {
            struct dtb_node child;
            if (!dtb_node_at(view, cursor, depth + 1, &child))
              {
                return 0;
              }

            name = (const char *)(view->bytes + child.name);
            name_length = child.name_length;
            if (strcmp(name, "options") == 0 &&
                (dtb_record_is_wire(record, "defaults") ||
                 dtb_record_is_wire(record, "resources")))
              {
                known = 1;
              }

            cursor = child.next;
          }
        else
          {
            return 0;
          }

        for (i = 0; i < record->field_count; i++)
          {
            const struct os_typed_source_field *field =
                os_typed_source_field_at(catalog, record, i);
            if (field->dtb_property != NULL &&
                strlen(field->dtb_property) == name_length &&
                memcmp(field->dtb_property, name, name_length) == 0 &&
                field->dtb_mode ==
                    (token == FDT_PROP ? OS_TYPED_DTB_PROPERTY :
                                         OS_TYPED_DTB_NODE))
              {
                known = 1;
              }
          }

        if (!known)
          {
            return 0;
          }
      }
  }

  return 1;
}

/* Stage-one probe used by the subsequent canonical decoder. It intentionally
 * exposes no snapshot and cannot turn parsed bytes into an OS_OK LoadDtb.
 */
static os_result os_typed_config_dtb_probe(const uint8_t *bytes,
                                           uint32_t length)
{
  struct dtb_view view;
  struct dtb_node root;
  struct dtb_property property;
  const struct os_typed_source_catalog_view *catalog =
      os_typed_source_core_catalog();
  os_typed_source_key root_key;
  uint32_t span_offset;
  uint32_t matches;
  if (!dtb_header(bytes, length, &view, &root))
    {
      return dtb_result(OS_INVALID_ARGUMENT, 1);
    }

  if (os_typed_generated_wire_table("description", &root_key,
                                     &span_offset).code != OS_OK ||
      span_offset != 0 ||
      os_typed_source_record_find_in(catalog, root_key) == NULL ||
      !dtb_find_property(&view, &root, "compatible", &property, &matches) ||
      matches != 1 || property.length != sizeof("nuttx,typed-platform-v1") ||
      memcmp(property.value, "nuttx,typed-platform-v1",
             sizeof("nuttx,typed-platform-v1")) != 0 ||
      !dtb_find_property(&view, &root, "schema-id", &property, &matches) ||
      matches != 1 || property.length != 4 ||
      dtb_be32(property.value) != OS_PLATFORM_SCHEMA_V1)
    {
      return dtb_result(OS_INVALID_ARGUMENT, 2);
    }

  if (!dtb_validate_record(&view, &root,
      os_typed_source_record_find_in(catalog, root_key), 0, catalog))
    {
      return dtb_result(OS_INVALID_ARGUMENT, 3);
    }

  return dtb_result(OS_OK, 0);
}

struct dtb_image_builder
{
  uint8_t *bytes;
  uint32_t used;
  uint32_t capacity;
  uint32_t strings_start;
  uint8_t capacity_hit;
};

static int dtb_reserve(struct dtb_image_builder *builder, uint32_t count,
                       uint32_t alignment, uint32_t *at)
{
  uint32_t aligned;
  if (alignment == 0 || (alignment & (alignment - 1)) != 0 ||
      alignment > 8 || builder->used > UINT32_MAX - (alignment - 1))
    {
      return 0;
    }

  aligned = (builder->used + alignment - 1) & ~(alignment - 1);
  if (!dtb_range(aligned, count, builder->capacity))
    {
      builder->capacity_hit = 1;
      return 0;
    }

  *at = aligned;
  builder->used = aligned + count;
  return 1;
}

static void dtb_native_number(uint8_t *at, uint32_t width, uint64_t value)
{
  /* Canonical bytes use the target CPU's native ABI, never FDT cell order. */
  if (width == 8)
    {
      memcpy(at, &value, 8);
    }
  else if (width == 4)
    {
      uint32_t narrow = (uint32_t)value;
      memcpy(at, &narrow, 4);
    }
  else if (width == 2)
    {
      uint16_t narrow = (uint16_t)value;
      memcpy(at, &narrow, 2);
    }
  else if (width == 1)
    {
      *at = (uint8_t)value;
    }
}

static int dtb_decode_scalar(const struct os_typed_source_record *record,
                             const struct os_typed_source_field *field,
                             const struct dtb_property *property,
                             uint8_t *destination)
{
  uint64_t value;
  os_typed_source_key boot_key;
  uint32_t boot_span;
  if (!dtb_field_property(field, property) ||
      field->canonical_width == 0 || field->canonical_width > 8)
    {
      return 0;
    }

  if (field->dtb_property != NULL &&
      strcmp(field->dtb_property, "provider") == 0 &&
      os_typed_generated_wire_table("boot-actions", &boot_key,
                                     &boot_span).code == OS_OK &&
      record->namespace_binding_id == boot_key.namespace_binding_id &&
      record->record_id == boot_key.record_id &&
      field->canonical_offset ==
          offsetof(os_platform_boot_action, provider) &&
      field->canonical_width == sizeof(os_resource_key) &&
      property->length == sizeof(os_resource_key))
    {
      dtb_native_number(destination + field->canonical_offset +
                        offsetof(os_resource_key, kind), 4,
                        dtb_be32(property->value));
      dtb_native_number(destination + field->canonical_offset +
                        offsetof(os_resource_key, id), 4,
                        dtb_be32(property->value + 4));
      return 1;
    }

  value = dtb_be32(property->value);
  if (field->canonical_width == 8)
    {
      value = (value << 32) | dtb_be32(property->value + 4);
    }

  dtb_native_number(destination + field->canonical_offset,
                    field->canonical_width, value);
  return 1;
}

static int dtb_decode_wire_record(const struct dtb_view *view,
                                  const struct dtb_node *node,
                                  const struct os_typed_source_record *record,
                                  struct dtb_image_builder *builder,
                                  uint32_t at, int strings_only,
                                  const struct os_typed_source_catalog_view *catalog)
{
  uint32_t i;
  if (!dtb_range(at, record->canonical_size, builder->capacity))
    {
      return 0;
    }

  for (i = 0; i < record->field_count; i++)
    {
      const struct os_typed_source_field *field =
          os_typed_source_field_at(catalog, record, i);
      if (field == NULL)
        {
          return 0;
        }
      struct dtb_property property;
      uint32_t matches;
      if (field->canonical_offset > record->canonical_size ||
          field->canonical_width >
          record->canonical_size - field->canonical_offset)
        {
          return 0;
        }

      if (field->dtb_mode == OS_TYPED_DTB_ABI)
        {
          if (strings_only)
            {
              continue;
            }

          if (field->canonical_width != 8)
            {
              return 0;
            }

          dtb_native_number(builder->bytes + at + field->canonical_offset,
                            4, record->canonical_size);
          dtb_native_number(builder->bytes + at + field->canonical_offset + 4,
                            2, 1);
          dtb_native_number(builder->bytes + at + field->canonical_offset + 6,
                            2, 0);
        }
      else if (field->dtb_mode == OS_TYPED_DTB_PROPERTY &&
               field->dtb_property != NULL)
        {
          if (!dtb_find_property(view, node, field->dtb_property,
                                 &property, &matches) || matches > 1)
            {
              return 0;
            }

          if (matches == 0)
            {
              if ((field->flags & OS_TYPED_FIELD_REQUIRED) != 0)
                {
                  return 0;
                }

              continue;
            }

          if (field->value_kind == OS_TYPED_VALUE_UTF8)
            {
              uint32_t string_at;
              uint32_t existing;
              if (!strings_only)
                {
                  continue;
                }

              if (!dtb_field_property(field, &property) ||
                  field->canonical_width != 8)
                {
                  return 0;
                }

              string_at = UINT32_MAX;
              existing = builder->strings_start;
              while (existing < builder->used)
                {
                  uint32_t size;
                  if (!dtb_cstring(builder->bytes, existing,
                                   builder->used, &size))
                    {
                      return 0;
                    }

                  size++;
                  if (size == property.length &&
                      memcmp(builder->bytes + existing, property.value,
                             size) == 0)
                    {
                      string_at = existing;
                      break;
                    }

                  existing += size;
                }

              if (string_at == UINT32_MAX)
                {
                  if (!dtb_reserve(builder, property.length, 1,
                                   &string_at))
                    {
                      return 0;
                    }

                  memcpy(builder->bytes + string_at, property.value,
                         property.length);
                }

              dtb_native_number(builder->bytes + at +
                                field->canonical_offset, 4, string_at);
              dtb_native_number(builder->bytes + at +
                                field->canonical_count_offset, 4,
                                property.length - 1);
            }
          else if (!strings_only &&
                   !dtb_decode_scalar(record, field, &property,
                                      builder->bytes + at))
            {
              return 0;
            }
        }
    }

  return 1;
}

static int dtb_option_fill(const struct dtb_view *view,
                           const struct dtb_node *node,
                           const struct os_typed_source_record *record,
                           struct dtb_image_builder *builder,
                           uint32_t block_start, uint32_t at,
                           uint16_t major, uint16_t minor,
                           uint32_t depth,
                           const struct os_typed_source_catalog_view *catalog)
{
  uint32_t i;
  if (depth > FDT_MAX_DEPTH || record == NULL ||
      !dtb_range(at, record->canonical_size, builder->used) ||
      (record->field_count != 0 &&
       os_typed_source_field_at(catalog, record,
                                record->field_count - 1) == NULL))
    {
      return 0;
    }

  for (i = 0; i < record->field_count; i++)
    {
      const struct os_typed_source_field *field =
          os_typed_source_field_at(catalog, record, i);
      struct dtb_property property;
      struct dtb_node child;
      uint32_t matches;
      if (field->canonical_offset > record->canonical_size ||
          field->canonical_width >
          record->canonical_size - field->canonical_offset)
        {
          return 0;
        }

      if (field->dtb_mode == OS_TYPED_DTB_ABI)
        {
          if (field->canonical_width != 8)
            {
              return 0;
            }

          dtb_native_number(builder->bytes + at + field->canonical_offset,
                            4, record->canonical_size);
          dtb_native_number(builder->bytes + at + field->canonical_offset + 4,
                            2, major);
          dtb_native_number(builder->bytes + at + field->canonical_offset + 6,
                            2, minor);
        }
      else if (field->dtb_mode == OS_TYPED_DTB_PROPERTY)
        {
          if (field->dtb_property == NULL ||
              !dtb_find_property(view, node, field->dtb_property,
                                 &property, &matches) || matches > 1)
            {
              return 0;
            }

          if (matches == 0)
            {
              if ((field->flags & OS_TYPED_FIELD_REQUIRED) != 0)
                {
                  return 0;
                }

              continue;
            }

          if (field->value_kind == OS_TYPED_VALUE_UTF8)
            {
              uint32_t string_at;
              if (!dtb_field_property(field, &property) ||
                  field->canonical_width != 8 ||
                  !dtb_reserve(builder, property.length, 1, &string_at))
                {
                  return 0;
                }

              memcpy(builder->bytes + string_at, property.value,
                     property.length);
              dtb_native_number(builder->bytes + at +
                                field->canonical_offset, 4,
                                string_at - block_start);
              dtb_native_number(builder->bytes + at +
                                field->canonical_count_offset, 4,
                                property.length - 1);
            }
          else if (!dtb_decode_scalar(record, field, &property,
                                      builder->bytes + at))
            {
              return 0;
            }
        }
      else if (field->dtb_mode == OS_TYPED_DTB_NODE)
        {
          if (field->dtb_property == NULL ||
              !dtb_find_child(view, node, field->dtb_property,
                              &child, &matches) || matches > 1)
            {
              return 0;
            }

          if (matches == 0)
            {
              if ((field->flags & OS_TYPED_FIELD_REQUIRED) != 0)
                {
                  return 0;
                }

              if (field->value_kind == OS_TYPED_VALUE_RECORD &&
                  field->presence_field_id != 0 &&
                  field->absent_all_zero == 0)
                {
                  return 0;
                }

              continue;
            }

          if (field->value_kind == OS_TYPED_VALUE_RECORD &&
              field->presence_field_id != 0)
            {
              uint32_t presence_index;
              int presence_found = 0;
              for (presence_index = 0;
                   presence_index < record->field_count;
                   presence_index++)
                {
                  const struct os_typed_source_field *presence =
                      os_typed_source_field_at(catalog, record,
                                               presence_index);
                  if (presence->field_id == field->presence_field_id &&
                      presence->canonical_width == 4 &&
                      presence->canonical_offset <=
                          record->canonical_size - 4)
                    {
                      dtb_native_number(builder->bytes + at +
                                        presence->canonical_offset, 4,
                                        field->present_value);
                      presence_found = 1;
                      break;
                    }
                }

              if (!presence_found)
                {
                  return 0;
                }
            }

          if (field->value_kind == OS_TYPED_VALUE_RECORD)
            {
              const struct os_typed_source_record *nested =
                  os_typed_source_record_find_in(catalog,
                      (os_typed_source_key){
                          field->element_namespace_binding_id,
                          field->element_record_id });
              if (nested == NULL ||
                  field->span_base > OS_TYPED_SPAN_WHOLE_OPTION_BLOCK ||
                  nested->canonical_size != field->canonical_width ||
                  !dtb_option_fill(view, &child, nested, builder,
                                   field->span_base ==
                                       OS_TYPED_SPAN_WHOLE_OPTION_BLOCK ?
                                       block_start :
                                       at + field->canonical_offset,
                                   at + field->canonical_offset,
                                   major, minor, depth + 1, catalog))
                {
                  return 0;
                }
            }
          else if (field->value_kind == OS_TYPED_VALUE_LIST)
            {
              const struct os_typed_source_record *element = NULL;
              uint32_t count = 0;
              uint32_t cursor = child.body;
              uint32_t list_at;
              if (field->element_record_id != 0)
                {
                  element = os_typed_source_record_find_in(catalog,
                      (os_typed_source_key){
                          field->element_namespace_binding_id,
                          field->element_record_id });
                }

              if (field->element_size == 0 ||
                  field->element_alignment == 0 ||
                  field->canonical_width != 4 ||
                  field->canonical_count_offset >
                  record->canonical_size - 4 ||
                  (element != NULL &&
                   element->canonical_size != field->element_size))
                {
                  return 0;
                }

              while (cursor < child.end)
                {
                  struct dtb_node entry;
                  if (dtb_be32(view->bytes + cursor) == FDT_NOP)
                    {
                      cursor += 4;
                      continue;
                    }

                  if (count == UINT32_MAX ||
                      !dtb_node_at(view, cursor, depth + 2, &entry) ||
                      !dtb_name_is_entry(view->bytes + entry.name,
                                         entry.name_length, count))
                    {
                      return 0;
                    }

                  count++;
                  cursor = entry.next;
                }

              if (count == 0 ||
                  (field->maximum_count != 0 &&
                   count > field->maximum_count) ||
                  count > builder->capacity / field->element_size ||
                  !dtb_reserve(builder, count * field->element_size,
                               field->element_alignment, &list_at))
                {
                  return 0;
                }

              dtb_native_number(builder->bytes + at +
                                field->canonical_offset, 4,
                                list_at - block_start);
              dtb_native_number(builder->bytes + at +
                                field->canonical_count_offset, 4, count);
              cursor = child.body;
              count = 0;
              while (cursor < child.end)
                {
                  struct dtb_node entry;
                  if (dtb_be32(view->bytes + cursor) == FDT_NOP)
                    {
                      cursor += 4;
                      continue;
                    }

                  if (!dtb_node_at(view, cursor, depth + 2, &entry))
                    {
                      return 0;
                    }

                  if (element != NULL)
                    {
                      if (!dtb_option_fill(view, &entry, element, builder,
                              block_start,
                              list_at + count * field->element_size,
                              major, minor, depth + 2, catalog))
                        {
                          return 0;
                        }
                    }
                  else
                    {
                      struct dtb_property primitive;
                      uint32_t primitive_matches;
                      if (field->element_value_kind !=
                              OS_TYPED_VALUE_UNSIGNED ||
                          field->element_dtb_property == NULL ||
                          !dtb_find_property(view, &entry,
                              field->element_dtb_property,
                              &primitive, &primitive_matches) ||
                          primitive_matches != 1 ||
                          primitive.length !=
                              (field->element_size == 8 ? 8u : 4u))
                        {
                          return 0;
                        }

                      uint64_t value = dtb_be32(primitive.value);
                      if (field->element_size == 8)
                        {
                          value = (value << 32) |
                                  dtb_be32(primitive.value + 4);
                        }

                      if ((field->element_size == 1 &&
                           value > UINT8_MAX) ||
                          (field->element_size == 2 &&
                           value > UINT16_MAX))
                        {
                          return 0;
                        }

                      dtb_native_number(builder->bytes + list_at +
                          count * field->element_size,
                          field->element_size, value);
                    }

                  count++;
                  cursor = entry.next;
                }
            }
          else
            {
              return 0;
            }
        }
      else if (field->dtb_mode != OS_TYPED_DTB_DERIVED)
        {
          return 0;
        }
    }

  return 1;
}

static os_result dtb_append_option(const struct dtb_view *view,
                                   const struct dtb_node *entry,
                                   struct dtb_image_builder *builder,
                                   uint32_t binding_id,
                                   uint32_t option_kind,
                                   uint16_t major, uint16_t minor,
                                   uint32_t *option_at,
                                   uint32_t *option_size)
{
  os_typed_source_key key;
  const struct os_typed_source_catalog_view *catalog;
  const struct os_typed_source_root *source_root;
  const struct os_typed_source_record *record;
  struct dtb_node option;
  uint32_t matches;
  os_result result = os_typed_source_catalog_for_binding(binding_id,
                                                          &catalog);
  if (result.code != OS_OK)
    {
      return dtb_result(OS_UNSUPPORTED, binding_id);
    }
  source_root = os_typed_source_root_find_in(catalog, binding_id,
                                              option_kind);
  if (source_root == NULL || catalog->materialize == NULL ||
      catalog->validate == NULL)
    {
      return dtb_result(OS_UNSUPPORTED, binding_id);
    }
  if (source_root->schema_major != major ||
      minor > source_root->schema_minor)
    {
      return dtb_result(OS_VERSION_MISMATCH, binding_id);
    }
  key.namespace_binding_id = source_root->namespace_binding_id;
  key.record_id = source_root->record_id;
  record = os_typed_source_record_find_in(catalog, key);
  if (record == NULL || record->canonical_size == 0 ||
      !dtb_find_child(view, entry, "options", &option, &matches) ||
      matches != 1)
    {
      return dtb_result(OS_INVALID_ARGUMENT, 4);
    }

  if (!dtb_validate_record(view, &option, record, 3, catalog) ||
      !dtb_reserve(builder, record->canonical_size,
                   record->canonical_alignment, option_at) ||
      !dtb_option_fill(view, &option, record, builder, *option_at,
                       *option_at, major, minor, 3, catalog))
    {
      return dtb_result(builder->capacity_hit ? OS_NO_MEMORY :
                        OS_INVALID_ARGUMENT, 4);
    }

  *option_size = builder->used - *option_at;
  return dtb_result(OS_OK, 0);
}

static int dtb_derived_slices(struct dtb_image_builder *builder)
{
  os_platform_description root;
  uint32_t i;
  uint32_t j;
  uint32_t next_ref = 0;
  uint32_t next_default = 0;
  uint32_t next_output = 0;
  memcpy(&root, builder->bytes, sizeof(root));
  for (i = 0; i < root.devices.count; i++)
    {
      os_platform_device device;
      uint32_t device_at = root.devices.offset + i * sizeof(device);
      uint32_t first = root.resource_refs.count;
      uint32_t count = 0;
      uint32_t default_first = root.defaults.count;
      uint32_t default_count = 0;
      memcpy(&device, builder->bytes + device_at, sizeof(device));
      for (j = 0; j < root.resource_refs.count; j++)
        {
          os_platform_resource_ref reference;
          memcpy(&reference, builder->bytes + root.resource_refs.offset +
                 j * sizeof(reference), sizeof(reference));
          if (reference.device_id == device.device_id)
            {
              if (first == root.resource_refs.count)
                {
                  first = j;
                }
              else if (j != first + count)
                {
                  return 0;
                }

              count++;
            }
        }

      for (j = 0; j < root.defaults.count; j++)
        {
          os_platform_default item;
          memcpy(&item, builder->bytes + root.defaults.offset +
                 j * sizeof(item), sizeof(item));
          if (item.device_id == device.device_id)
            {
              if (default_first == root.defaults.count)
                {
                  default_first = j;
                }
              else if (j != default_first + default_count)
                {
                  return 0;
                }

              default_count++;
            }
        }

      if ((count != 0 && first != next_ref) ||
          (default_count != 0 && default_first != next_default))
        {
          return 0;
        }

      dtb_native_number(builder->bytes + device_at +
                        offsetof(os_platform_device, resource_first),
                        4, next_ref);
      dtb_native_number(builder->bytes + device_at +
                        offsetof(os_platform_device, resource_count),
                        4, count);
      dtb_native_number(builder->bytes + device_at +
                        offsetof(os_platform_device, default_first),
                        4, next_default);
      dtb_native_number(builder->bytes + device_at +
                        offsetof(os_platform_device, default_count),
                        4, default_count);
      next_ref += count;
      next_default += default_count;
    }

  if (next_ref != root.resource_refs.count ||
      next_default != root.defaults.count)
    {
      return 0;
    }

  for (i = 0; i < root.clocks.count; i++)
    {
      os_clock_switch_plan plan;
      uint32_t plan_at = root.clocks.offset + i * sizeof(plan);
      uint32_t first = root.clock_outputs.count;
      uint32_t count = 0;
      memcpy(&plan, builder->bytes + plan_at, sizeof(plan));
      for (j = 0; j < root.clock_outputs.count; j++)
        {
          os_clock_output_desc output;
          memcpy(&output, builder->bytes + root.clock_outputs.offset +
                 j * sizeof(output), sizeof(output));
          if (output.clock_id == plan.resource_id)
            {
              if (first == root.clock_outputs.count)
                {
                  first = j;
                }
              else if (j != first + count)
                {
                  return 0;
                }

              count++;
            }
        }

      if (count != 0 && first != next_output)
        {
          return 0;
        }

      dtb_native_number(builder->bytes + plan_at +
                        offsetof(os_clock_switch_plan, output_first),
                        4, next_output);
      dtb_native_number(builder->bytes + plan_at +
                        offsetof(os_clock_switch_plan, output_count),
                        4, count);
      next_output += count;
    }

  if (next_output != root.clock_outputs.count)
    {
      return 0;
    }

  return 1;
}

/* Builds the pointer-free PLATFORM_WIRE shell. Options and derived slices are
 * still a separate decoder pass, so this helper is not the public LoadDtb.
 */
static os_result os_typed_config_dtb_decode_wire(const uint8_t *bytes,
    uint32_t length, struct os_typed_config_image *out)
{
  struct dtb_view view;
  struct dtb_node root;
  struct dtb_image_builder builder;
  const struct os_typed_source_catalog_view *catalog =
      os_typed_source_core_catalog();
  const struct os_typed_source_record *description;
  os_typed_source_key root_key;
  uint32_t span_offset;
  uint32_t i;
  uint32_t strings_at;
  os_result result;
  if (out == NULL)
    {
      return dtb_result(OS_INVALID_ARGUMENT, 1);
    }

  memset(out, 0, sizeof(*out));
  result = os_typed_config_dtb_probe(bytes, length);
  if (result.code != OS_OK || !dtb_header(bytes, length, &view, &root) ||
      os_typed_generated_wire_table("description", &root_key,
                                     &span_offset).code != OS_OK)
    {
      return result.code == OS_OK ? dtb_result(OS_INVALID_ARGUMENT, 2) :
                                    result;
    }

  description = os_typed_source_record_find_in(catalog, root_key);
  if (description == NULL ||
      description->canonical_size > OS_CFG_PLATFORM_SNAPSHOT_BYTES)
    {
      return dtb_result(OS_CONFIG_CONFLICT, 3);
    }

  builder.bytes = kmm_zalloc(OS_CFG_PLATFORM_SNAPSHOT_BYTES);
  if (builder.bytes == NULL)
    {
      return dtb_result(OS_NO_MEMORY, 7);
    }

  builder.capacity = OS_CFG_PLATFORM_SNAPSHOT_BYTES;
  builder.used = description->canonical_size;
  builder.strings_start = 0;
  builder.capacity_hit = 0;
  /* Tables are discovered from the generated description's NODE fields. */
  for (i = 0; i < description->field_count; i++)
    {
      const struct os_typed_source_field *field =
          os_typed_source_field_at(catalog, description, i);
      struct dtb_node table;
      const struct os_typed_source_record *row;
      os_typed_source_key table_key;
      uint32_t table_span;
      uint32_t matches;
      uint32_t table_at;
      uint32_t cursor;
      uint32_t count = 0;
      if (field == NULL)
        {
          goto bad;
        }
      if (field->dtb_mode != OS_TYPED_DTB_NODE ||
          field->value_kind != OS_TYPED_VALUE_LIST ||
          field->dtb_property == NULL)
        {
          continue;
        }

      if (os_typed_generated_wire_table(field->dtb_property, &table_key,
                                         &table_span).code != OS_OK ||
          table_span != field->canonical_offset ||
          !dtb_find_child(&view, &root, field->dtb_property, &table,
                          &matches) || matches > 1)
        {
          goto bad;
        }

      if (matches == 0)
        {
          continue;
        }

      row = os_typed_source_record_find_in(catalog, table_key);
      if (row == NULL || row->canonical_size != field->element_size ||
          row->canonical_alignment != field->element_alignment)
        {
          goto bad;
        }

      cursor = table.body;
      while (cursor < table.end)
        {
          struct dtb_node entry;
          if (dtb_be32(view.bytes + cursor) == FDT_NOP)
            {
              cursor += 4;
              continue;
            }

          if (!dtb_node_at(&view, cursor, 2, &entry) ||
              !dtb_name_is_entry(view.bytes + entry.name,
                                 entry.name_length, count) ||
              count == UINT32_MAX)
            {
              goto bad;
            }

          count++;
          cursor = entry.next;
        }

      if (count == 0 || count > builder.capacity / row->canonical_size ||
          !dtb_reserve(&builder, count * row->canonical_size,
                       row->canonical_alignment, &table_at))
        {
          goto bad;
        }

      dtb_native_number(builder.bytes + field->canonical_offset, 4,
                        table_at);
      dtb_native_number(builder.bytes + field->canonical_count_offset, 4,
                        count);
      cursor = table.body;
      count = 0;
      while (cursor < table.end)
        {
          struct dtb_node entry;
          if (dtb_be32(view.bytes + cursor) == FDT_NOP)
            {
              cursor += 4;
              continue;
            }

          if (!dtb_node_at(&view, cursor, 2, &entry) ||
              !dtb_decode_wire_record(&view, &entry, row, &builder,
                                      table_at + count * row->canonical_size,
                                      0, catalog))
            {
              goto bad;
            }

          count++;
          cursor = entry.next;
        }
    }

  if (!dtb_decode_wire_record(&view, &root, description, &builder,
                              0, 0, catalog))
    {
      goto bad;
    }

  strings_at = builder.used;
  builder.strings_start = strings_at;
  for (i = 0; i < description->field_count; i++)
    {
      const struct os_typed_source_field *field =
          os_typed_source_field_at(catalog, description, i);
      struct dtb_node table;
      const struct os_typed_source_record *row;
      uint32_t matches;
      uint32_t cursor;
      uint32_t index = 0;
      uint32_t table_at;
      if (field == NULL)
        {
          goto bad;
        }
      if (field->dtb_mode != OS_TYPED_DTB_NODE ||
          field->value_kind != OS_TYPED_VALUE_LIST ||
          field->dtb_property == NULL)
        {
          continue;
        }

      if (!dtb_find_child(&view, &root, field->dtb_property, &table,
                          &matches) || matches > 1)
        {
          goto bad;
        }

      if (matches == 0)
        {
          continue;
        }

      row = os_typed_source_record_find_in(catalog,
          (os_typed_source_key){ field->element_namespace_binding_id,
                                 field->element_record_id });
      if (row == NULL)
        {
          goto bad;
        }

      memcpy(&table_at, builder.bytes + field->canonical_offset, 4);
      cursor = table.body;
      while (cursor < table.end)
        {
          struct dtb_node entry;
          if (dtb_be32(view.bytes + cursor) == FDT_NOP)
            {
              cursor += 4;
              continue;
            }

          if (!dtb_node_at(&view, cursor, 2, &entry) ||
              !dtb_decode_wire_record(&view, &entry, row, &builder,
                                      table_at + index * row->canonical_size,
                                      1, catalog))
            {
              goto bad;
            }

          index++;
          cursor = entry.next;
        }
    }

  if (builder.used != strings_at)
    {
      dtb_native_number(builder.bytes + offsetof(os_platform_description,
                        strings), 4, strings_at);
      dtb_native_number(builder.bytes + offsetof(os_platform_description,
                        strings) + 4, 4, builder.used - strings_at);
    }

  {
    os_platform_description platform;
    struct dtb_node table;
    uint32_t matches;
    uint32_t option_pool_at = 0;
    memcpy(&platform, builder.bytes, sizeof(platform));
    if (platform.defaults.count != 0 || platform.resources.count != 0)
      {
        if (!dtb_reserve(&builder, 0, 8, &option_pool_at))
          {
            goto bad;
          }
      }

    if (platform.defaults.count != 0)
      {
        if (!dtb_find_child(&view, &root, "defaults", &table,
                            &matches) || matches != 1)
          {
            goto bad;
          }

        for (i = 0; i < platform.defaults.count; i++)
          {
            struct dtb_node entry;
            os_platform_default item;
            uint32_t item_at = platform.defaults.offset + i * sizeof(item);
            uint32_t option_at;
            uint32_t option_size;
            if (!dtb_entry_at(&view, &table, i, &entry))
              {
                goto bad;
              }

            memcpy(&item, builder.bytes + item_at, sizeof(item));
            result = dtb_append_option(&view, &entry, &builder,
                item.option_binding_id,
                (item.option_binding_id & UINT32_C(0x80000000)) != 0 ?
                    OS_OPTION_KIND_PORT_PRIVATE :
                    OS_OPTION_KIND_DEVICE_DEFAULT,
                item.option_major, item.option_minor,
                &option_at, &option_size);
            if (result.code != OS_OK)
              {
                kmm_free(builder.bytes);
                return result;
              }

            dtb_native_number(builder.bytes + item_at +
                              offsetof(os_platform_default, option_offset),
                              4, option_at);
            dtb_native_number(builder.bytes + item_at +
                              offsetof(os_platform_default, option_size),
                              4, option_size);
          }
      }

    if (platform.resources.count != 0)
      {
        if (!dtb_find_child(&view, &root, "resources", &table,
                            &matches) || matches != 1)
          {
            goto bad;
          }

        for (i = 0; i < platform.resources.count; i++)
          {
            struct dtb_node entry;
            struct dtb_node option;
            os_platform_resource item;
            uint32_t item_at = platform.resources.offset + i * sizeof(item);
            uint32_t option_at;
            uint32_t option_size;
            if (!dtb_entry_at(&view, &table, i, &entry))
              {
                goto bad;
              }

            memcpy(&item, builder.bytes + item_at, sizeof(item));
            if (item.kind == OS_RESOURCE_CLOCK)
              {
                if (!dtb_find_child(&view, &entry, "options", &option,
                                    &matches) || matches != 0 ||
                    item.option_binding_id != 0)
                  {
                    goto bad;
                  }

                continue;
              }

            result = dtb_append_option(&view, &entry, &builder,
                item.option_binding_id, OS_OPTION_KIND_RESOURCE,
                item.option_major, item.option_minor,
                &option_at, &option_size);
            if (result.code != OS_OK)
              {
                kmm_free(builder.bytes);
                return result;
              }

            dtb_native_number(builder.bytes + item_at +
                              offsetof(os_platform_resource, option_offset),
                              4, option_at);
            dtb_native_number(builder.bytes + item_at +
                              offsetof(os_platform_resource, option_size),
                              4, option_size);
          }
      }

    if (builder.used != option_pool_at)
      {
        dtb_native_number(builder.bytes + offsetof(os_platform_description,
                          option_bytes), 4, option_pool_at);
        dtb_native_number(builder.bytes + offsetof(os_platform_description,
                          option_bytes) + 4, 4,
                          builder.used - option_pool_at);
      }
  }

  if (!dtb_derived_slices(&builder))
    {
      goto bad;
    }

  dtb_native_number(builder.bytes + offsetof(os_platform_description,
                    schema_id), 4, OS_PLATFORM_SCHEMA_V1);
  dtb_native_number(builder.bytes + offsetof(os_platform_description,
                    total_size), 4, builder.used);
  out->bytes = builder.bytes;
  out->length = builder.used;
  out->bounded = true;
  return dtb_result(OS_OK, 0);

bad:
  kmm_free(builder.bytes);
  return dtb_result(builder.capacity_hit ? OS_NO_MEMORY :
                    OS_INVALID_ARGUMENT, 3);
}

os_result os_platform_description_load_dtb(const uint8_t *bytes,
    uint32_t length, os_platform_snapshot **out)
{
  struct os_typed_config_image image;
  os_result result;
  if (out == NULL)
    {
      return dtb_result(OS_INVALID_ARGUMENT, 1);
    }

  *out = NULL;
  result = os_typed_config_dtb_decode_wire(bytes, length, &image);
  if (result.code != OS_OK)
    {
      return result;
    }

  result = os_typed_config_load_bounded_image(&image, out);
  os_typed_config_image_release(&image);
  return result;
}
