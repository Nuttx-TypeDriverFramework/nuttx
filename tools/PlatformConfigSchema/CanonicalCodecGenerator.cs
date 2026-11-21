using System.Text;

namespace Nuttx.PlatformConfig.Schema;

public static class CanonicalCodecGenerator
{
    public static string GenerateHeader()
    {
        return """
            /* Generated from tools/PlatformConfigSchema/schema/abi.schema.json. Do not edit. */
            #ifndef __GENERATED_TYPED_SOURCE_PROJECTION_H
            #define __GENERATED_TYPED_SOURCE_PROJECTION_H
            #include <stdint.h>
            #include <nuttx/typed/types.h>
            #include <nuttx/typed/platform_provider.h>

            typedef struct os_typed_pin_pair_view
            {
              os_pin_state_descriptor active;
              uint32_t has_sleep;
              os_pin_state_descriptor sleep;
            } os_typed_pin_pair_view;

            typedef struct os_typed_source_key
            {
              uint32_t namespace_binding_id;
              uint32_t record_id;
            } os_typed_source_key;
            typedef os_result (*os_typed_arena_alloc_fn)(void *context,
                uint32_t bytes, uint32_t alignment, void **out);

            struct os_typed_source_field
            {
              uint32_t field_id;
              uint32_t runtime_offset;
              uint32_t runtime_width;
              uint32_t canonical_offset;
              uint32_t canonical_width;
              uint32_t canonical_count_offset;
              uint32_t value_kind;
              uint32_t paired_count_field_id;
              uint32_t paired_count_runtime_offset;
              uint32_t element_namespace_binding_id;
              uint32_t element_record_id;
              uint32_t element_size;
              uint32_t element_alignment;
              uint32_t element_value_kind;
              const char *element_dtb_property;
              uint32_t array_length;
              uint32_t maximum_count;
              uint32_t pointer_class;
              uint32_t list_storage;
              uint32_t dtb_mode;
              const char *dtb_property;
              uint32_t must_zero;
              uint32_t presence_field_id;
              uint32_t present_value;
              uint32_t absent_all_zero;
              uint32_t span_base;
              uint32_t flags;
            };

            struct os_typed_source_record
            {
              uint32_t namespace_binding_id;
              uint32_t record_id;
              uint32_t runtime_size;
              uint32_t runtime_alignment;
              uint32_t canonical_size;
              uint32_t canonical_alignment;
              uint32_t field_first;
              uint32_t field_count;
              uint32_t input_kind;
            };

            struct os_typed_source_root
            {
              uint32_t namespace_binding_id;
              uint32_t record_id;
              uint32_t binding_id;
              uint32_t transport_local_id;
              uint32_t option_kind;
              uint16_t schema_major;
              uint16_t schema_minor;
              uint32_t view_size;
              uint32_t view_alignment;
              uint32_t selector_kind;
              uint32_t materialize_mode;
              uint32_t fixed_size_only;
            };

            struct os_typed_claim_role
            {
              uint32_t binding_id;
              uint16_t schema_major;
              uint16_t schema_minor;
              uint32_t wire_role;
              uint32_t resource_kind;
              uint32_t phase;
              uint32_t claim_use;
              uint32_t constraint_source;
            };

            #define OS_TYPED_INPUT_ROOT 1u
            #define OS_TYPED_INPUT_NESTED 2u
            #define OS_TYPED_INPUT_PLATFORM_WIRE 3u
            #define OS_TYPED_FIELD_REQUIRED 1u
            #define OS_TYPED_FIELD_OPTIONAL 2u
            #define OS_TYPED_FIELD_INPUT_DEFAULT 4u
            #define OS_TYPED_LIST_OPTION_PAYLOAD 1u
            #define OS_TYPED_LIST_SNAPSHOT_TABLE 2u
            #define OS_TYPED_DTB_ABI 1u
            #define OS_TYPED_DTB_DERIVED 2u
            #define OS_TYPED_DTB_NODE 3u
            #define OS_TYPED_DTB_PROPERTY 4u
            #define OS_TYPED_VALUE_UNSIGNED 1u
            #define OS_TYPED_VALUE_SIGNED 2u
            #define OS_TYPED_VALUE_BOOL 3u
            #define OS_TYPED_VALUE_ENUM 4u
            #define OS_TYPED_VALUE_RECORD 5u
            #define OS_TYPED_VALUE_FIXED_ARRAY 6u
            #define OS_TYPED_VALUE_LIST 7u
            #define OS_TYPED_VALUE_UTF8 8u
            #define OS_TYPED_VALUE_COUNT_ALIAS 9u
            #define OS_TYPED_VALUE_RUNTIME_ONLY 10u
            #define OS_TYPED_POINTER_NONE 0u
            #define OS_TYPED_POINTER_BORROWED 1u
            #define OS_TYPED_POINTER_OWNED 2u
            #define OS_TYPED_POINTER_OPAQUE_HANDLE 3u
            #define OS_TYPED_POINTER_CONTEXT 4u
            #define OS_TYPED_POINTER_FUNCTION 5u
            #define OS_TYPED_POINTER_NESTED 6u
            #define OS_TYPED_SPAN_RECORD 0u
            #define OS_TYPED_SPAN_WHOLE_OPTION_BLOCK 1u
            #define OS_TYPED_CLAIM_PHASE_SESSION 1u
            #define OS_TYPED_CLAIM_PHASE_RX_PRODUCER 2u
            #define OS_TYPED_CLAIM_PHASE_TX_REQUEST 3u
            #define OS_TYPED_CLAIM_PHASE_PROVIDER_ACTIVE 4u
            #define OS_TYPED_CLAIM_USE_RUN OS_RESOURCE_USE_RUN
            #define OS_TYPED_CLAIM_USE_RETENTION OS_RESOURCE_USE_RETENTION
            #define OS_TYPED_CLAIM_SOURCE_FRAME_TARGET 1u
            #define OS_TYPED_CLAIM_SOURCE_DMA_SELECTED_POLICY 2u

            extern const struct os_typed_source_record os_typed_source_records[];
            extern const uint32_t os_typed_source_record_count;
            extern const struct os_typed_source_field os_typed_source_fields[];
            extern const uint32_t os_typed_source_field_count;
            extern const struct os_typed_source_root os_typed_source_roots[];
            extern const uint32_t os_typed_source_root_count;
            extern const struct os_typed_claim_role os_typed_claim_roles[];
            extern const uint32_t os_typed_claim_role_count;
            const struct os_typed_claim_role *
            os_typed_claim_role_find(uint32_t binding_id, uint32_t wire_role);
            const struct os_typed_source_record *
            os_typed_source_record_find(uint32_t namespace_binding_id, uint32_t record_id);
            os_result os_typed_generated_default_root(uint32_t binding_id,
                uint32_t option_kind, os_typed_source_key *out_key);
            os_result os_typed_generated_wire_table(const char *name,
                os_typed_source_key *out_key, uint32_t *out_root_span_offset);
            os_result os_typed_generated_root_binding_info(uint32_t binding_id,
                uint32_t *out_option_kind, uint16_t *out_major,
                uint16_t *out_minor);
            os_result os_typed_generated_resource_binding(uint32_t resource_kind,
                uint32_t *out_binding_id);
            os_result os_typed_generated_materialize(uint32_t binding_id,
                os_typed_source_key key, const void *canonical_block,
                uint32_t byte_length, os_typed_arena_alloc_fn alloc,
                void *alloc_context, const void **out_view,
                uint32_t *out_view_bytes);
            os_result os_typed_generated_validate(uint32_t binding_id,
                os_typed_source_key key, const void *view,
                uint32_t view_bytes);
            os_result os_typed_generated_pin_state_view(const void *view,
                uint32_t view_bytes, uint32_t state,
                const os_pin_state_descriptor **out);
            #endif
            """.Replace("\r\n", "\n", StringComparison.Ordinal) + "\n";
    }

