using System.Text.Json;
using Nuttx.PlatformConfig;
using Nuttx.PlatformConfig.Schema;

namespace Nuttx.PlatformConfig.Compiler;

internal static class SourceMapWriter
{
    private sealed record Entry(string? StableName, ulong? DeviceId,
        uint? DescriptorId, uint? BindingId, uint? OptionBindingId,
        SourceFieldKey Field, string CanonicalFieldPath,
        SourceOrigin Origin);

    internal static byte[] Emit(ConfigContext context,
        NormalizedGraph graph,
        CanonicalImage image)
    {
        var entries = new List<Entry>();
        var owners = new Dictionary<IConfigRecord, (string Name,
            ulong DeviceId, uint DescriptorId, uint BindingId)>(
            ReferenceEqualityComparer.Instance);
        foreach (var device in graph.Root.Devices)
        {
            var facts = context.DeviceFacts[device];
            var id = graph.DeviceIds[device];
            var owner = (facts.Identity.StableName, id.DeviceId,
                id.DescriptorId, facts.Identity.BindingId);
            owners.Add(device, owner);
            foreach (var entry in device.Defaults) owners.Add(entry, owner);
            foreach (var reference in device.ResourceRefs)
                owners.Add(reference, owner);
        }
        var seen = new HashSet<IConfigRecord>(ReferenceEqualityComparer.Instance);
        void Walk(IConfigRecord record, string path,
            uint? optionBindingId, bool children,
            (string Name, ulong DeviceId, uint DescriptorId,
                uint BindingId)? inheritedOwner = null,
            SourceOrigin? inheritedOrigin = null)
        {
            if (!seen.Add(record)) return;
            var projected = graph.Values.Project(record);
            var deviceOwned = owners.TryGetValue(record, out var owner);
            if (!deviceOwned && inheritedOwner is { } inherited)
            {
                owner = inherited;
                deviceOwned = true;
            }
            foreach (var field in projected.Projection.Fields)
            {
                var sourcePath = (path == "/" ? "" : path) + "/" +
                    field.SourceName.Replace('_', '-');
                var tracked = context.Origins.ForField(record,
                    field.SourceFieldKey) ?? inheritedOrigin;
                var origin = tracked is null ?
                    new SourceOrigin(context.SourcePath, 0, 0,
                        sourcePath, "") :
                    tracked with { FieldPath = sourcePath };
                entries.Add(new(deviceOwned ? owner.Name : null,
                    deviceOwned ? owner.DeviceId : null,
                    deviceOwned ? owner.DescriptorId : null,
                    deviceOwned ? owner.BindingId : null,
                    optionBindingId, field.SourceFieldKey,
                    sourcePath, origin));
            }
            if (!children) return;
            foreach (var field in projected.Projection.Fields)
            {
                if (!projected.Values.TryGetValue(field.SourceFieldKey.FieldId,
                        out var value) || value is null)
                    continue;
                var childPath = (path == "/" ? "" : path) + "/" +
                    field.SourceName.Replace('_', '-');
                var childOrigin = context.Origins.ForField(record,
                    field.SourceFieldKey) ?? inheritedOrigin;
                if (field.ValueKind == "RECORD" && value is IConfigRecord child)
                    Walk(child, childPath, optionBindingId, true,
                        deviceOwned ? owner : null, childOrigin);
                else if (field.ValueKind == "LIST" &&
                         value is IEnumerable<IConfigRecord> list)
                {
                    var index = 0;
                    foreach (var entry in list)
                        Walk(entry, childPath + "/" + index++,
                            optionBindingId, true,
                            deviceOwned ? owner : null, childOrigin);
                }
            }
        }
        Walk(graph.Root, "/", null, false);
        foreach (var table in image.Tables)
        {
            var index = 0;
            foreach (var record in table.Records)
                Walk(record, "/" + table.Name.Replace('_', '-') + "/" +
                    index++, null, false);
        }
        foreach (var (entry, root) in context.DefaultRoots)
            if (graph.DefaultIndices.TryGetValue(entry, out var index))
                Walk(root, $"/defaults/{index}/options",
                    entry.OptionBindingId, true, owners[entry]);
        foreach (var (resource, root) in context.ResourceRoots)
        {
            var facts = context.ResourceFacts[resource];
            var id = graph.DeviceIds.Values.Single(item =>
                item.StableName == facts.Provider.StableName);
            Walk(root, $"/resources/{resource.Kind}/{resource.Id}/options",
                facts.OptionBinding?.BindingId ??
                throw new InvalidDataException(
                    "OSCFG_BINDING_VERSION: resource option binding is absent"),
                true, (facts.Provider.StableName, id.DeviceId,
                    id.DescriptorId, facts.Provider.BindingId));
        }
        using var stream = new MemoryStream();
        using (var writer = new Utf8JsonWriter(stream))
        {
            writer.WriteStartObject();
            writer.WriteNumber("formatVersion", 1);
            writer.WritePropertyName("fields");
            writer.WriteStartArray();
            foreach (var item in entries.OrderBy(item =>
                         item.CanonicalFieldPath, StringComparer.Ordinal)
                     .ThenBy(item => item.Field.Record.NamespaceBindingId)
                     .ThenBy(item => item.Field.Record.RecordId)
                     .ThenBy(item => item.Field.FieldId))
            {
                writer.WriteStartObject();
                if (item.StableName is null) writer.WriteNull("stableName");
                else writer.WriteString("stableName", item.StableName);
                if (item.DeviceId is ulong deviceId)
                    writer.WriteString("deviceId", deviceId.ToString());
                else writer.WriteNull("deviceId");
                if (item.DescriptorId is uint descriptorId)
                    writer.WriteNumber("descriptorId", descriptorId);
                else writer.WriteNull("descriptorId");
                if (item.BindingId is uint bindingId)
                    writer.WriteNumber("bindingId", bindingId);
                else writer.WriteNull("bindingId");
                if (item.OptionBindingId is uint optionId)
                    writer.WriteNumber("optionBindingId", optionId);
                else writer.WriteNull("optionBindingId");
                writer.WriteNumber("sourceNamespaceBindingId",
                    item.Field.Record.NamespaceBindingId);
                writer.WriteNumber("sourceRecordId",
                    item.Field.Record.RecordId);
                writer.WriteNumber("sourceFieldId", item.Field.FieldId);
                writer.WriteString("canonicalFieldPath",
                    item.CanonicalFieldPath);
                writer.WritePropertyName("origin");
                writer.WriteStartObject();
                writer.WriteString("file", item.Origin.File);
                writer.WriteNumber("line", item.Origin.Line);
                writer.WriteNumber("column", item.Origin.Column);
                writer.WriteString("fieldPath", item.Origin.FieldPath);
                writer.WriteString("expression", item.Origin.Expression);
                writer.WriteEndObject();
                writer.WriteEndObject();
            }
            writer.WriteEndArray();
            writer.WritePropertyName("selectedInputFacts");
            writer.WriteStartArray();
            var chipSelectFields = context.SourceCatalog.Record(new SourceKey(0, 2130))
                .Fields.ToDictionary(item => item.Key.FieldId);
            foreach (var chipSelect in context.Target.SpiChipSelects.Values
                         .OrderBy(item => item.StableName, StringComparer.Ordinal))
            {
                var values = new[] { chipSelect.Selector, chipSelect.Kind,
                    chipSelect.PinProviderResourceId, chipSelect.PinId,
                    chipSelect.ActiveLevel, chipSelect.ModeMask,
                    chipSelect.WordBits, chipSelect.ExecutionMask,
                    chipSelect.MaxRateHz };
                for (uint id = 1; id <= (uint)values.Length; id++)
                {
                    writer.WriteStartObject();
                    writer.WriteString("stableName", chipSelect.StableName);
                    writer.WriteString("moduleTarget", chipSelect.ModuleTarget);
                    writer.WriteNumber("sourceNamespaceBindingId", 0);
                    writer.WriteNumber("sourceRecordId", 2130);
                    writer.WriteNumber("sourceFieldId", id);
                    writer.WriteString("sourceName", chipSelectFields[id].SourceName);
                    writer.WriteNumber("value", values[checked((int)id - 1)]);
                    writer.WriteString("targetInstances", chipSelect.SourcePath);
                    writer.WriteString("nativeHeader", chipSelect.NativeHeader);
                    writer.WriteString("nativeMacro", chipSelect.SourceMacros[id]);
                    writer.WriteEndObject();
                }
            }
            writer.WriteEndArray();
            writer.WriteEndObject();
        }
        return stream.ToArray();
    }
}
