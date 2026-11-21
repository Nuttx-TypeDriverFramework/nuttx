namespace Nuttx.PlatformConfig.Schema;

public sealed record CanonicalFieldProjection(
    SourceFieldKey SourceFieldKey, string SourceName,
    SourceKey TargetKey, string TargetFieldName, uint TargetOffset,
    uint TargetWidth, uint? CountOffset, string ValueKind,
    bool MustZero, bool Required, string HostName, string Unit,
    string DtbMode, string DtbProperty,
    string ListStorage,
    uint PairedCountFieldId, SourceKey? ElementRecordRef,
    uint ElementSize, uint ElementAlignment, string ElementValueKind,
    string ElementDtbProperty,
    string MaximumCountSource,
    uint MaximumCountValue,
    ushort IntroducedMajor, ushort IntroducedMinor,
    uint PresenceFieldId, uint PresentValue, string AbsentEncoding,
    string SpanBase);

public sealed record CanonicalRecordProjection(
    SourceKey SourceKey, string SourceCType,
    SourceKey TargetKey, string TargetCType,
    uint Size, uint Alignment,
    IReadOnlyList<CanonicalFieldProjection> Fields);

public static class CanonicalProjection
{
    public static IReadOnlyList<CanonicalRecordProjection> FromInputDefaults(AbiSchema schema)
    {
        var layouts = CanonicalLayout.FromInputDefaults(schema)
            .ToDictionary(item => item.SourceKey);
        var primitives = schema.ProjectionPrimitives.ToDictionary(item => item.Key);
        var fixedRecords = schema.Records.ToDictionary(item => item.Key);
        var records = schema.Headers.SelectMany(header => header.Declarations)
            .Where(item => item.RecordClass == "input_default")
            .OrderBy(item => item.NamespaceBindingId).ThenBy(item => item.RecordId);
        var projections = new List<CanonicalRecordProjection>();
        foreach (var source in records)
        {
            var layout = layouts[source.Key!.Value];
            var targets = layout.Fields.ToDictionary(item => item.Name,
                StringComparer.Ordinal);
            var fields = new List<CanonicalFieldProjection>();
            foreach (var field in source.SourceFields)
            {
                var targetName = field.CanonicalField.EndsWith(".count", StringComparison.Ordinal) ?
                    field.CanonicalField[..^".count".Length] : field.CanonicalField;
                if (!targets.TryGetValue(targetName, out var target))
                    throw new InvalidDataException($"OSCFG_SCHEMA_VERSION: missing canonical field {source.Symbol}.{field.Name}");
                var targetOffset = field.CanonicalField.EndsWith(".count", StringComparison.Ordinal) ?
                    checked(target.Offset + 4) : target.Offset;
                var targetWidth = field.CanonicalField.EndsWith(".count", StringComparison.Ordinal) ?
                    4u : target.Width;
                uint? countOffset = null;
                if (field.ValueKind is "LIST" or "UTF8")
                {
                    if (field.ValueKind == "UTF8" && target.Width == 8)
                        countOffset = checked(target.Offset + 4);
                    else if (field.PairedCountFieldId != 0)
                    {
                        var paired = source.SourceFields.Single(item => item.Id == field.PairedCountFieldId);
                        if (layout.TargetCType != source.Symbol &&
                            field.CanonicalField == targetName && target.Width == 8)
                            countOffset = checked(target.Offset + 4);
                        else if (targets.TryGetValue(paired.CanonicalField, out var countTarget))
                            countOffset = countTarget.Offset;
                        else
                            throw new InvalidDataException($"OSCFG_SCHEMA_VERSION: missing count field {source.Symbol}.{field.Name}");
                    }
                    else if (target.Width == 8)
                        countOffset = checked(target.Offset + 4);
                    else
                        throw new InvalidDataException($"OSCFG_SCHEMA_VERSION: unpaired list {source.Symbol}.{field.Name}");
                }
                uint elementSize = 0;
                uint elementAlignment = 0;
                var elementValueKind = "none";
                var elementDtbProperty = "";
                if (field.ElementRecordRef is SourceKey elementKey)
                {
                    if (primitives.TryGetValue(elementKey, out var primitive))
                    {
                        elementSize = primitive.Size;
                        elementAlignment = primitive.Alignment;
                        elementValueKind = primitive.Fields.Single().ValueKind;
                        elementDtbProperty = primitive.Fields.Single().DtbProperty;
                    }
                    else if (layouts.TryGetValue(elementKey, out var element))
                    {
                        elementSize = element.Size;
                        elementAlignment = element.Alignment;
                        elementValueKind = "RECORD";
                    }
                    else if (fixedRecords.TryGetValue(elementKey, out var fixedRecord))
                    {
                        elementSize = fixedRecord.Size;
                        elementAlignment = fixedRecord.Alignment;
                        elementValueKind = "RECORD";
                    }
                    else throw new InvalidDataException(
                        $"OSCFG_SCHEMA_VERSION: missing element layout {source.Symbol}.{field.Name}");
                }
                fields.Add(new(new(source.Key.Value, field.Id), field.Name,
                    layout.TargetKey, targetName, targetOffset, targetWidth,
                    countOffset, field.ValueKind, field.MustZero,
                    field.Required,
                    field.HostName, field.Unit, field.DtbMode,
                    field.DtbProperty, field.ListStorage,
                    field.PairedCountFieldId,
                    field.ElementRecordRef, elementSize, elementAlignment,
                    elementValueKind, elementDtbProperty,
                    field.MaximumCountSource,
                    field.MaximumCountValue,
                    field.IntroducedMajor, field.IntroducedMinor,
                    field.PresenceFieldId, field.PresentValue,
                    field.AbsentEncoding, field.SpanBase));
            }
            projections.Add(new(source.Key.Value, source.Symbol,
                layout.TargetKey, layout.TargetCType, layout.Size,
                layout.Alignment, fields));
        }
        return projections;
    }
}