    public static string GenerateSource(AbiSchema schema)
    {
        var records = HostProjection.FromInputDefaults(schema)
            .OrderBy(item => item.Key.NamespaceBindingId)
            .ThenBy(item => item.Key.RecordId).ToArray();
        var projections = CanonicalProjection.FromInputDefaults(schema)
            .ToDictionary(item => item.SourceKey);
        var c = new StringBuilder();
        c.AppendLine("/* Generated from tools/PlatformConfigSchema/schema/abi.schema.json. Do not edit. */")
            .AppendLine("#include <generated/typed/typed_source_projection.h>")
            .AppendLine("#include <stddef.h>")
            .AppendLine("#include <limits.h>")
            .AppendLine("#include <stdbool.h>")
            .AppendLine("#include <string.h>");
        foreach (var header in schema.Headers.OrderBy(item => item.Path, StringComparer.Ordinal))
            c.Append("#include <").Append(header.Path.AsSpan("include/".Length)).AppendLine(">");
        c.AppendLine();
        foreach (var record in records.Where(item => item.Fields.All(field => field.PointerClass == "none") &&
            projections[item.Key].TargetCType == item.SourceCType))
        {
            var projection = projections[record.Key];
            c.Append("_Static_assert(sizeof(").Append(record.SourceCType).Append(") == ")
                .Append(projection.Size).Append("u, \"canonical size ")
                .Append(record.SourceCType).AppendLine("\");");
            foreach (var field in record.Fields)
            {
                var target = projection.Fields.Single(item =>
                    item.SourceFieldKey.FieldId == field.Key.FieldId);
                c.Append("_Static_assert(offsetof(").Append(record.SourceCType).Append(", ")
                    .Append(field.SourceName).Append(") == ").Append(target.TargetOffset)
                    .Append("u, \"canonical field ").Append(record.SourceCType)
                    .Append('.').Append(field.SourceName).AppendLine("\");");
            }
        }
        c.AppendLine().AppendLine("const struct os_typed_source_field os_typed_source_fields[] =")
            .AppendLine("{");
        foreach (var record in records)
        {
            var projection = projections[record.Key];
            var fields = projection.Fields.ToDictionary(item => item.SourceFieldKey.FieldId);
            foreach (var field in record.Fields.OrderBy(item => item.Key.FieldId))
            {
                var target = fields[field.Key.FieldId];
                var paired = record.Fields.FirstOrDefault(item =>
                    item.Key.FieldId == field.PairedCountFieldId);
                c.Append("  { ").Append(field.Key.FieldId).Append("u, offsetof(")
                    .Append(record.SourceCType).Append(", ").Append(field.SourceName)
                    .Append("), sizeof(((").Append(record.SourceCType).Append(" *)0)->")
                    .Append(field.SourceName).Append("), ").Append(target.TargetOffset)
                    .Append("u, ").Append(target.TargetWidth).Append("u, ")
                    .Append(target.CountOffset ?? 0).Append("u, ")
                    .Append(ValueKind(field.ValueKind)).Append("u, ")
                    .Append(field.PairedCountFieldId).Append("u, ");
                if (paired is null) c.Append("0u");
                else c.Append("offsetof(").Append(record.SourceCType).Append(", ")
                    .Append(paired.SourceName).Append(')');
                c.Append(", ").Append(field.ElementRecordRef?.NamespaceBindingId ?? 0)
                    .Append("u, ").Append(field.ElementRecordRef?.RecordId ?? 0)
                    .Append("u, ").Append(target.ElementSize).Append("u, ")
                    .Append(target.ElementAlignment).Append("u, ")
                    .Append(target.ElementValueKind == "none" ? "0" :
                        ValueKind(target.ElementValueKind).ToString()).Append("u, ")
                    .Append(target.ElementDtbProperty.Length == 0 ? "NULL" :
                        $"\"{target.ElementDtbProperty}\"").Append(", ")
                    .Append(field.ArrayLength).Append("u, ")
                    .Append(field.MaximumCountValue).Append("u, ")
                    .Append(PointerClass(field.PointerClass)).Append("u, ")
                    .Append(ListStorage(field.ListStorage)).Append("u, ")
                    .Append(DtbMode(field.DtbMode)).Append("u, ")
                    .Append(field.DtbProperty.Length == 0 ? "NULL" : $"\"{field.DtbProperty}\"")
                    .Append(", ")
                    .Append(field.MustZero ? "1u" : "0u")
                    .Append(", ")
                    .Append(field.PresenceFieldId).Append("u, ")
                    .Append(field.PresentValue).Append("u, ")
                    .Append(field.AbsentEncoding == "ALL_ZERO" ? "1u" : "0u")
                    .Append(", ")
                    .Append(field.SpanBase == "WHOLE_OPTION_BLOCK" ? "1u" : "0u")
                    .Append(", ")
                    .Append(field.Required ? "5u" : "6u")
                    .AppendLine(" },");
            }
        }
        c.AppendLine("};")
            .AppendLine("const uint32_t os_typed_source_field_count =")
            .AppendLine("  sizeof(os_typed_source_fields) / sizeof(os_typed_source_fields[0]);")
            .AppendLine("const struct os_typed_source_record os_typed_source_records[] =")
            .AppendLine("{");
        uint fieldFirst = 0;
        foreach (var record in records)
        {
            var projection = projections[record.Key];
            c.Append("  { ").Append(record.Key.NamespaceBindingId).Append("u, ")
                .Append(record.Key.RecordId).Append("u, sizeof(")
                .Append(record.SourceCType).Append("), _Alignof(")
                .Append(record.SourceCType).Append("), ")
                .Append(projection.Size).Append("u, ").Append(projection.Alignment)
                .Append("u, ").Append(fieldFirst).Append("u, ")
                .Append(record.Fields.Count).Append("u, ")
                .Append(InputKind(record.InputKind)).AppendLine("u },");
            fieldFirst = checked(fieldFirst + (uint)record.Fields.Count);
        }
        c.AppendLine("};")
            .AppendLine("const uint32_t os_typed_source_record_count =")
            .AppendLine("  sizeof(os_typed_source_records) / sizeof(os_typed_source_records[0]);")
            .AppendLine("const struct os_typed_source_root os_typed_source_roots[] =")
            .AppendLine("{");
        var sourceByKey = records.ToDictionary(item => item.Key);
        foreach (var record in records.Where(item => item.InputKind == "ROOT"))
        {
            var root = record.RootInput ?? throw new InvalidDataException(
                $"OSCFG_SCHEMA_VERSION: missing ROOT metadata {record.SourceCType}");
            c.Append("  { ").Append(record.Key.NamespaceBindingId).Append("u, ")
                .Append(record.Key.RecordId).Append("u, ").Append(root.BindingId)
                .Append("u, ").Append(root.LocalId).Append("u, ")
                .Append(root.OptionKind).Append("u, ")
                .Append(root.SchemaMajor).Append("u, ")
                .Append(root.SchemaMinor).Append("u, sizeof(")
                .Append(root.ViewCType).Append("), _Alignof(")
                .Append(root.ViewCType).Append("), ")
                .Append(SelectorKind(root.SelectorKind)).Append("u, ")
                .Append(MaterializeMode(record)).Append("u, ")
                .Append(HasVariablePayload(record, sourceByKey,
                    new HashSet<SourceKey>()) ? "0u" : "1u")
                .AppendLine(" },");
        }
        c.AppendLine("};")
            .AppendLine("const uint32_t os_typed_source_root_count =")
            .AppendLine("  sizeof(os_typed_source_roots) / sizeof(os_typed_source_roots[0]);")
            .AppendLine("struct os_typed_wire_table_entry")
            .AppendLine("{")
            .AppendLine("  const char *name;")
            .AppendLine("  os_typed_source_key key;")
            .AppendLine("  uint32_t root_span_offset;")
            .AppendLine("};")
            .AppendLine("static const struct os_typed_wire_table_entry g_wire_tables[] =")
            .AppendLine("{");
        var description = projections.Values.Single(record =>
            record.SourceCType == "os_platform_description");
        foreach (var record in records.Where(item => item.WireTable.Length != 0)
            .OrderBy(item => item.WireTable, StringComparer.Ordinal))
        {
            var spanOffset = record.WireTable == "description" ? 0u :
                description.Fields.Single(field => field.SourceName == record.WireTable)
                    .TargetOffset;
            c.Append("  { \"").Append(record.WireTable.Replace('_', '-'))
                .Append("\", { ")
                .Append(record.Key.NamespaceBindingId).Append("u, ")
                .Append(record.Key.RecordId).Append("u }, ")
                .Append(spanOffset).AppendLine("u },");
        }
        c.AppendLine("};")
            .AppendLine("os_result os_typed_generated_wire_table(const char *name,")
            .AppendLine("    os_typed_source_key *out_key, uint32_t *out_root_span_offset)")
            .AppendLine("{")
            .AppendLine("  uint32_t i;")
            .AppendLine("  if (name == NULL || out_key == NULL ||")
            .AppendLine("      out_root_span_offset == NULL)")
            .AppendLine("    {")
            .AppendLine("      os_result result = { OS_INVALID_ARGUMENT, OS_DOMAIN_PLATFORM, 0, 0 };")
            .AppendLine("      return result;")
            .AppendLine("    }")
            .AppendLine("  for (i = 0; i < sizeof(g_wire_tables) / sizeof(g_wire_tables[0]); i++)")
            .AppendLine("    {")
            .AppendLine("      if (strcmp(g_wire_tables[i].name, name) == 0)")
            .AppendLine("        {")
            .AppendLine("          os_result result = { OS_OK, OS_DOMAIN_PLATFORM, 0, 0 };")
            .AppendLine("          *out_key = g_wire_tables[i].key;")
            .AppendLine("          *out_root_span_offset = g_wire_tables[i].root_span_offset;")
            .AppendLine("          return result;")
            .AppendLine("        }")
            .AppendLine("    }")
            .AppendLine("  {")
            .AppendLine("    os_result result = { OS_NOT_FOUND, OS_DOMAIN_PLATFORM, 0, 0 };")
            .AppendLine("    return result;")
            .AppendLine("  }")
            .AppendLine("}")
            .AppendLine("const struct os_typed_source_record *")
            .AppendLine("os_typed_source_record_find(uint32_t namespace_binding_id, uint32_t record_id)")
            .AppendLine("{")
            .AppendLine("  uint32_t i;")
            .AppendLine("  for (i = 0; i < os_typed_source_record_count; i++)")
            .AppendLine("    {")
            .AppendLine("      if (os_typed_source_records[i].namespace_binding_id == namespace_binding_id &&")
            .AppendLine("          os_typed_source_records[i].record_id == record_id)")
            .AppendLine("        {")
            .AppendLine("          return &os_typed_source_records[i];")
            .AppendLine("        }")
            .AppendLine("    }")
            .AppendLine("  return NULL;")
            .AppendLine("}");
        AppendClaimRoles(c, schema);
        AppendMaterializerCore(c, schema);
        AppendResourceBinding(c, schema);
        AppendRootMaterializers(c, records, projections);
        if (records.Any(item => item.RootInput?.MaterializeKind == "PIN_PAIR"))
            AppendPinPairMaterializer(c);
        AppendMaterializerDispatcher(c, records);
        AppendValidatorDispatcher(c, records);
        return c.ToString().Replace("\r\n", "\n", StringComparison.Ordinal);
    }

