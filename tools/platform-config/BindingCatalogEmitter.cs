using System.Text;
using Nuttx.PlatformConfig;
using Nuttx.PlatformConfig.Schema;

namespace Nuttx.PlatformConfig.Compiler;

internal static class BindingCatalogEmitter
{
    private sealed record SliceRow(BindingIdentity Binding,
        CompiledProjectionSlice Slice, CanonicalRecordProjection Root,
        uint PropertyFirst, uint PropertyCount,
        uint RecordFirst, uint RecordCount,
        uint FieldFirst, uint FieldCount);

    internal static string Emit(ConfigPreflightResult inputs,
        SelectedTargetFacts selected, ConfigContext context, NormalizedGraph graph,
        CanonicalImage image)
    {
        var schema = inputs.Schema;
        var projections = CanonicalProjection.FromInputDefaults(schema)
            .ToDictionary(item => item.SourceKey);
        var package = selected.SelectedPackageHost;
        if (package is not null)
            projections.Add(package.Root, package.Projection);
        var sources = HostProjection.FromSourceRecords(schema)
            .ToDictionary(item => item.Key);
        var b0 = schema.Records.ToDictionary(item => item.Key);
        var primitives = schema.ProjectionPrimitives.ToDictionary(item =>
            item.Key);
        var core = CoreBindingTemplates.FromSchema(schema)
            .ToDictionary(item => item.BindingId);
        var sourceRecords = package is null ?
            SourceSliceBuilder.CoreRecords(schema) :
            package.SourceSliceRecords(schema);
        if (package is not null)
            foreach (var import in package.Imports)
                b0.Add(import.LocalKey, schema.Records.Single(item =>
                    item.Key == import.SourceKey));
        string SourceName(SourceKey key, uint fieldId) =>
            package is not null && key == package.Root ?
                package.Fields.Single(item => item.Key.FieldId == fieldId).SourceName :
                sources[key].Fields.Single(item =>
                    item.Key.FieldId == fieldId).SourceName;
        var propertyNames = new SortedSet<string>(StringComparer.Ordinal);
        var selectedSlices = new Dictionary<uint, CompiledProjectionSlice>();
        foreach (var binding in selected.Target.CompiledBindings)
        {
            var roots = binding.InputRoots;
            if (roots.Any(key => !projections.ContainsKey(key)))
                throw Bad($"selected package ROOT has no compiled projection {binding.BindingId}");
            var slice = core.TryGetValue(binding.BindingId, out var fixedCore) ?
                fixedCore.Slice : SourceSliceBuilder.Build(schema,
                    binding.BindingId, binding.SchemaMajor,
                    binding.SchemaMinor, roots, sourceRecords);
            if (!selectedSlices.TryAdd(binding.BindingId, slice))
                throw Bad($"duplicate selected binding {binding.BindingId}");
            foreach (var item in slice.Records)
            {
                if (!projections.TryGetValue(item.Key, out var projection))
                    continue;
                foreach (var sliceField in item.Fields)
                {
                    var field = projection.Fields.Single(value =>
                        value.SourceFieldKey.FieldId == sliceField.FieldId);
                    if (field.DtbProperty.Length != 0 &&
                        field.DtbMode is "PROPERTY" or "NODE")
                        propertyNames.Add(field.DtbProperty);
                }
            }
        }
        var nameOffsets = new Dictionary<string, uint>(StringComparer.Ordinal);
        var nameBytes = new List<byte>();
        foreach (var name in propertyNames)
        {
            nameOffsets.Add(name, checked((uint)nameBytes.Count));
            nameBytes.AddRange(Encoding.UTF8.GetBytes(name));
            nameBytes.Add(0);
        }
        var properties = new List<string>();
        var records = new List<string>();
        var fields = new List<string>();
        var bindings = new List<SliceRow>();
        foreach (var binding in selected.Target.CompiledBindings.OrderBy(item =>
                     item.BindingId))
        {
            var slice = selectedSlices[binding.BindingId];
            if (binding.InputRoots.Count != 1 ||
                !projections.TryGetValue(binding.InputRoots[0], out var root))
                throw Bad($"selected binding has no single canonical ROOT {binding.BindingId}");
            var propertyFirst = checked((uint)properties.Count);
            var recordFirst = checked((uint)records.Count);
            var fieldFirst = checked((uint)fields.Count);
            foreach (var item in slice.Records)
            {
                var rowFieldFirst = checked((uint)fields.Count);
                string cType;
                uint canonicalSize;
                uint canonicalAlign;
                if (projections.TryGetValue(item.Key, out var projection))
                {
                    cType = projection.SourceCType;
                    canonicalSize = projection.Size;
                    canonicalAlign = projection.Alignment;
                }
                else if (b0.TryGetValue(item.Key, out var fixedRecord))
                {
                    cType = fixedRecord.Name;
                    canonicalSize = fixedRecord.Size;
                    canonicalAlign = fixedRecord.Alignment;
                }
                else if (primitives.TryGetValue(item.Key, out var primitive))
                {
                    cType = primitive.CType;
                    canonicalSize = primitive.Size;
                    canonicalAlign = primitive.Alignment;
                }
                else throw Bad($"projection record has no source layout {item.Key}");
                foreach (var field in item.Fields)
                {
                    string runtimeOffset;
                    uint canonicalOffset;
                    uint width;
                    uint paired = 0;
                    uint maximum = 0;
                    string valueKind;
                    bool required = false;
                    if (projections.TryGetValue(item.Key, out var projected))
                    {
                        var mapped = projected.Fields.Single(value =>
                            value.SourceFieldKey.FieldId == field.FieldId);
                        runtimeOffset = $"offsetof({cType}, {SourceName(item.Key, field.FieldId)})";
                        canonicalOffset = mapped.TargetOffset;
                        width = mapped.TargetWidth;
                        paired = mapped.PairedCountFieldId;
                        maximum = mapped.MaximumCountValue != 0 ?
                            mapped.MaximumCountValue :
                            mapped.MaximumCountSource.Length != 0 ?
                            uint.MaxValue : 0;
                        valueKind = mapped.ValueKind;
                        required = mapped.Required;
                        if (mapped.DtbProperty.Length != 0 &&
                            mapped.DtbMode is "PROPERTY" or "NODE")
                        {
                            if (!nameOffsets.TryGetValue(mapped.DtbProperty,
                                    out var nameOffset))
                                throw Bad($"selected DTB property name is absent {mapped.SourceFieldKey}");
                            var unit = Unit(schema, mapped.Unit);
                            var countMax = mapped.ValueKind is "LIST" or "UTF8" ?
                                maximum : 1u;
                            properties.Add($"  {{ {nameOffset}u, {canonicalOffset}u, {width}u, {(required ? 1 : 0)}u, {countMax}u, {unit}u, {(required ? 1 : 0)}u, 0u }}");
                        }
                    }
                    else if (b0.TryGetValue(item.Key, out var fixedRecord))
                    {
                        var mapped = fixedRecord.Fields.Single(value =>
                            value.Id == field.FieldId);
                        runtimeOffset = $"offsetof({cType}, {mapped.Name})";
                        canonicalOffset = mapped.Offset;
                        width = mapped.Width;
                        valueKind = "UNSIGNED";
                    }
                    else
                    {
                        var mapped = primitives[item.Key].Fields.Single(value =>
                            value.Id == field.FieldId);
                        runtimeOffset = "0u";
                        canonicalOffset = mapped.Offset;
                        width = mapped.Width;
                        valueKind = mapped.ValueKind;
                    }
                    var primitiveBits = valueKind is "UNSIGNED" or "SIGNED" or
                        "BOOL" or "ENUM" ? checked(width * 8) : 0;
                    fields.Add($"  {{ {field.FieldId}u, {field.SourceRecordId}u, {field.TargetRecordId}u, {runtimeOffset}, {canonicalOffset}u, OS_TYPED_VALUE_{valueKind}, {primitiveBits}u, {paired}u, {field.ElementRecordId}u, {maximum}u, {(required ? "OS_TYPED_FIELD_REQUIRED" : "0u")}, 0u }}");
                }
                records.Add($"  {{ {item.SliceRecordId}u, {item.Major}u, {item.Minor}u, {rowFieldFirst}u, {item.Fields.Count}u, {canonicalSize}u, {canonicalAlign}u, sizeof({cType}), _Alignof({cType}), 0u, 0u }}");
            }
            bindings.Add(new(binding, slice, root, propertyFirst,
                checked((uint)properties.Count - propertyFirst),
                recordFirst, checked((uint)records.Count - recordFirst),
                fieldFirst, checked((uint)fields.Count - fieldFirst)));
            if (package is not null && binding.BindingId == package.Binding.BindingId &&
                (slice.Records.Count != package.SliceRecordCount ||
                 slice.Records.Sum(item => item.Fields.Count) != package.SliceFieldCount))
                throw Bad("selected package C projection slice differs from Host projection");
        }
        var c = new StringBuilder();
        c.Append("/* Selected compiled catalog and one BSP boot entry. */\n")
            .Append("#include <nuttx/typed/platform.h>\n")
            .Append("#include <nuttx/typed/spi.h>\n")
            .Append("#include <nuttx/typed/bsp.h>\n")
            .Append("#include <generated/typed/typed_source_projection.h>\n")
            .Append("#include \"drivers/typed/config/internal.h\"\n")
            .Append("#include \"drivers/typed/config/generated_internal.h\"\n")
            .Append("#include \"drivers/typed/config/config_coordinator.h\"\n")
            .Append("#include \"drivers/typed/core/internal.h\"\n")
            .Append("#include <stddef.h>\n#include <string.h>\n");
        if (package is not null)
            c.Append("#include \"").Append(package.SchemaHeader.Replace('\\', '/'))
                .Append("\"\n");
        var board = inputs.Modules.Modules.Single(module =>
            module.Definition.Kind == "BOARD");
        var bootContract = board.Definition.Board;
        if (bootContract is null ||
            !Identifier(bootContract.BootOpsRegisterSymbol))
            throw Bad("selected Board boot ops export is not pinned");
        var bootHeader = Path.GetFullPath(Path.Combine(
            Path.GetDirectoryName(board.MetadataPath)!,
            bootContract.BootOpsRegisterHeader));
        if (!File.Exists(bootHeader))
            throw Bad("selected Board boot ops header is missing");
        c.Append("#include \"").Append(bootHeader.Replace('\\', '/'))
            .Append("\"\n");
        var hasHeapAdmit = bootContract.HeapAdmitHeader is not null;
        if (hasHeapAdmit)
        {
            if (bootContract.HeapAdmitPrecheckSymbol is not string precheck ||
                bootContract.HeapAdmitApplySymbol is not string apply ||
                bootContract.HeapAdmitPostcheckSymbol is not string postcheck ||
                !Identifier(precheck) || !Identifier(apply) ||
                !Identifier(postcheck))
                throw Bad("selected Board heap admit exports are incomplete");
            var heapHeader = Path.GetFullPath(Path.Combine(
                Path.GetDirectoryName(board.MetadataPath)!,
                bootContract.HeapAdmitHeader!));
            if (!File.Exists(heapHeader))
                throw Bad("selected Board heap admit header is missing");
            c.Append("#include \"").Append(heapHeader.Replace('\\', '/'))
                .Append("\"\n");
            if (bootContract.InternalUsageHeader is not string usageHeaderRel ||
                bootContract.InternalOccupiedSymbol is not string occupied ||
                !Identifier(occupied))
                throw Bad("external heap Board lacks actual internal occupancy export");
            var usageHeader = Path.GetFullPath(Path.Combine(
                Path.GetDirectoryName(board.MetadataPath)!, usageHeaderRel));
            if (!File.Exists(usageHeader))
                throw Bad("selected Board internal usage header is missing");
            c.Append("#include \"").Append(usageHeader.Replace('\\', '/'))
                .Append("\"\n");
        }
        c.Append("const unsigned char os_generated_property_names[] = { ")
            .Append(string.Join(", ", nameBytes.Select(item => $"0x{item:X2}")))
            .Append(" };\n");
        EmitArray(c, "os_platform_property_map", "os_generated_property_maps",
            properties);
        EmitArray(c, "os_platform_record_projection", "os_generated_record_projections",
            records);
        EmitArray(c, "os_platform_field_projection", "os_generated_field_projections",
            fields);
        c.Append("static const os_platform_binding_entry g_selected_bindings[] = {\n");
        foreach (var item in bindings)
            c.Append("  { { sizeof(os_platform_binding_entry), 1u, 0u }, ")
                .Append(item.Binding.BindingId).Append("u, ")
                .Append(item.Binding.FamilyId).Append("u, ")
                .Append(item.Binding.SchemaMajor).Append("u, ")
                .Append(item.Binding.SchemaMinor).Append("u, ")
                .Append(item.Root.Size).Append("u, ")
                .Append(item.Root.Alignment).Append("u, ")
                .Append(item.Binding.OptionKind).Append("u, ")
                .Append(item.PropertyFirst).Append("u, ")
                .Append(item.PropertyCount).Append("u, ")
                .Append(item.RecordFirst).Append("u, ")
                .Append(item.RecordCount).Append("u, ")
                .Append(item.FieldFirst).Append("u, ")
                .Append(item.FieldCount)
                .Append("u, ")
                .Append(inputs.Modules.Bindings.SingleOrDefault(binding =>
                    binding.BindingId == item.Binding.BindingId)?.ExecutionRoute ==
                    "FORWARDED" ?
                    "OS_PLATFORM_BINDING_FLAG_FORWARDED" : "0u")
                .Append(", 0u },\n");
        c.Append("};\n")
            .Append("os_result os_platform_binding_get(uint32_t binding_id, ")
            .Append("os_platform_binding_entry *out)\n{\n")
            .Append("  uint32_t i;\n")
            .Append("  os_result result = { OS_NOT_FOUND, OS_DOMAIN_PLATFORM, 0, 0 };\n")
            .Append("  if (out == NULL) { result.code = OS_INVALID_ARGUMENT; return result; }\n")
            .Append("  if (out->abi.abi_size < sizeof(*out) || out->abi.abi_major != 1u)\n")
            .Append("    { result.code = OS_VERSION_MISMATCH; return result; }\n")
            .Append("  for (i = 0; i < sizeof(g_selected_bindings) / sizeof(g_selected_bindings[0]); i++)\n")
            .Append("    if (g_selected_bindings[i].binding_id == binding_id)\n")
            .Append("      { *out = g_selected_bindings[i]; result.code = OS_OK; return result; }\n")
            .Append("  return result;\n}\n");
        EmitSpiChipSelects(c, context, graph);
        EmitInstances(c, context, graph);
        if (hasHeapAdmit)
            c.Append("os_result os_generated_platform_heap_precheck(\n")
            .Append("    os_backing_id backing_id, uintptr_t cpu_base, size_t length,\n")
            .Append("    const os_platform_report_view *observed)\n{\n  return ")
            .Append(bootContract.HeapAdmitPrecheckSymbol)
            .Append("(backing_id, cpu_base, length, observed);\n}\n")
            .Append("void os_generated_platform_heap_apply(\n")
            .Append("    os_backing_id backing_id, uintptr_t cpu_base, size_t length)\n{\n  ")
            .Append(bootContract.HeapAdmitApplySymbol)
            .Append("(backing_id, cpu_base, length);\n}\n")
            .Append("os_result os_generated_platform_heap_postcheck(\n")
            .Append("    os_backing_id backing_id, uintptr_t cpu_base, size_t length)\n{\n  return ")
            .Append(bootContract.HeapAdmitPostcheckSymbol)
            .Append("(backing_id, cpu_base, length);\n}\n")
            .Append("os_result os_generated_platform_internal_occupied_bytes(uint64_t *out)\n{\n  return ")
            .Append(bootContract.InternalOccupiedSymbol)
            .Append("(out);\n}\n");
        c.Append("extern const os_platform_description *const os_generated_platform_description;\n")
            .Append("os_result os_generated_platform_boot(os_deadline deadline)\n{\n")
            .Append("  os_platform_snapshot *snapshot = NULL;\n")
            .Append("  os_result result = os_platform_description_load_static(\n")
            .Append("      os_generated_platform_description,\n")
            .Append("      os_generated_platform_description->total_size, &snapshot);\n")
            .Append("  if (result.code != OS_OK) return result;\n")
            .Append("  result = ").Append(bootContract.BootOpsRegisterSymbol)
            .Append("();\n")
            .Append("  if (result.code == OS_OK)\n")
            .Append("    result = os_typed_config_boot_start(snapshot, deadline);\n")
            .Append("  { os_result released = os_platform_snapshot_release(snapshot);\n")
            .Append("    if (result.code == OS_OK) result = released; }\n")
            .Append("  return result;\n}\n");
        return c.ToString();
    }

