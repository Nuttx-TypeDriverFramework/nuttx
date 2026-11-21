using System.Text.RegularExpressions;

namespace Nuttx.PlatformConfig.Schema;

public sealed record CanonicalFieldLayout(uint SourceFieldId, string Name,
    uint Offset, uint Width, uint Alignment);

public sealed record CanonicalRecordLayout(SourceKey SourceKey, string SourceCType,
    SourceKey TargetKey, string TargetCType,
    uint Size, uint Alignment, IReadOnlyList<CanonicalFieldLayout> Fields);

public static class CanonicalLayout
{
    private static readonly Dictionary<string, (uint Size, uint Align)> Primitives = new(StringComparer.Ordinal)
    {
        ["u8"] = (1, 1), ["u16"] = (2, 2), ["u32"] = (4, 4), ["u64"] = (8, 8),
        ["uint8_t"] = (1, 1), ["int8_t"] = (1, 1), ["char"] = (1, 1),
        ["uint16_t"] = (2, 2), ["int16_t"] = (2, 2),
        ["uint32_t"] = (4, 4), ["int32_t"] = (4, 4),
        ["uint64_t"] = (8, 8), ["int64_t"] = (8, 8)
    };

    public static IReadOnlyList<CanonicalRecordLayout> FromInputDefaults(AbiSchema schema)
    {
        var aliases = schema.Aliases.ToDictionary(item => item.Key, item => item.Value,
            StringComparer.Ordinal);
        foreach (var declaration in schema.Headers.SelectMany(header => header.Declarations)
            .Where(item => item.Kind == "alias"))
        {
            var match = Regex.Match(declaration.C,
                @"^typedef\s+([A-Za-z_][A-Za-z0-9_]*)\s+os_[A-Za-z0-9_]+\s*;$");
            if (!match.Success) throw new InvalidDataException($"OSCFG_SCHEMA_VERSION: invalid alias {declaration.Symbol}");
            aliases.Add(declaration.Symbol, match.Groups[1].Value);
        }
        var coreRecords = schema.Records.ToDictionary(item => item.Name,
            item => (item.Size, item.Alignment), StringComparer.Ordinal);
        var records = schema.Headers.SelectMany(header => header.Declarations)
            .Where(item => item.Kind == "record")
            .ToDictionary(item => item.Symbol, StringComparer.Ordinal);
        var cache = new Dictionary<string, (uint Size, uint Align,
            IReadOnlyList<CanonicalFieldLayout> Fields)>(StringComparer.Ordinal);

        (uint Size, uint Align) Extent(string cType, HashSet<string> active)
        {
            if (cType.Contains('*') || cType == "function_pointer")
                throw new InvalidDataException($"OSCFG_SCHEMA_VERSION: runtime pointer in canonical record {cType}");
            if (aliases.TryGetValue(cType, out var alias)) return Extent(alias, active);
            if (Primitives.TryGetValue(cType, out var primitive)) return primitive;
            if (coreRecords.TryGetValue(cType, out var core)) return core;
            if (records.ContainsKey(cType))
            {
                var record = Layout(cType, active);
                return (record.Size, record.Align);
            }
            throw new InvalidDataException($"OSCFG_SCHEMA_VERSION: unknown canonical type {cType}");
        }

        (uint Size, uint Align, IReadOnlyList<CanonicalFieldLayout> Fields) Layout(
            string name, HashSet<string> active)
        {
            if (cache.TryGetValue(name, out var known)) return known;
            if (!active.Add(name))
                throw new InvalidDataException($"OSCFG_SCHEMA_VERSION: recursive canonical record {name}");
            var source = records[name];
            uint offset = 0;
            uint alignment = source.Alignment == 0 ? 1 : source.Alignment;
            var fields = new List<CanonicalFieldLayout>();
            foreach (var field in source.SourceFields)
            {
                if (field.PointerClass != "none")
                    throw new InvalidDataException($"OSCFG_SCHEMA_VERSION: runtime field in canonical record {name}.{field.Name}");
                var (width, fieldAlign) = Extent(field.CType, active);
                if (source.RecordClass == "input_default" && source.CanonicalType.Length == 0 &&
                    fieldAlign == 8 && field.FieldAlignment != 8)
                    throw new InvalidDataException($"OSCFG_SCHEMA_VERSION: missing explicit 8-byte alignment {name}.{field.Name}");
                width = checked(width * (field.ArrayLength == 0 ? 1u : field.ArrayLength));
                if (uint.TryParse(field.Width, out var declaredWidth) && declaredWidth != width)
                    throw new InvalidDataException($"OSCFG_SCHEMA_VERSION: field width mismatch {name}.{field.Name}");
                if (field.Width.StartsWith("sizeof(", StringComparison.Ordinal) &&
                    field.Width != $"sizeof({field.CType})" +
                        (field.ArrayLength == 0 ? "" : $"*{field.ArrayLength}"))
                    throw new InvalidDataException($"OSCFG_SCHEMA_VERSION: symbolic width mismatch {name}.{field.Name}");
                offset = AlignTo(offset, fieldAlign);
                fields.Add(new(field.Id, field.Name, offset, width, fieldAlign));
                offset = checked(offset + width);
                alignment = Math.Max(alignment, fieldAlign);
            }
            active.Remove(name);
            var result = (AlignTo(offset, alignment), alignment,
                (IReadOnlyList<CanonicalFieldLayout>)fields);
            cache.Add(name, result);
            return result;
        }

        return records.Values.Where(item => item.RecordClass == "input_default")
            .OrderBy(item => item.RecordId)
            .Select(item =>
            {
                var targetName = item.CanonicalType.Length == 0 ? item.Symbol : item.CanonicalType;
                var target = records[targetName];
                var layout = Layout(targetName, new HashSet<string>(StringComparer.Ordinal));
                if (target.DeclaredSize != 0 && layout.Size != target.DeclaredSize ||
                    target.Alignment != 0 && layout.Align != target.Alignment)
                    throw new InvalidDataException($"OSCFG_SCHEMA_VERSION: canonical layout mismatch {targetName}");
                var sourceFields = item.SourceFields.ToDictionary(field => field.Name,
                    field => field.Id, StringComparer.Ordinal);
                var fields = layout.Fields.Select(field => field with
                {
                    SourceFieldId = sourceFields.TryGetValue(field.Name, out var sourceId) ? sourceId : 0
                }).ToArray();
                return new CanonicalRecordLayout(item.Key!.Value, item.Symbol,
                    target.Key!.Value, targetName, layout.Size, layout.Align, fields);
            }).ToArray();
    }

    private static uint AlignTo(uint value, uint alignment) =>
        checked((value + alignment - 1) / alignment * alignment);
}