    private static void AppendClaimRoles(StringBuilder c, AbiSchema schema)
    {
        c.AppendLine("const struct os_typed_claim_role os_typed_claim_roles[] =")
            .AppendLine("{");
        foreach (var role in schema.ClaimRoles.OrderBy(item => item.BindingId)
            .ThenBy(item => item.WireRole))
        {
            c.Append("  { ").Append(role.BindingId).Append("u, ")
                .Append(role.SchemaMajor).Append("u, ")
                .Append(role.SchemaMinor).Append("u, ")
                .Append(role.WireRole).Append("u, ")
                .Append(role.ResourceConstant).Append(", OS_TYPED_CLAIM_PHASE_")
                .Append(role.Phase).Append(", OS_TYPED_CLAIM_USE_")
                .Append(role.ClaimUse).Append(", OS_TYPED_CLAIM_SOURCE_")
                .Append(role.ConstraintSource).AppendLine(" },");
        }
        c.AppendLine("};")
            .AppendLine("const uint32_t os_typed_claim_role_count =")
            .AppendLine("  sizeof(os_typed_claim_roles) / sizeof(os_typed_claim_roles[0]);")
            .AppendLine("const struct os_typed_claim_role *")
            .AppendLine("os_typed_claim_role_find(uint32_t binding_id, uint32_t wire_role)")
            .AppendLine("{")
            .AppendLine("  uint32_t i;")
            .AppendLine("  for (i = 0; i < os_typed_claim_role_count; i++)")
            .AppendLine("    {")
            .AppendLine("      const struct os_typed_claim_role *role = &os_typed_claim_roles[i];")
            .AppendLine("      if (role->binding_id == binding_id && role->wire_role == wire_role)")
            .AppendLine("        return role;")
            .AppendLine("    }")
            .AppendLine("  return NULL;")
            .AppendLine("}");
    }

    private static void AppendResourceBinding(StringBuilder c, AbiSchema schema)
    {
        c.AppendLine("os_result os_typed_generated_resource_binding(uint32_t resource_kind,")
            .AppendLine("    uint32_t *out_binding_id)")
            .AppendLine("{")
            .AppendLine("  if (out_binding_id == NULL)")
            .AppendLine("    {")
            .AppendLine("      return codec_error(OS_INVALID_ARGUMENT, 0);")
            .AppendLine("    }")
            .AppendLine("  switch (resource_kind)")
            .AppendLine("    {");
        foreach (var row in schema.ResourceKindBindings.OrderBy(item => item.ResourceKind))
        {
            c.Append("      case ").Append(row.ResourceConstant).AppendLine(":");
            if (row.BindingName is null)
                c.AppendLine("        return codec_error(OS_UNSUPPORTED, 0);");
            else
                c.Append("        *out_binding_id = OS_BINDING_")
                    .Append(row.BindingName).AppendLine(";")
                    .AppendLine("        return codec_ok();");
        }
        c.AppendLine("      default: return codec_error(OS_INVALID_ARGUMENT, 0);")
            .AppendLine("    }")
            .AppendLine("}");
    }