    private static void EmitSpiChipSelects(StringBuilder c,
        ConfigContext context, NormalizedGraph graph)
    {
        var selected = context.Target.SpiChipSelects.Values
            .Where(item => graph.DeviceIds.Values.Any(id =>
                id.StableName == item.ControllerStableName))
            .OrderBy(item => item.ControllerStableName, StringComparer.Ordinal)
            .ThenBy(item => item.Selector).ToArray();
        c.Append("struct os_generated_spi_chip_select_entry {\n")
            .Append("  uint64_t controller_device_id;\n")
            .Append("  os_spi_chip_select_target_fact fact;\n};\n")
            .Append("static const struct os_generated_spi_chip_select_entry ")
            .Append("g_selected_spi_chip_selects[")
            .Append(Math.Max(1, selected.Length)).Append("] = {\n");
        if (selected.Length == 0) c.Append("  { 0 },\n");
        foreach (var cs in selected)
        {
            var controller = graph.DeviceIds.Values.Single(item =>
                item.StableName == cs.ControllerStableName);
            c.Append("  { UINT64_C(").Append(controller.DeviceId)
                .Append("), { ").Append(cs.Selector).Append("u, ")
                .Append(cs.Kind).Append("u, ")
                .Append(cs.PinProviderResourceId).Append("u, ")
                .Append(cs.PinId).Append("u, ")
                .Append(cs.ActiveLevel).Append("u, ")
                .Append(cs.ModeMask).Append("u, ")
                .Append(cs.WordBits).Append("u, ")
                .Append(cs.ExecutionMask).Append("u, ")
                .Append(cs.MaxRateHz).Append("u } },\n");
        }
        c.Append("};\n")
            .Append("const os_spi_chip_select_target_fact *\n")
            .Append("os_generated_spi_chip_select_lookup(uint64_t controller_device_id,\n")
            .Append("    uint32_t chip_select_id);\n")
            .Append("const os_spi_chip_select_target_fact *\n")
            .Append("os_generated_spi_chip_select_lookup(uint64_t controller_device_id,\n")
            .Append("    uint32_t chip_select_id)\n{\n")
            .Append("  uint32_t i;\n")
            .Append("  for (i = 0; i < ").Append(selected.Length).Append("u; ++i)\n")
            .Append("    if (g_selected_spi_chip_selects[i].controller_device_id ==\n")
            .Append("            controller_device_id &&\n")
            .Append("        g_selected_spi_chip_selects[i].fact.chip_select_id ==\n")
            .Append("            chip_select_id)\n")
            .Append("      return &g_selected_spi_chip_selects[i].fact;\n")
            .Append("  return NULL;\n}\n");
    }

