namespace Nuttx.PlatformConfig.Schema;

public sealed record SliceSourceField(uint FieldId, SourceKey? ElementRecordRef);
public sealed record SliceSourceRecord(SourceKey Key, SourceKey TargetKey,
    ushort Major, ushort Minor, IReadOnlyList<SliceSourceField> Fields);
public sealed record CompiledSliceField(uint FieldId, uint SourceRecordId,
    uint TargetRecordId, uint ElementRecordId);
public sealed record CompiledSliceRecord(SourceKey Key, uint SliceRecordId,
    ushort Major, ushort Minor, IReadOnlyList<CompiledSliceField> Fields);
public sealed record CompiledProjectionSlice(uint BindingId,
    IReadOnlyList<CompiledSliceRecord> Records,
    IReadOnlyDictionary<uint, SourceKey> SourceKeysBySliceId,
    IReadOnlyDictionary<SourceKey, uint> SliceIdsBySourceKey);

public static class SourceSliceBuilder
{
    private static IReadOnlyDictionary<SourceKey, uint> CoreFixedLocalIds(
        AbiSchema schema, uint bindingId) =>
        schema.CoreSliceLocalIds.Where(item => item.BindingId == bindingId)
            .ToDictionary(item => item.SourceKey, item => item.SliceRecordId);

    public static IReadOnlyList<SliceSourceRecord> CoreRecords(AbiSchema schema)
    {
        var rows = new List<SliceSourceRecord>();
        rows.AddRange(schema.Records.Select(record => new SliceSourceRecord(
            record.Key, record.Key, schema.Major, schema.Minor,
            record.Fields.Select(field => new SliceSourceField(field.Id,
                field.ElementRecordRef)).ToArray())));
        rows.AddRange(schema.ProjectionPrimitives.Select(record => new SliceSourceRecord(
            record.Key, record.Key, schema.Major, schema.Minor,
            record.Fields.Select(field => new SliceSourceField(field.Id, null)).ToArray())));
        rows.AddRange(HostProjection.FromSourceRecords(schema).Select(record => new SliceSourceRecord(
            record.Key, record.TargetKey, schema.Major, schema.Minor,
            record.Fields.Select(field => new SliceSourceField(field.Key.FieldId,
                field.ElementRecordRef)).ToArray())));
        return rows;
    }

    public static CompiledProjectionSlice Build(AbiSchema schema, uint bindingId,
        ushort major, ushort minor, IReadOnlyList<SourceKey> roots,
        IReadOnlyList<SliceSourceRecord> sourceRecords)
    {
        if (schema is null || bindingId == 0 || roots.Count == 0 ||
            roots.Distinct().Count() != roots.Count)
            throw Bad("invalid compiled projection roots");
        var sources = sourceRecords.ToDictionary(record => record.Key);
        var included = new Dictionary<SourceKey, SliceSourceRecord>();
        var active = new HashSet<SourceKey>();
        void Visit(SourceKey key)
        {
            if (included.ContainsKey(key)) return;
            if (!sources.TryGetValue(key, out var source)) throw Bad($"missing source record {key}");
            if (source.Major != major || source.Minor > minor || !active.Add(key))
                throw Bad($"incompatible or cyclic source record {key}");
            if (source.TargetKey != key) Visit(source.TargetKey);
            foreach (var field in source.Fields)
                if (field.ElementRecordRef is SourceKey child) Visit(child);
            active.Remove(key);
            included.Add(key, source);
        }
        foreach (var root in roots) Visit(root);
        var packageBinding = roots.All(key => key.NamespaceBindingId == bindingId);

        var bySliceId = new Dictionary<uint, SourceKey>();
        var bySourceKey = new Dictionary<SourceKey, uint>();
        if (packageBinding)
        {
            foreach (var key in included.Keys)
            {
                var local = key.NamespaceBindingId == bindingId ? key.RecordId :
                    key.NamespaceBindingId == 0 ? 0x80000000u | key.RecordId :
                    throw Bad($"illegal cross-package import {key}");
                if (local == 0 || !bySliceId.TryAdd(local, key))
                    throw Bad($"duplicate projection local record ID {local}");
                bySourceKey.Add(key, local);
            }
        }
        else
        {
            if (included.Keys.Any(key => key.NamespaceBindingId != 0))
                throw Bad("core slice imports package source");
            foreach (var (key, local) in CoreFixedLocalIds(schema, bindingId))
            {
                if (!included.ContainsKey(key) || local is 0 or > 0x7fffffff ||
                    !bySliceId.TryAdd(local, key))
                    throw Bad($"invalid fixed core local record ID {key}:{local}");
                bySourceKey.Add(key, local);
            }
            uint next = 1;
            foreach (var key in included.Keys.OrderBy(key => key.RecordId))
            {
                if (bySourceKey.ContainsKey(key)) continue;
                while (bySliceId.ContainsKey(next)) next = checked(next + 1);
                if (next > 0x7fffffff) throw Bad("core local record ID overflow");
                bySliceId.Add(next, key);
                bySourceKey.Add(key, next);
                next = checked(next + 1);
            }
        }
        var records = included.Values.OrderBy(source => bySourceKey[source.Key])
            .Select(source => new CompiledSliceRecord(source.Key, bySourceKey[source.Key],
                source.Major, source.Minor,
                source.Fields.OrderBy(field => field.FieldId).Select(field =>
                    new CompiledSliceField(field.FieldId, bySourceKey[source.Key],
                        bySourceKey[source.TargetKey],
                        field.ElementRecordRef is SourceKey child ? bySourceKey[child] : 0))
                    .ToArray())).ToArray();
        return new(bindingId, records, bySliceId, bySourceKey);
    }

    private static InvalidDataException Bad(string reason) =>
        new($"OSCFG_SCHEMA_VERSION: {reason}");
}