    private static void AppendRootMaterializers(StringBuilder c,
        IReadOnlyList<SourceRecordProjection> records,
        IReadOnlyDictionary<SourceKey, CanonicalRecordProjection> projections)
    {
        var sources = records.ToDictionary(record => record.Key);
        foreach (var record in records.Where(item => item.InputKind == "ROOT" &&
            MaterializeMode(item) is not (1 or 4)))
        {
            var view = record.RootInput!;
            var projection = projections[record.Key];
            var function = $"codec_materialize_{record.Key.NamespaceBindingId}_{record.Key.RecordId}";
            c.Append("static os_result ").Append(function).AppendLine("(")
                .AppendLine("    const uint8_t *bytes, uint32_t length,")
                .AppendLine("    os_typed_arena_alloc_fn alloc, void *alloc_context,")
                .AppendLine("    const void **out_view, uint32_t *out_view_bytes)")
                .AppendLine("{")
                .Append("  ").Append(view.ViewCType).AppendLine(" *typed;")
                .AppendLine("  void *allocated;")
                .AppendLine("  os_result result;")
                .AppendLine("  (void)length;")
                .Append("  uint32_t used = sizeof(").Append(view.ViewCType).AppendLine(");")
                .Append("  result = alloc(alloc_context, sizeof(").Append(view.ViewCType)
                .Append("), _Alignof(").Append(view.ViewCType).AppendLine("), &allocated);")
                .AppendLine("  if (result.code != OS_OK) return result;")
                .AppendLine("  if (allocated == NULL) return codec_error(OS_NO_MEMORY, 0);")
                .Append("  typed = (").Append(view.ViewCType).AppendLine(" *)allocated;")
                .AppendLine("  memset(typed, 0, sizeof(*typed));");
            if (view.ViewProjection is { } converted)
            {
                foreach (var scalar in converted.ScalarFields)
                {
                    var field = record.Fields.Single(item => item.SourceName == scalar.SourceField);
                    var canonical = projection.Fields.Single(item =>
                        item.SourceFieldKey.FieldId == field.Key.FieldId);
                    c.Append("  _Static_assert(sizeof(typed->").Append(scalar.ViewField)
                        .Append(") == ").Append(canonical.TargetWidth)
                        .AppendLine("u, \"view scalar width\");")
                        .Append("  memcpy(&typed->").Append(scalar.ViewField)
                        .Append(", bytes + ").Append(canonical.TargetOffset)
                        .Append("u, sizeof(typed->").Append(scalar.ViewField)
                        .AppendLine("));");
                    if (scalar.ViewField == "abi")
                        c.AppendLine("  typed->abi.abi_size = sizeof(*typed);");
                }
                foreach (var list in converted.ListFields)
                {
                    var sourceField = record.Fields.Single(item =>
                        item.SourceName == list.SourceOffset);
                    var child = sources[list.ElementRecordRef];
                    var canonical = projection.Fields.Single(item =>
                        item.SourceFieldKey.FieldId == sourceField.Key.FieldId);
                    if (child.Fields.Any(field => field.PointerClass != "none") ||
                        projections[child.Key].TargetCType != child.SourceCType)
                        throw new InvalidDataException($"OSCFG_SCHEMA_VERSION: nonflat view child {child.Key}");
                    c.AppendLine("  {")
                        .Append("    uint32_t offset = codec_u32(bytes, ")
                        .Append(canonical.TargetOffset).AppendLine("u);")
                        .Append("    uint32_t count = codec_u32(bytes, ")
                        .Append(canonical.CountOffset ?? throw new InvalidDataException(
                            $"OSCFG_SCHEMA_VERSION: missing view count {record.Key}"))
                        .AppendLine("u);")
                        .Append("    _Static_assert(sizeof(").Append(child.SourceCType)
                        .Append(") == ").Append(projections[child.Key].Size)
                        .AppendLine("u, \"view element size\");")
                        .Append("    if (count > (UINT32_MAX - used) / sizeof(")
                        .Append(child.SourceCType).AppendLine("))")
                        .AppendLine("      return codec_error(OS_NO_MEMORY, 0);")
                        .AppendLine("    if (count != 0)")
                        .AppendLine("      {")
                        .Append("        result = alloc(alloc_context, count * sizeof(")
                        .Append(child.SourceCType).Append("), _Alignof(")
                        .Append(child.SourceCType).AppendLine("), &allocated);")
                        .AppendLine("        if (result.code != OS_OK) return result;")
                        .AppendLine("        if (allocated == NULL) return codec_error(OS_NO_MEMORY, 0);")
                        .Append("        memcpy(allocated, bytes + offset, count * sizeof(")
                        .Append(child.SourceCType).AppendLine("));")
                        .Append("        typed->").Append(list.ViewPointer)
                        .AppendLine(" = allocated;")
                        .Append("        used += count * sizeof(")
                        .Append(child.SourceCType).AppendLine(");")
                        .AppendLine("      }")
                        .Append("    typed->").Append(list.ViewCount)
                        .AppendLine(" = count;")
                        .AppendLine("  }");
                }
            }
            else
            {
                foreach (var field in record.Fields)
                {
                    var canonical = projection.Fields.Single(item =>
                        item.SourceFieldKey.FieldId == field.Key.FieldId);
                    if (field.ValueKind == "RUNTIME_ONLY") continue;
                    if (field.ValueKind == "RECORD" &&
                        field.ElementRecordRef == new SourceKey(0, 5))
                    {
                        c.Append("  memcpy(&typed->").Append(field.SourceName)
                            .Append(", bytes + ").Append(canonical.TargetOffset)
                            .AppendLine("u, sizeof(os_abi_header));")
                            .Append("  typed->").Append(field.SourceName)
                            .AppendLine(".abi_size = sizeof(*typed);");
                    }
                    else if (field.ValueKind == "LIST" && field.PointerClass == "borrowed")
                    {
                        if (field.ElementRecordRef is not SourceKey childKey ||
                            !sources.TryGetValue(childKey, out var child) ||
                            child.Fields.Any(item => item.PointerClass != "none") ||
                            projections[childKey].TargetCType != child.SourceCType)
                            throw new InvalidDataException($"OSCFG_SCHEMA_VERSION: nonflat pointer child {field.Key}");
                        c.AppendLine("  {")
                            .Append("    uint32_t offset = codec_u32(bytes, ")
                            .Append(canonical.TargetOffset).AppendLine("u);")
                            .Append("    uint32_t count = codec_u32(bytes, ")
                            .Append(canonical.CountOffset ?? throw new InvalidDataException(
                                $"OSCFG_SCHEMA_VERSION: missing pointer count {field.Key}"))
                            .AppendLine("u);")
                            .Append("    _Static_assert(sizeof(").Append(child.SourceCType)
                            .Append(") == ").Append(projections[childKey].Size)
                            .AppendLine("u, \"pointer element size\");")
                            .Append("    if (count > (UINT32_MAX - used) / sizeof(")
                            .Append(child.SourceCType).AppendLine("))")
                            .AppendLine("      return codec_error(OS_NO_MEMORY, 0);")
                            .AppendLine("    if (count != 0)")
                            .AppendLine("      {")
                            .Append("        result = alloc(alloc_context, count * sizeof(")
                            .Append(child.SourceCType).Append("), _Alignof(")
                            .Append(child.SourceCType).AppendLine("), &allocated);")
                            .AppendLine("        if (result.code != OS_OK) return result;")
                            .AppendLine("        if (allocated == NULL) return codec_error(OS_NO_MEMORY, 0);")
                            .Append("        memcpy(allocated, bytes + offset, count * sizeof(")
                            .Append(child.SourceCType).AppendLine("));")
                            .Append("        typed->").Append(field.SourceName)
                            .AppendLine(" = allocated;")
                            .Append("        used += count * sizeof(")
                            .Append(child.SourceCType).AppendLine(");")
                            .AppendLine("      }")
                            .AppendLine("  }");
                    }
                    else if (field.PointerClass == "none" && field.ValueKind is
                        ("UNSIGNED" or "SIGNED" or "BOOL" or "ENUM" or "COUNT_ALIAS" or "RECORD"))
                    {
                        c.Append("  _Static_assert(sizeof(typed->").Append(field.SourceName)
                            .Append(") == ").Append(canonical.TargetWidth)
                            .AppendLine("u, \"root scalar width\");")
                            .Append("  memcpy(&typed->").Append(field.SourceName)
                            .Append(", bytes + ").Append(canonical.TargetOffset)
                            .Append("u, sizeof(typed->").Append(field.SourceName)
                            .AppendLine("));");
                    }
                    else throw new InvalidDataException(
                        $"OSCFG_SCHEMA_VERSION: unsupported pointer root field {field.Key}");
                }
            }
            c.AppendLine("  *out_view = typed;")
                .AppendLine("  *out_view_bytes = used;")
                .AppendLine("  return codec_ok();")
                .AppendLine("}").AppendLine();
        }
    }