    private static void EmitInstances(StringBuilder c,
        ConfigContext context, NormalizedGraph graph)
    {
        var referencedProviders = graph.Root.Resources.Select(item =>
            context.Target.Resources[new ResourceKey(item.Kind,
                new ResourceId(item.Id))].Provider.StableName)
            .ToHashSet(StringComparer.Ordinal);
        var selectedDevices = graph.Root.Devices.Where(item => item.Enabled)
            .Where(item => context.EffectiveDevices.TryGetValue(
                    graph.DeviceIds[item].StableName, out var facts) &&
                (facts.Identity.FamilyId != 0 ||
                 referencedProviders.Contains(facts.Identity.StableName)))
            .ToArray();
        int Depth(DeviceDescription device, HashSet<string> visiting)
        {
            var facts = context.EffectiveDevices[graph.DeviceIds[device].StableName];
            if (facts.Parent is null) return 0;
            if (!visiting.Add(facts.Identity.StableName))
                throw Bad("selected device parent cycle");
            var parent = selectedDevices.SingleOrDefault(item =>
                graph.DeviceIds[item].StableName == facts.Parent.StableName) ??
                throw Bad("selected device parent is absent from registration graph");
            var depth = checked(1 + Depth(parent, visiting));
            visiting.Remove(facts.Identity.StableName);
            return depth;
        }
        var devices = selectedDevices.OrderBy(item => Depth(item,
                new HashSet<string>(StringComparer.Ordinal)))
            .ThenBy(item => graph.DeviceIds[item].DeviceId).ToArray();
        foreach (var device in devices)
        {
            var id = graph.DeviceIds[device];
            var facts = context.EffectiveDevices[id.StableName];
            if (facts.Identity.FamilyId == 0)
            {
                if (facts.Identity.BindingId != 0 ||
                    facts.Identity.BindingRole != 0 ||
                    facts.Interfaces.Count != 0)
                    throw Bad($"invalid selected provider metadata {id.StableName}");
                continue;
            }
        }
        c.Append("os_result os_generated_platform_instances_register(\n")
            .Append("    const os_platform_snapshot *snapshot)\n{\n")
            .Append("  const os_platform_resource *resources;\n")
            .Append("  const os_platform_dependency *dependencies;\n")
            .Append("  const os_platform_device *devices;\n")
            .Append("  uint32_t resource_count, dependency_count, device_count, i;\n")
            .Append("  const char *path;\n")
            .Append("  const char *const *aliases;\n")
            .Append("  uint32_t alias_count;\n")
            .Append("  uint32_t template_row_count;\n")
            .Append("  struct os_typed_registry_instance instance;\n")
            .Append("  os_result result = os_typed_config_snapshot_tables(snapshot,\n")
            .Append("      &resources, &resource_count, &dependencies, &dependency_count,\n")
            .Append("      &devices, &device_count);\n")
            .Append("  if (result.code != OS_OK) return result;\n")
            .Append("  (void)resources; (void)resource_count;\n")
            .Append("  (void)dependencies; (void)dependency_count;\n");
        foreach (var device in devices)
        {
            var id = graph.DeviceIds[device];
            var facts = context.EffectiveDevices[id.StableName];
            var suffix = id.DescriptorId;
            var parent = facts.Parent is null ? 0UL :
                graph.DeviceIds.Values.Single(item =>
                    item.StableName == facts.Parent.StableName).DeviceId;
            c.Append("  for (i = 0; i < device_count; i++)\n")
                .Append("    if (devices[i].device_id == UINT64_C(")
                .Append(id.DeviceId).Append(")) break;\n")
                .Append("  if (i == device_count || !devices[i].enabled)\n")
                .Append("    { result.code = OS_CONFIG_CONFLICT; return result; }\n")
                .Append("  result = os_typed_config_snapshot_string(snapshot,\n")
                .Append("      devices[i].path, &path);\n")
                .Append("  if (result.code != OS_OK) return result;\n")
                .Append("  result = os_typed_config_snapshot_alias_paths(snapshot,\n")
                .Append("      devices[i].device_id, &aliases, &alias_count);\n")
                .Append("  if (result.code != OS_OK) return result;\n")
                .Append("  memset(&instance, 0, sizeof(instance));\n")
                .Append("  instance.device_id = UINT64_C(").Append(id.DeviceId)
                .Append(");\n  instance.parent_device_id = UINT64_C(")
                .Append(parent).Append(");\n")
                .Append("  instance.generation = UINT64_C(1);\n")
                .Append("  instance.descriptor_id = ").Append(suffix)
                .Append("u;\n  instance.family_id = ")
                .Append(facts.Identity.FamilyId).Append("u;\n")
                .Append("  instance.binding_id = ")
                .Append(facts.Identity.BindingId).Append("u;\n")
                .Append("  instance.role = ")
                .Append(facts.Identity.BindingRole).Append("u;\n")
                .Append("  instance.state = OS_DEVICE_STATE_REGISTERED;\n")
                .Append("  instance.path = path;\n")
                .Append("  instance.aliases = aliases;\n")
                .Append("  instance.alias_count = alias_count;\n")
                .Append("  result = os_typed_config_snapshot_interfaces_get(snapshot,\n")
                .Append("      instance.descriptor_id, &instance.interfaces,\n")
                .Append("      &instance.interface_count, &instance.template_rows,\n")
                .Append("      &template_row_count);\n")
                .Append("  if (result.code != OS_OK) return result;\n")
                .Append("  result = os_typed_registry_register_static(&instance, snapshot);\n")
                .Append("  if (result.code != OS_OK) return result;\n");
        }
        c.Append("  result.code = OS_OK; result.domain = OS_DOMAIN_PLATFORM;\n")
            .Append("  result.flags = 0; result.detail = 0; return result;\n}\n");
        c.Append("os_result os_generated_platform_registered_states(\n")
            .Append("    const os_platform_snapshot *snapshot, os_registry_publish_state *rows,\n")
            .Append("    uint32_t capacity, uint32_t *count)\n{\n")
            .Append("  const os_platform_resource *resources;\n")
            .Append("  const os_platform_dependency *dependencies;\n")
            .Append("  const os_platform_device *devices;\n")
            .Append("  uint32_t resource_count, dependency_count, device_count, i;\n")
            .Append("  os_result result;\n")
            .Append("  if (snapshot == NULL || rows == NULL || count == NULL)\n")
            .Append("    { result = (os_result){ OS_INVALID_ARGUMENT, OS_DOMAIN_PLATFORM, 0, 0 }; return result; }\n")
            .Append("  if (capacity < ").Append(devices.Length)
            .Append("u)\n    { result = (os_result){ OS_NO_MEMORY, OS_DOMAIN_PLATFORM, 0, 0 }; return result; }\n")
            .Append("  result = os_typed_config_snapshot_tables(snapshot, &resources,\n")
            .Append("      &resource_count, &dependencies, &dependency_count,\n")
            .Append("      &devices, &device_count);\n")
            .Append("  if (result.code != OS_OK) return result;\n")
            .Append("  (void)resources; (void)resource_count;\n")
            .Append("  (void)dependencies; (void)dependency_count;\n");
        for (var index = 0; index < devices.Length; index++)
        {
            var id = graph.DeviceIds[devices[index]];
            c.Append("  for (i = 0; i < device_count; i++)\n")
                .Append("    if (devices[i].device_id == UINT64_C(")
                .Append(id.DeviceId).Append(")) break;\n")
                .Append("  if (i == device_count || !devices[i].enabled)\n")
                .Append("    { result.code = OS_CONFIG_CONFLICT; return result; }\n")
                .Append("  rows[").Append(index)
                .Append("].device_id = UINT64_C(").Append(id.DeviceId)
                .Append(");\n  rows[").Append(index)
                .Append("].state = OS_DEVICE_STATE_REGISTERED;\n  rows[")
                .Append(index).Append("].reserved = 0;\n  rows[")
                .Append(index).Append("].reason = (os_result){ OS_OK, OS_DOMAIN_PLATFORM, 0, 0 };\n");
        }
        c.Append("  *count = ").Append(devices.Length)
            .Append("u;\n  result = (os_result){ OS_OK, OS_DOMAIN_PLATFORM, 0, 0 };\n")
            .Append("  return result;\n}\n");
    }

    private static void EmitArray(StringBuilder c, string type,
        string name, IReadOnlyList<string> rows)
    {
        c.Append("const ").Append(type).Append(' ').Append(name)
            .Append('[').Append(Math.Max(1, rows.Count))
            .Append("] = {\n");
        if (rows.Count == 0) c.Append("  { 0 },\n");
        else foreach (var row in rows) c.Append(row).Append(",\n");
        c.Append("};\n");
    }

    private static uint Unit(AbiSchema schema, string source)
    {
        var header = schema.Headers.Single(item => item.Path.Replace('\\', '/')
            == "include/nuttx/typed/platform.h");
        var name = "OS_PLATFORM_PROPERTY_UNIT_" + source.ToUpperInvariant();
        return header.Constants.TryGetValue(name, out var value) ? value :
            throw Bad($"unknown property unit {source}");
    }

    private static bool Identifier(string value) =>
        value.Length != 0 && (char.IsLetter(value[0]) || value[0] == '_') &&
        value.Skip(1).All(character => char.IsLetterOrDigit(character) ||
            character == '_');

    private static InvalidDataException Bad(string detail) =>
        new($"OSCFG_BINDING_VERSION: {detail}");
}
