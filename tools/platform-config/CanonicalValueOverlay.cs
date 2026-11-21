using Nuttx.PlatformConfig;

namespace Nuttx.PlatformConfig.Compiler;

// The board graph stays frozen. Derived wire identities and table slices are
// applied once here for both the canonical C image and DTB serializer.
internal sealed class CanonicalValueOverlay(CanonicalProjector projector)
{
    private readonly Dictionary<IConfigRecord, Dictionary<uint, object?>> values =
        new(ReferenceEqualityComparer.Instance);

    internal void Set(IConfigRecord record, string sourceField,
        object value)
    {
        var projected = projector.Project(record);
        var field = projected.Projection.Fields.Single(item =>
            item.SourceName == sourceField);
        if (!values.TryGetValue(record, out var additions))
            values.Add(record, additions = []);
        if (!additions.TryAdd(field.SourceFieldKey.FieldId, value))
            throw new InvalidDataException(
                $"OSCFG_SCHEMA_VERSION: duplicate derived field {field.SourceFieldKey}");
    }

    internal ProjectedRecord Project(IConfigRecord record)
    {
        var projected = projector.Project(record);
        if (!values.TryGetValue(record, out var additions)) return projected;
        var merged = projected.Values.ToDictionary(item => item.Key,
            item => item.Value);
        foreach (var (fieldId, value) in additions)
            merged[fieldId] = value;
        return new(projected.Projection, merged);
    }
}