    private static void AppendPinPairMaterializer(StringBuilder c)
    {
        c.AppendLine("""
            static os_result codec_materialize_pin_pair(
                const uint8_t *bytes, uint32_t length,
                os_typed_arena_alloc_fn alloc, void *alloc_context,
                const void **out_view, uint32_t *out_view_bytes)
            {
              const uint32_t active_at = offsetof(os_pin_state_pair_options, active);
              const uint32_t sleep_at = offsetof(os_pin_state_pair_options, sleep);
              os_pin_state_options active;
              os_pin_state_options sleep;
              os_typed_pin_pair_view *typed;
              void *allocated;
              uint32_t has_sleep;
              uint32_t used = sizeof(os_typed_pin_pair_view);
              uint32_t active_bytes;
              uint32_t sleep_bytes = 0;
              os_result result;
              (void)length;
              memcpy(&active, bytes + active_at, sizeof(active));
              has_sleep = codec_u32(bytes,
                  offsetof(os_pin_state_pair_options, has_sleep));
              memset(&sleep, 0, sizeof(sleep));
              if (has_sleep != 0)
                {
                  memcpy(&sleep, bytes + sleep_at, sizeof(sleep));
                }

              if (active.settings_count > UINT32_MAX / sizeof(os_pin_setting) ||
                  has_sleep != 0 &&
                  sleep.settings_count > UINT32_MAX / sizeof(os_pin_setting))
                {
                  return codec_error(OS_INVALID_ARGUMENT, 0);
                }

              active_bytes = active.settings_count * sizeof(os_pin_setting);
              if (has_sleep != 0)
                {
                  sleep_bytes = sleep.settings_count * sizeof(os_pin_setting);
                  if (active_bytes != 0 && sleep_bytes != 0 &&
                      (uint64_t)active.settings_offset <
                          (uint64_t)sleep.settings_offset + sleep_bytes &&
                      (uint64_t)sleep.settings_offset <
                          (uint64_t)active.settings_offset + active_bytes)
                    {
                      return codec_error(OS_INVALID_ARGUMENT, 0);
                    }
                }

              if (active_bytes > UINT32_MAX - used ||
                  sleep_bytes > UINT32_MAX - used - active_bytes)
                {
                  return codec_error(OS_NO_MEMORY, 0);
                }

              result = alloc(alloc_context, sizeof(os_typed_pin_pair_view),
                             _Alignof(os_typed_pin_pair_view), &allocated);
              if (result.code != OS_OK) return result;
              if (allocated == NULL) return codec_error(OS_NO_MEMORY, 0);
              typed = (os_typed_pin_pair_view *)allocated;
              memset(typed, 0, sizeof(*typed));
              typed->has_sleep = has_sleep;
              typed->active.abi = active.abi;
              typed->active.abi.abi_size = sizeof(os_pin_state_descriptor);
              typed->active.resource_id = active.resource_id;
              typed->active.state = active.state;
              typed->active.shared_identical = active.shared_identical;
              typed->active.pin_count = active.settings_count;
              if (active_bytes != 0)
                {
                  result = alloc(alloc_context, active_bytes,
                                 _Alignof(os_pin_setting), &allocated);
                  if (result.code != OS_OK) return result;
                  if (allocated == NULL) return codec_error(OS_NO_MEMORY, 0);
                  memcpy(allocated, bytes + active.settings_offset, active_bytes);
                  typed->active.pins = allocated;
                }

              if (has_sleep != 0)
                {
                  typed->sleep.abi = sleep.abi;
                  typed->sleep.abi.abi_size = sizeof(os_pin_state_descriptor);
                  typed->sleep.resource_id = sleep.resource_id;
                  typed->sleep.state = sleep.state;
                  typed->sleep.shared_identical = sleep.shared_identical;
                  typed->sleep.pin_count = sleep.settings_count;
                  if (sleep_bytes != 0)
                    {
                      result = alloc(alloc_context, sleep_bytes,
                                     _Alignof(os_pin_setting), &allocated);
                      if (result.code != OS_OK) return result;
                      if (allocated == NULL) return codec_error(OS_NO_MEMORY, 0);
                      memcpy(allocated, bytes + sleep.settings_offset,
                             sleep_bytes);
                      typed->sleep.pins = allocated;
                    }
                }

              used += active_bytes + sleep_bytes;
              *out_view = typed;
              *out_view_bytes = used;
              return codec_ok();
            }

            os_result os_typed_generated_pin_state_view(const void *view,
                uint32_t view_bytes, uint32_t state,
                const os_pin_state_descriptor **out)
            {
              const os_typed_pin_pair_view *pair = view;
              if (view == NULL || out == NULL ||
                  view_bytes < sizeof(os_typed_pin_pair_view))
                {
                  return codec_error(OS_INVALID_ARGUMENT, 0);
                }

              if (state == OS_PIN_STATE_ACTIVE)
                {
                  *out = &pair->active;
                  return codec_ok();
                }

              if (state == OS_PIN_STATE_SLEEP && pair->has_sleep != 0)
                {
                  *out = &pair->sleep;
                  return codec_ok();
                }

              return codec_error(state == OS_PIN_STATE_SLEEP ?
                  OS_UNSUPPORTED : OS_INVALID_ARGUMENT, 0);
            }
            """);
    }

    private static void AppendMaterializerDispatcher(StringBuilder c,
        IReadOnlyList<SourceRecordProjection> records)
    {
        c.AppendLine("""
            os_result os_typed_generated_materialize(uint32_t binding_id,
                os_typed_source_key key, const void *canonical_block,
                uint32_t byte_length, os_typed_arena_alloc_fn alloc,
                void *alloc_context, const void **out_view,
                uint32_t *out_view_bytes)
            {
              const struct os_typed_source_root *root;
              const struct os_typed_source_record *record;
              const uint8_t *bytes = canonical_block;
              const void *view = NULL;
              uint32_t view_bytes = 0;
              void *allocated = NULL;
              os_result result;
              if (canonical_block == NULL || alloc == NULL || out_view == NULL ||
                  out_view_bytes == NULL)
                {
                  return codec_error(OS_INVALID_ARGUMENT, 0);
                }

              root = codec_root_find(binding_id, key);
              record = os_typed_source_record_find(key.namespace_binding_id,
                                                    key.record_id);
              if (root == NULL || record == NULL)
                {
                  return codec_error(OS_UNSUPPORTED, 0);
                }
              if (byte_length < record->canonical_size)
                {
                  return codec_error(OS_INVALID_ARGUMENT, 0);
                }
              if (root->fixed_size_only != 0 &&
                  byte_length != record->canonical_size)
                {
                  return codec_error(OS_INVALID_ARGUMENT, 0);
                }

              result = codec_validate_record(record, bytes, byte_length, 0,
                                             record->canonical_size, 0);
              if (result.code != OS_OK)
                {
                  return result;
                }

              if (root->materialize_mode == OS_TYPED_MATERIALIZE_BLOB)
                {
                  result = alloc(alloc_context, byte_length,
                                 root->view_alignment, &allocated);
                  if (result.code != OS_OK)
                    {
                      return result;
                    }

                  if (allocated == NULL)
                    {
                      return codec_error(OS_NO_MEMORY, 0);
                    }

                  memcpy(allocated, bytes, byte_length);
                  view = allocated;
                  view_bytes = byte_length;
                }
              else
                {
                  switch (key.namespace_binding_id)
                    {
            """);
        foreach (var namespaceGroup in records.Where(item => item.InputKind == "ROOT" &&
            MaterializeMode(item) != 1).GroupBy(item => item.Key.NamespaceBindingId))
        {
            c.Append("                    case ").Append(namespaceGroup.Key).AppendLine("u:")
                .AppendLine("                      switch (key.record_id)")
                .AppendLine("                        {");
            foreach (var record in namespaceGroup)
            {
                c.Append("                          case ").Append(record.Key.RecordId)
                    .Append("u: result = ")
                    .Append(record.RootInput?.MaterializeKind == "PIN_PAIR" ?
                        "codec_materialize_pin_pair" :
                        $"codec_materialize_{record.Key.NamespaceBindingId}_{record.Key.RecordId}")
                    .AppendLine("(bytes, byte_length, alloc, alloc_context,")
                    .AppendLine("                              &view, &view_bytes); break;");
            }
            c.AppendLine("                          default: return codec_error(OS_UNSUPPORTED, 0);")
                .AppendLine("                        }")
                .AppendLine("                      break;");
        }
        c.AppendLine("""
                    default: return codec_error(OS_UNSUPPORTED, 0);
                    }

                  if (result.code != OS_OK)
                    {
                      return result;
                    }
                }

              *out_view = view;
              *out_view_bytes = view_bytes;
              return codec_ok();
            }
            """);
    }

    private static void AppendValidatorDispatcher(StringBuilder c,
        IReadOnlyList<SourceRecordProjection> records)
    {
        var roots = records.Where(item => item.InputKind == "ROOT").ToArray();
        foreach (var root in roots)
        {
            var metadata = root.RootInput!;
            c.Append("extern os_result ").Append(metadata.ValidatorSymbol)
                .Append("(const ").Append(metadata.ViewCType)
                .AppendLine(" *view, uint32_t view_bytes);");
        }
        c.AppendLine("""

            os_result os_typed_generated_validate(uint32_t binding_id,
                os_typed_source_key key, const void *view,
                uint32_t view_bytes)
            {
              const struct os_typed_source_root *root;
              if (view == NULL || view_bytes == 0)
                {
                  return codec_error(OS_INVALID_ARGUMENT, 0);
                }

              root = codec_root_find(binding_id, key);
              if (root == NULL)
                {
                  return codec_error(OS_UNSUPPORTED, 0);
                }
              if (view_bytes < root->view_size)
                {
                  return codec_error(OS_INVALID_ARGUMENT, 0);
                }

              switch (key.namespace_binding_id)
                {
            """);
        foreach (var namespaceGroup in roots.GroupBy(root => root.Key.NamespaceBindingId))
        {
            c.Append("                case ").Append(namespaceGroup.Key).AppendLine("u:")
                .AppendLine("                  switch (key.record_id)")
                .AppendLine("                    {");
            foreach (var record in namespaceGroup)
            {
                var uartOnlyUnsupported = record.RootInput!.ValidatorSymbol is
                    "os_adc_validate_default" or "os_fmc_validate_options" or
                    "os_qspi_validate_options" or "os_spi_validate_default_config" or
                    "os_spi_validate_target_connection";
                if (uartOnlyUnsupported)
                    c.AppendLine("#ifdef OS_TYPED_CORE_UART_ONLY")
                        .Append("                      case ").Append(record.Key.RecordId)
                        .AppendLine("u: return codec_error(OS_UNSUPPORTED, 0);")
                        .AppendLine("#else");
                c.Append("                      case ").Append(record.Key.RecordId)
                    .Append("u: return ").Append(record.RootInput!.ValidatorSymbol)
                    .Append("((const ").Append(record.RootInput.ViewCType)
                    .AppendLine(" *)view, view_bytes);");
                if (uartOnlyUnsupported)
                    c.AppendLine("#endif");
            }
            c.AppendLine("                      default: return codec_error(OS_UNSUPPORTED, 0);")
                .AppendLine("                    }");
        }
        c.AppendLine("""
                default: return codec_error(OS_UNSUPPORTED, 0);
                }
            }
            """);
    }

    private static void AppendMaterializerCore(StringBuilder c, AbiSchema schema)
    {
        c.AppendLine("#define OS_TYPED_SCHEMA_MAJOR " + schema.Major + "u")
            .AppendLine("#define OS_TYPED_SCHEMA_MINOR " + schema.Minor + "u")
            .AppendLine("#define OS_TYPED_ABI_HEADER_RECORD 5u")
            .AppendLine("#define OS_TYPED_MATERIALIZE_BLOB 1u")
            .AppendLine("#define OS_TYPED_MATERIALIZE_POINTER 2u")
            .AppendLine("#define OS_TYPED_MATERIALIZE_VIEW 3u")
            .AppendLine("#define OS_TYPED_MATERIALIZE_PIN_PAIR 4u");
        c.AppendLine("""

            static os_result codec_error(uint32_t code, uint32_t field_id)
            {
              os_result result = { code, OS_DOMAIN_PLATFORM, 0, field_id };
              return result;
            }

            static os_result codec_ok(void)
            {
              return codec_error(OS_OK, 0);
            }

            static bool codec_range(uint32_t offset, uint32_t length,
                                    uint32_t total)
            {
              return offset <= total && length <= total - offset;
            }

            static uint32_t codec_u32(const uint8_t *bytes, uint32_t offset)
            {
              uint32_t value;
              memcpy(&value, bytes + offset, sizeof(value));
              return value;
            }

            static const struct os_typed_source_root *
            codec_root_find(uint32_t binding_id, os_typed_source_key key)
            {
              uint32_t i;
              for (i = 0; i < os_typed_source_root_count; i++)
                {
                  const struct os_typed_source_root *root =
                      &os_typed_source_roots[i];
                  if (root->namespace_binding_id != key.namespace_binding_id ||
                      root->record_id != key.record_id)
                    {
                      continue;
                    }

                  if (root->binding_id == binding_id)
                    {
                      return root;
                    }

                  if (root->binding_id == 0 && root->transport_local_id != 0 &&
                      binding_id >= OS_BINDING_SUBBINDING_BASE)
                    {
                      uint32_t local = binding_id - OS_BINDING_SUBBINDING_BASE;
                      if (local / OS_BINDING_FAMILY_STRIDE > 0 &&
                          local / OS_BINDING_FAMILY_STRIDE <= 27 &&
                          local % OS_BINDING_FAMILY_STRIDE ==
                              root->transport_local_id)
                        {
                          return root;
                        }
                    }
                }

              return NULL;
            }

            os_result os_typed_generated_default_root(uint32_t binding_id,
                uint32_t option_kind, os_typed_source_key *out_key)
            {
              const struct os_typed_source_root *matched = NULL;
              uint32_t i;
              if (out_key == NULL)
                {
                  return codec_error(OS_INVALID_ARGUMENT, 0);
                }

              for (i = 0; i < os_typed_source_root_count; i++)
                {
                  const struct os_typed_source_root *root =
                      &os_typed_source_roots[i];
                  bool selected = root->binding_id == binding_id;
                  if (!selected && root->binding_id == 0 &&
                      root->transport_local_id != 0 &&
                      binding_id >= OS_BINDING_SUBBINDING_BASE)
                    {
                      uint32_t local = binding_id - OS_BINDING_SUBBINDING_BASE;
                      selected = local / OS_BINDING_FAMILY_STRIDE > 0 &&
                                 local / OS_BINDING_FAMILY_STRIDE <= 27 &&
                                 local % OS_BINDING_FAMILY_STRIDE ==
                                     root->transport_local_id;
                    }

                  if (selected && root->option_kind == option_kind)
                    {
                      if (matched != NULL)
                        {
                          return codec_error(OS_CONFIG_CONFLICT, 0);
                        }

                      matched = root;
                    }
                }

              if (matched == NULL)
                {
                  return codec_error(OS_UNSUPPORTED, 0);
                }

              out_key->namespace_binding_id = matched->namespace_binding_id;
              out_key->record_id = matched->record_id;
              return codec_ok();
            }

            os_result os_typed_generated_root_binding_info(uint32_t binding_id,
                uint32_t *out_option_kind, uint16_t *out_major,
                uint16_t *out_minor)
            {
              const struct os_typed_source_root *matched = NULL;
              uint32_t i;
              if (out_option_kind == NULL || out_major == NULL ||
                  out_minor == NULL)
                {
                  return codec_error(OS_INVALID_ARGUMENT, 0);
                }

              for (i = 0; i < os_typed_source_root_count; i++)
                {
                  const struct os_typed_source_root *root =
                      &os_typed_source_roots[i];
                  bool selected = root->binding_id == binding_id;
                  if (!selected && root->binding_id == 0 &&
                      root->transport_local_id != 0 &&
                      binding_id >= OS_BINDING_SUBBINDING_BASE)
                    {
                      uint32_t local = binding_id - OS_BINDING_SUBBINDING_BASE;
                      selected = local / OS_BINDING_FAMILY_STRIDE > 0 &&
                                 local / OS_BINDING_FAMILY_STRIDE <= 27 &&
                                 local % OS_BINDING_FAMILY_STRIDE ==
                                     root->transport_local_id;
                    }

                  if (selected)
                    {
                      if (matched != NULL)
                        {
                          return codec_error(OS_CONFIG_CONFLICT, 0);
                        }

                      matched = root;
                    }
                }

              if (matched == NULL)
                {
                  return codec_error(OS_UNSUPPORTED, 0);
                }

              *out_option_kind = matched->option_kind;
              *out_major = matched->schema_major;
              *out_minor = matched->schema_minor;
              return codec_ok();
            }

            static const struct os_typed_source_record *
            codec_child_record(const struct os_typed_source_field *field)
            {
              return os_typed_source_record_find(
                  field->element_namespace_binding_id, field->element_record_id);
            }

            static const struct os_typed_source_field *
            codec_record_field(const struct os_typed_source_record *record,
                               uint32_t field_id)
            {
              uint32_t i;
              for (i = 0; i < record->field_count; i++)
                {
                  const struct os_typed_source_field *field =
                      &os_typed_source_fields[record->field_first + i];
                  if (field->field_id == field_id) return field;
                }

              return NULL;
            }

            static os_result codec_validate_record(
                const struct os_typed_source_record *record,
                const uint8_t *bytes, uint32_t length, uint32_t record_offset,
                uint32_t root_size, uint32_t depth)
            {
              uint32_t i;
              if (record == NULL || depth > os_typed_source_record_count ||
                  !codec_range(record_offset, record->canonical_size, length))
                {
                  return codec_error(OS_INVALID_ARGUMENT, 0);
                }

              for (i = 0; i < record->field_count; i++)
                {
                  const struct os_typed_source_field *field =
                      &os_typed_source_fields[record->field_first + i];
                  uint32_t at;
                  if (!codec_range(field->canonical_offset,
                                   field->canonical_width,
                                   record->canonical_size) ||
                      record_offset > UINT32_MAX - field->canonical_offset)
                    {
                      return codec_error(OS_INVALID_ARGUMENT, field->field_id);
                    }

                  at = record_offset + field->canonical_offset;
                  if (field->presence_field_id != 0)
                    {
                      const struct os_typed_source_field *presence =
                          codec_record_field(record, field->presence_field_id);
                      uint32_t present_at;
                      if (presence == NULL || presence->canonical_width != 4u ||
                          !codec_range(presence->canonical_offset, 4u,
                                       record->canonical_size) ||
                          record_offset > UINT32_MAX - presence->canonical_offset)
                        {
                          return codec_error(OS_INVALID_ARGUMENT, field->field_id);
                        }

                      present_at = record_offset + presence->canonical_offset;
                      if (codec_u32(bytes, present_at) != field->present_value)
                        {
                          uint32_t byte_index;
                          if (field->absent_all_zero == 0)
                            {
                              return codec_error(OS_INVALID_ARGUMENT,
                                                 field->field_id);
                            }

                          for (byte_index = 0;
                               byte_index < field->canonical_width; byte_index++)
                            {
                              if (bytes[at + byte_index] != 0)
                                {
                                  return codec_error(OS_INVALID_ARGUMENT,
                                                     field->field_id);
                                }
                            }

                          continue;
                        }
                    }
                  if (field->must_zero != 0)
                    {
                      uint32_t byte_index;
                      for (byte_index = 0;
                           byte_index < field->canonical_width; byte_index++)
                        {
                          if (bytes[at + byte_index] != 0)
                            {
                              return codec_error(OS_INVALID_ARGUMENT,
                                                 field->field_id);
                            }
                        }
                    }
                  if (field->value_kind == 3u &&
                      (field->canonical_width != 4u ||
                       codec_u32(bytes, at) > 1u))
                    {
                      return codec_error(OS_INVALID_ARGUMENT, field->field_id);
                    }

                  if (field->dtb_mode == OS_TYPED_DTB_ABI)
                    {
                      uint16_t major;
                      uint16_t minor;
                      if (field->canonical_width != sizeof(os_abi_header) ||
                          codec_u32(bytes, at) != record->canonical_size)
                        {
                          return codec_error(OS_INVALID_ARGUMENT, field->field_id);
                        }

                      memcpy(&major, bytes + at + 4u, sizeof(major));
                      memcpy(&minor, bytes + at + 6u, sizeof(minor));
                      if (major != OS_TYPED_SCHEMA_MAJOR ||
                          minor > OS_TYPED_SCHEMA_MINOR)
                        {
                          return codec_error(OS_VERSION_MISMATCH, field->field_id);
                        }

                      continue;
                    }

                  if (field->value_kind == 5u)
                    {
                      const struct os_typed_source_record *child =
                          codec_child_record(field);
                      os_result result;
                      if (child == NULL ||
                          child->canonical_size != field->canonical_width)
                        {
                          return codec_error(OS_INVALID_ARGUMENT, field->field_id);
                        }

                      result = codec_validate_record(child, bytes, length,
                          at, root_size, depth + 1u);
                      if (result.code != OS_OK)
                        {
                          return result;
                        }
                    }
                  else if (field->value_kind == 6u)
                    {
                      const struct os_typed_source_record *child =
                          codec_child_record(field);
                      uint32_t j;
                      if (child == NULL || field->array_length == 0 ||
                          child->canonical_size == 0 ||
                          field->array_length !=
                              field->canonical_width / child->canonical_size ||
                          field->canonical_width % child->canonical_size != 0)
                        {
                          return codec_error(OS_INVALID_ARGUMENT, field->field_id);
                        }

                      for (j = 0; j < field->array_length; j++)
                        {
                          os_result result = codec_validate_record(child,
                              bytes, length, at + j * child->canonical_size,
                              root_size, depth + 1u);
                          if (result.code != OS_OK)
                            {
                              return result;
                            }
                        }
                    }
                  else if (field->value_kind == 7u || field->value_kind == 8u)
                    {
                      const struct os_typed_source_record *child = NULL;
                      uint32_t offset;
                      uint32_t count;
                      uint32_t stride = 1;
                      uint32_t alignment = 1;
                      uint32_t j;
                      if (field->list_storage == OS_TYPED_LIST_SNAPSHOT_TABLE)
                        {
                          continue;
                        }
                      if (field->canonical_count_offset == 0 ||
                          !codec_range(field->canonical_count_offset, 4u,
                                       record->canonical_size))
                        {
                          return codec_error(OS_INVALID_ARGUMENT, field->field_id);
                        }

                      offset = codec_u32(bytes, at);
                      count = codec_u32(bytes,
                          record_offset + field->canonical_count_offset);
                      if (field->maximum_count != 0 &&
                          count > field->maximum_count)
                        {
                          return codec_error(OS_INVALID_ARGUMENT, field->field_id);
                        }

                      if (count == 0)
                        {
                          if (offset != 0)
                            {
                              return codec_error(OS_INVALID_ARGUMENT,
                                                 field->field_id);
                            }

                          continue;
                        }

                      if (field->value_kind == 7u)
                        {
                          if (field->element_value_kind == 1u ||
                              field->element_value_kind == 2u ||
                              field->element_value_kind == 3u)
                            {
                              stride = field->element_size;
                              alignment = field->element_alignment;
                            }
                          else
                            {
                              child = codec_child_record(field);
                              if (child == NULL)
                                {
                                  return codec_error(OS_UNSUPPORTED,
                                                     field->field_id);
                                }

                              stride = child->canonical_size;
                              alignment = child->canonical_alignment;
                            }
                        }

                      if (stride == 0 || alignment == 0 ||
                          count > (length - root_size) / stride ||
                          offset < root_size || offset % alignment != 0 ||
                          !codec_range(offset, count * stride, length) ||
                          field->value_kind == 8u &&
                          (!codec_range(offset, count + 1u, length) ||
                           bytes[offset + count] != 0 ||
                           memchr(bytes + offset, 0, count) != NULL))
                        {
                          return codec_error(OS_INVALID_ARGUMENT, field->field_id);
                        }

                      for (j = 0; j < i; j++)
                        {
                          const struct os_typed_source_field *previous =
                              &os_typed_source_fields[record->field_first + j];
                          uint32_t previous_offset;
                          uint32_t previous_count;
                          uint32_t previous_stride = 1u;
                          uint32_t previous_end;
                          uint32_t current_end = offset + count * stride +
                              (field->value_kind == 8u ? 1u : 0u);
                          if (previous->value_kind != 7u &&
                              previous->value_kind != 8u)
                            {
                              continue;
                            }
                          if (previous->list_storage ==
                              OS_TYPED_LIST_SNAPSHOT_TABLE)
                            {
                              continue;
                            }

                          previous_count = codec_u32(bytes, record_offset +
                              previous->canonical_count_offset);
                          if (previous_count == 0)
                            {
                              continue;
                            }

                          previous_offset = codec_u32(bytes, record_offset +
                              previous->canonical_offset);
                          if (previous->value_kind == 7u)
                            {
                              const struct os_typed_source_record *previous_child =
                                  codec_child_record(previous);
                              previous_stride = previous_child != NULL ?
                                  previous_child->canonical_size :
                                  previous->element_size;
                            }

                          previous_end = previous_offset +
                              previous_count * previous_stride +
                              (previous->value_kind == 8u ? 1u : 0u);
                          if (offset < previous_end &&
                              previous_offset < current_end)
                            {
                              return codec_error(OS_INVALID_ARGUMENT,
                                                 field->field_id);
                            }
                        }

                      if (child != NULL)
                        {
                          for (j = 0; j < count; j++)
                            {
                              os_result result = codec_validate_record(child,
                                  bytes, length, offset + j * stride,
                                  root_size, depth + 1u);
                              if (result.code != OS_OK)
                                {
                                  return result;
                                }
                            }
                        }
                    }
                }

              return codec_ok();
            }
            """);
    }

    private static uint ValueKind(string name) => name switch
    {
        "UNSIGNED" => 1, "SIGNED" => 2, "BOOL" => 3, "ENUM" => 4,
        "RECORD" => 5, "FIXED_ARRAY" => 6, "LIST" => 7, "UTF8" => 8,
        "COUNT_ALIAS" => 9, "RUNTIME_ONLY" => 10,
        _ => throw new InvalidDataException($"OSCFG_SCHEMA_VERSION: unknown value kind {name}")
    };
    private static uint InputKind(string name) => name switch
    {
        "ROOT" => 1, "NESTED" => 2, "PLATFORM_WIRE" => 3,
        _ => throw new InvalidDataException($"OSCFG_SCHEMA_VERSION: unknown input kind {name}")
    };
    private static uint SelectorKind(string name) => name switch
    {
        "default_index" => 1, "resource_id" => 2,
        "clock_node_id" => 3, "output_id" => 4,
        "descriptor" => 5, "session_default" => 6,
        _ => throw new InvalidDataException($"OSCFG_SCHEMA_VERSION: unknown selector kind {name}")
    };
    private static uint PointerClass(string name) => name switch
    {
        "none" => 0, "borrowed" => 1, "owned" => 2,
        "opaque_handle" => 3, "context" => 4,
        "function_pointer" => 5, "nested" => 6,
        _ => throw new InvalidDataException($"OSCFG_SCHEMA_VERSION: unknown pointer class {name}")
    };
    private static uint DtbMode(string name) => name switch
    {
        "ABI" => 1, "DERIVED" => 2, "NODE" => 3, "PROPERTY" => 4,
        _ => throw new InvalidDataException($"OSCFG_SCHEMA_VERSION: unknown DTB mode {name}")
    };
    private static uint MaterializeMode(SourceRecordProjection record)
    {
        if (record.RootInput?.MaterializeKind == "PIN_PAIR") return 4;
        if (record.RootInput?.ViewProjection is not null) return 3;
        if (record.Fields.Any(field => field.PointerClass == "borrowed"))
        {
            if (record.Fields.Any(field => field.PointerClass is not ("borrowed" or "none")))
                throw new InvalidDataException($"OSCFG_SCHEMA_VERSION: unsupported root pointer {record.Key}");
            return 2;
        }
        if (record.Fields.Any(field => field.PointerClass != "none"))
            throw new InvalidDataException($"OSCFG_SCHEMA_VERSION: unsupported root pointer {record.Key}");
        return 1;
    }

    private static bool HasVariablePayload(SourceRecordProjection record,
        IReadOnlyDictionary<SourceKey, SourceRecordProjection> sources,
        HashSet<SourceKey> active)
    {
        if (!active.Add(record.Key))
            throw new InvalidDataException($"OSCFG_SCHEMA_VERSION: cyclic input source {record.Key}");
        foreach (var field in record.Fields)
        {
            if (field.ValueKind == "UTF8" || field.ValueKind == "LIST" &&
                field.ListStorage == "option_payload")
            {
                active.Remove(record.Key);
                return true;
            }
            if (field.ValueKind is "RECORD" or "FIXED_ARRAY" &&
                field.ElementRecordRef is SourceKey child &&
                sources.TryGetValue(child, out var childRecord) &&
                HasVariablePayload(childRecord, sources, active))
            {
                active.Remove(record.Key);
                return true;
            }
        }
        active.Remove(record.Key);
        return false;
    }
    private static uint ListStorage(string name) => name switch
    {
        "none" => 0, "option_payload" => 1, "snapshot_table" => 2,
        _ => throw new InvalidDataException($"OSCFG_SCHEMA_VERSION: unknown list storage {name}")
    };
}
